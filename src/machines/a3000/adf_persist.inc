// SPDX-License-Identifier: GPL-3.0-only
// Core 0, between guest slices. FileCore writes only to the selected PSRAM
// bank. A checkpoint replaces the SD image after a byte-for-byte readback.
#include "sd_persist.h"
enum { ADF_BYTES=819200 };
static uint8_t block[1024] __attribute__((aligned(4)));
static unsigned saved_writes,seen,commits;
static uint32_t source_hash;
static uint64_t changed_at,retry_at;
static bool failed,busy;
static void adf_beat(void){
    watchdog_update();
#ifdef A3000_HANG_TRAP
    extern volatile uint32_t ht_beat0;
    ht_beat0++;
#endif
}
static uint32_t digest(uint32_t h,const uint8_t *p,unsigned n){
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
static bool file_matches(const char *path,const uint8_t *expected,uint32_t old){
    FIL f;UINT got;uint32_t h=2166136261u;
    if(f_open(&f,path,FA_READ)!=FR_OK)return false;
    bool ok=f_size(&f)==ADF_BYTES;
    for(unsigned off=0;ok&&off<ADF_BYTES;off+=sizeof block){
        ok=f_read(&f,block,sizeof block,&got)==FR_OK&&got==sizeof block;
        if(ok&&expected)ok=!memcmp(expected+off,block,sizeof block);
        if(ok&&!expected)h=digest(h,block,sizeof block);
        adf_beat();
    }
    return f_close(&f)==FR_OK && ok && (expected||h==old);
}
static bool recover_adf(const char *path,FILINFO *info){
    FRESULT r=f_stat(path,info);
    if(r==FR_OK)return info->fsize==ADF_BYTES;
    if(r!=FR_NO_FILE)return false;
    char bak[96];snprintf(bak,sizeof bak,"%s.presto-bak",path);
    if(f_stat(bak,info)!=FR_OK||info->fsize!=ADF_BYTES||(info->fattrib&AM_DIR))return false;
    return f_rename(bak,path)==FR_OK;
}
// USB diagnostic only. Keep cumulative times across slow or missed reports.
// preflight, temporary write + sync, readback, file swap, failures, successes.
unsigned arc_sd_stats[6];
static unsigned sd_stage,sd_begin;
static void sd_mark(unsigned next){
    unsigned now=(unsigned)time_us_64();
    arc_sd_stats[sd_stage]+=now-sd_begin;
    sd_begin=now;sd_stage=next;
}
static bool checkpoint(void){
    FILINFO info;char tmp[96],bak[96];
    if(!drive_writable()||!adf_name(mounted)||!recover_adf(mounted,&info)||
       (info.fattrib&(AM_RDO|AM_DIR))||!file_matches(mounted,NULL,source_hash))return false;
    sd_mark(1);
    snprintf(tmp,sizeof tmp,"%s.presto-tmp",mounted);
    snprintf(bak,sizeof bak,"%s.presto-bak",mounted);
    FRESULT stale=f_unlink(tmp);
    if(stale!=FR_OK&&stale!=FR_NO_FILE)return false;
    FIL f;UINT put;
    if(f_open(&f,tmp,FA_WRITE|FA_CREATE_NEW)!=FR_OK)return false;
    bool ok=true;
    uint32_t h=2166136261u;
    for(unsigned off=0;ok&&off<ADF_BYTES;off+=sizeof block){
        memcpy(block,disc+off,sizeof block);
        h=digest(h,block,sizeof block);
        ok=f_write(&f,block,sizeof block,&put)==FR_OK&&put==sizeof block;
        adf_beat();
    }
    if(ok)ok=f_sync(&f)==FR_OK;
    if(f_close(&f)!=FR_OK)ok=false;
    sd_mark(2);
    if(!ok||!file_matches(tmp,disc,0))return false;
    sd_mark(3);
    stale=f_unlink(bak);
    if(stale!=FR_OK&&stale!=FR_NO_FILE)return false;
    if(f_rename(mounted,bak)!=FR_OK)return false;
    if(f_rename(tmp,mounted)!=FR_OK){f_rename(bak,mounted);return false;}
    source_hash=h;return true;
}
static void attach_adf(const char *name){
    snprintf(mounted,76,"%s",name);
    saved_writes=seen=drive_writes;failed=false;commits=0;retry_at=0;
    source_hash=digest(2166136261u,disc,ADF_BYTES);
}
bool sd_persist_sync(void){
    if(busy||drive_saving())return false;
    if(drive_writes==saved_writes)return true;
    busy=true;
    sd_stage=0;sd_begin=(unsigned)time_us_64();
    bool ok=checkpoint();
    sd_mark(0);
    arc_sd_stats[ok?5:4]++;
    busy=false;failed=!ok;
    if(!ok){retry_at=time_us_64()+5000000;return false;}
    saved_writes=seen=drive_writes;retry_at=0;commits++;drive_committed();return true;
}
bool sd_persist_pending(void){return busy||failed||saved_writes!=drive_writes;}
void sd_persist_frame(void){
    if(saved_writes==drive_writes||busy)return;
    uint64_t now=time_us_64();
    if(seen!=drive_writes){seen=drive_writes;changed_at=now;}
    if(now-changed_at>=1000000 && now>=retry_at)sd_persist_sync();
}
void sd_persist_json(char *out,uint32_t n){
    snprintf(out,n,",\"sd_save\":{\"enabled\":%s,\"pending\":%s,\"error\":%s,\"commits\":%u}",
        drive_writable()?"true":"false",saved_writes!=drive_writes?"true":"false",
        failed?"\"ADF save failed. Keep the card inserted and retry.\"":"null",commits);
}

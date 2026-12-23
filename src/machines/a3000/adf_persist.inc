// SPDX-License-Identifier: GPL-3.0-only
// Core 0, between guest slices. FileCore writes only to the selected PSRAM
// bank. A checkpoint replaces the SD image after a byte-for-byte readback.
#include "sd_persist.h"
#ifdef A3000_LIVE_LOG
#include "pl_live.h"
#endif
enum { ADF_BYTES=819200 };
static uint8_t block[1024] __attribute__((aligned(4)));
static unsigned saved_writes,seen,commits;
static uint32_t source_hash;
static uint64_t changed_at,retry_at;
static bool failed,busy,reusable;
// Union across this mount. Scratch can be older than the last commit.
static uint8_t dirty_chunks[ADF_BYTES/sizeof block/8];
static unsigned chunk_mask(unsigned off){return 1u<<((off/sizeof block)&7);}

#ifdef ADF_RADIO_POLL
static bool periodic_save;
#endif
static void adf_beat(void){
#ifdef ADF_RADIO_POLL
    if (periodic_save && busy) ADF_RADIO_POLL();
#endif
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
        if(ok&&!expected){
            h=digest(h,block,sizeof block);
            if(busy&&memcmp(disc+off,block,sizeof block))
                dirty_chunks[off/(8*sizeof block)]|=chunk_mask(off);
        }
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
// preflight, temporary write + sync, readback, file swap, failures, successes, KiB written, successful sparse saves.
unsigned arc_sd_stats[8];
static unsigned sd_stage,sd_begin;
static void sd_mark(unsigned next){
    unsigned now=(unsigned)time_us_64();
    arc_sd_stats[sd_stage]+=now-sd_begin;
    sd_begin=now;sd_stage=next;
}
// Only recycle a backup from this mount, after full scratch verification.
// Never overwrite a stranded rotate file. Its presence disables recycling.
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((noinline,section(".flashdata.adf_delta")))
#endif
static bool promote(const char *tmp,const char *bak){
    char older[96];
    snprintf(older,sizeof older,"%s.presto-rotate",mounted);
    bool held=false;
    if(commits){
        FRESULT r=f_rename(bak,older);
        if(r==FR_OK)held=true;
        else if(r!=FR_EXIST&&r!=FR_NO_FILE)return false;
    }
    if(!held){
        FRESULT r=f_unlink(bak);
        if(r!=FR_OK&&r!=FR_NO_FILE)return false;
    }
    if(f_rename(mounted,bak)!=FR_OK){
        if(held)f_rename(older,bak);
        return false;
    }
    if(f_rename(tmp,mounted)!=FR_OK){
        if(f_rename(bak,mounted)==FR_OK&&held)f_rename(older,bak);
        return false;
    }
    // Both required files are committed. Scratch is optional.
    reusable=held&&f_rename(older,tmp)==FR_OK;
    return true;
}
static bool checkpoint(void){
    FILINFO info;char tmp[96],bak[96];
    if(!drive_writable()||!adf_name(mounted)||!recover_adf(mounted,&info)||
       (info.fattrib&(AM_RDO|AM_DIR))||!file_matches(mounted,NULL,source_hash))return false;
    sd_mark(1);
    snprintf(tmp,sizeof tmp,"%s.presto-tmp",mounted);
    snprintf(bak,sizeof bak,"%s.presto-bak",mounted);
    bool delta=reusable;
    reusable=false; // any failure forces a full rebuild on retry
    if(delta){
        FRESULT r=f_stat(tmp,&info);
        if(r!=FR_OK&&r!=FR_NO_FILE)return false;
        if(r==FR_OK&&(info.fattrib&(AM_RDO|AM_DIR)))return false;
        delta=r==FR_OK&&info.fsize==ADF_BYTES;
    }
    if(!delta){
        FRESULT stale=f_unlink(tmp);
        if(stale!=FR_OK&&stale!=FR_NO_FILE)return false;
    }
    FIL f;UINT put;
    if(f_open(&f,tmp,delta?FA_WRITE:(FA_WRITE|FA_CREATE_NEW))!=FR_OK)return false;
    bool ok=true;
    uint32_t h=2166136261u;
    for(unsigned off=0;ok&&off<ADF_BYTES;off+=sizeof block){
        memcpy(block,disc+off,sizeof block);
        h=digest(h,block,sizeof block);
        if(!delta||(dirty_chunks[off/(8*sizeof block)]&chunk_mask(off))){
            if(f_tell(&f)!=off)ok=f_lseek(&f,off)==FR_OK&&f_tell(&f)==off;
            if(ok)ok=f_write(&f,block,sizeof block,&put)==FR_OK&&put==sizeof block;
            if(ok)arc_sd_stats[6]++;
        }
        adf_beat();
    }
    if(ok)ok=f_sync(&f)==FR_OK;
    if(f_close(&f)!=FR_OK)ok=false;
    sd_mark(2);
    if(!ok||!file_matches(tmp,disc,0))return false;
    sd_mark(3);
    if(!promote(tmp,bak))return false;
    if(delta)arc_sd_stats[7]++;
    source_hash=h;return true;
}
#ifdef A3000_SD_PROMPT
#include "sd_request.inc"
#endif
static void attach_adf(const char *name){
    snprintf(mounted,76,"%s",name);
    reusable=false;memset(dirty_chunks,0,sizeof dirty_chunks);
    saved_writes=seen=drive_writes;failed=false;commits=0;retry_at=0;
    source_hash=digest(2166136261u,disc,ADF_BYTES);
}
bool sd_persist_sync(void){
    if(busy||drive_saving())return false;
    if(drive_writes==saved_writes)return true;
#ifdef A3000_LIVE_LOG
    if(!pl_live_sync())return false;
#endif
    busy=true;
    sd_stage=0;sd_begin=(unsigned)time_us_64();
    // Only core 0 writes turbo_audio. Fade and drain on core 1 while
    // synchronous SD I/O pauses the PCM producer. Preserve any pilot mute.
#ifdef ADF_PAUSE_PCM
    bool prior_audio_gate=atomic_exchange(&turbo_audio,true);
#endif
#ifdef A3000_SD_PROMPT
    // Check only when there is a complete guest write to persist.
    bool ok=sd_can_write() && checkpoint();
    if(!ok && request==SD_PROMPT_IDLE)sd_save_error();
#else
    bool ok=checkpoint();
#endif
#ifdef ADF_PAUSE_PCM
    atomic_store(&turbo_audio,prior_audio_gate);
#endif
    sd_mark(0);
    arc_sd_stats[ok?5:4]++;
    busy=false;failed=!ok;
    if(!ok){retry_at=time_us_64()+5000000;return false;}
    saved_writes=seen=drive_writes;retry_at=0;commits++;drive_committed();return true;
}
bool sd_persist_pending(void){return busy||failed||saved_writes!=drive_writes;}
void sd_persist_frame(void){
    if(saved_writes==drive_writes||busy)return;
#ifdef A3000_SD_PROMPT
    if(request!=SD_PROMPT_IDLE || sd_request_held())return;
#endif
    uint64_t now=time_us_64();
    if(seen!=drive_writes){seen=drive_writes;changed_at=now;}
    if(now-changed_at>=1000000 && now>=retry_at){
#ifdef ADF_RADIO_POLL
        periodic_save=true;
#endif
        sd_persist_sync();
#ifdef ADF_RADIO_POLL
        periodic_save=false;
#endif
    }
}
void sd_persist_json(char *out,uint32_t n){
    snprintf(out,n,",\"sd_save\":{\"enabled\":%s,\"pending\":%s,\"error\":%s,\"commits\":%u}",
        drive_writable()?"true":"false",saved_writes!=drive_writes?"true":"false",
#ifdef A3000_SD_PROMPT
        sd_request_held()?"\"Save in RAM only. Press BOOT to retry.\"":
        request!=SD_PROMPT_IDLE?"\"Save paused. Check SD card on Presto.\"":
#endif
        failed?"\"ADF save failed. Keep the card inserted and retry.\"":"null",commits);
#ifdef A3000_PILOTLOG
    size_t used=n?strlen(out):0;
    if(used+34<n)snprintf(out+used,n-used,",\"pilotlog_boot\":\"%s\"",pl_status_name());
#endif
#ifdef A3000_LIVE_LOG
    size_t pos=n?strlen(out):0;
    if(pos+36<n)snprintf(out+pos,n-pos,",\"pilotlog_live\":\"%s\"",pl_live_status());
#endif
}

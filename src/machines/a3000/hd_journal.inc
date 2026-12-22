// SPDX-License-Identifier: GPL-3.0-only
// One contiguous FileCore DiscOp per redo log. Never copy the entire HD.
// Serialized on core 0 with ADF persistence. The two halves of block hold
// the staged sector and the verification read. No guest pointers persist.
#define HD_LOG "hd4.img.presto-log"
#define HD_SEED 2166136261u
typedef struct {
    uint8_t magic[8],cid[16];
    uint32_t cluster,bytes,start;
} HdHeader;
static FIL hd_log;
static uint32_t hd_hash,hd_next;
static bool hd_staging;
static bool hd_get(void *dst,UINT len){
    UINT n=0;
    return f_read(&hd_log,dst,len,&n)==FR_OK && n==len;
}
static bool hd_add(const void *src,UINT len){
    UINT n=0;
    hd_hash=digest(hd_hash,src,len);
    return f_write(&hd_log,src,len,&n)==FR_OK && n==len;
}
static HdHeader hd_header(uint32_t start){
    HdHeader h={"PRESTO4", {0},hd_file.obj.sclust,f_size(&hd_file),start};
    memcpy(h.cid,hd_cid,16);
    return h;
}
// A changed target sector must match its old or staged value. Never
// replay a stale log against an unrelated or externally edited image.
static bool hd_replay(uint32_t limit,bool recovering){
    if(!hd_same_card() || f_open(&hd_log,HD_LOG,FA_READ)!=FR_OK)return false;
    HdHeader h;
    uint32_t size=f_size(&hd_log);
    bool ok=size>=sizeof h+524 && (size-sizeof h-4)%520==0 && hd_get(&h,sizeof h);
    if(ok){
        HdHeader expected=hd_header(h.start);
        ok=!memcmp(&h,&expected,sizeof h) && !(h.start&511) && h.start<limit
            && (size-sizeof h-4)/520<=(limit-h.start)/512;
    }
    // Validate every record and the seal before the first image mutation.
    for(unsigned pass=0;ok && pass<2;pass++){
        uint32_t hash=digest(HD_SEED,(const uint8_t*)&h,sizeof h);
        ok=f_lseek(&hd_log,sizeof h)==FR_OK;
        for(uint32_t pos=h.start;ok && f_tell(&hd_log)<size-4;pos+=512){
            uint32_t old,check;
            ok=hd_get(&old,4) && hd_get(block,512) && hd_get(&check,4)
                && check==digest(HD_SEED,block,512) && hd_sd_read(pos,block+512,512);
            if(!ok)break;
            hash=digest(hash,(const uint8_t*)&old,4);
            hash=digest(hash,block,512);
            hash=digest(hash,(const uint8_t*)&check,4);
            if(!memcmp(block,block+512,512))continue;
            if(digest(HD_SEED,block+512,512)!=old){ok=false;break;}
            if(pass){
                UINT put=0;
                ok=hd_same_card() && f_lseek(&hd_file,pos)==FR_OK && f_tell(&hd_file)==pos
                    && f_write(&hd_file,block,512,&put)==FR_OK && put==512
                    && hd_sd_read(pos,block+512,512) && !memcmp(block,block+512,512);
            }
        }
        uint32_t seal;
        ok=ok && hd_get(&seal,4) && hash==seal && (recovering || seal==hd_hash);
    }
    if(f_close(&hd_log)!=FR_OK)ok=false;
    return ok && hd_same_card() && f_sync(&hd_file)==FR_OK && hd_same_card()
        && f_unlink(HD_LOG)==FR_OK;
}
static bool hd_sd_write(uint32_t pos,const uint8_t *src,unsigned n,bool last){
    uint32_t sector=pos&~511u;
    unsigned off=pos&511;
    if(busy || !n || n>512-off || sector>=f_size(&hd_file) ||
       f_size(&hd_file)-sector<512 || !hd_same_card())return false;
    adf_beat();
    if(!hd_staging){
        // A floppy retry can invalidate every FatFs handle even on the
        // original card. Check this handle before creating a journal.
        if(f_lseek(&hd_file,f_tell(&hd_file))!=FR_OK)return false;
        HdHeader h=hd_header(sector);
        if(f_open(&hd_log,HD_LOG,FA_CREATE_NEW|FA_WRITE)!=FR_OK)return false;
        hd_staging=true;hd_hash=HD_SEED;
        if(!hd_add(&h,sizeof h))goto fail;
        hd_next=pos;
    }else if(pos!=hd_next)goto fail;
    if(!off || f_tell(&hd_log)==sizeof(HdHeader)){
        uint32_t old;
        if(!hd_sd_read(sector,block,512))goto fail;
        old=digest(HD_SEED,block,512);
        if(!hd_add(&old,4))goto fail;
    }
    memcpy(block+off,src,n);
    hd_next+=n;
    if(last || !(hd_next&511)){
        uint32_t check=digest(HD_SEED,block,512);
        if(!hd_add(block,512) || !hd_add(&check,4))goto fail;
    }
    if(!last)return true;
    UINT written=0;
    if(!hd_same_card() || f_write(&hd_log,&hd_hash,4,&written)!=FR_OK ||
       written!=4 || f_sync(&hd_log)!=FR_OK)goto fail;
    hd_staging=false;
    if(f_close(&hd_log)!=FR_OK)return false;
    return hd_replay(hd_capacity(),false);
fail:
    hd_staging=false;
    if(hd_same_card())f_close(&hd_log);
    return false;
}

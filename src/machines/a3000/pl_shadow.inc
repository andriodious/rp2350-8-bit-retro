// SPDX-License-Identifier: GPL-3.0-only
// Core 0, while the guest owns one FileCore transaction. All DiscOp and
// MiscOp reads see the same provisional bytes. No plugin or SD caller sees
// them until the helper has closed, reopened and verified the fixed file.
#ifdef __ARM_ARCH_8M_MAIN__
#define PLS_CODE __attribute__((noinline,section(".flashdata.pl_shadow")))
#else
#define PLS_CODE
#endif
enum {
    PLS_DIR=0x6a800, PLS_LOG=0x6b000, PLS_MAP_BYTES=2048,
    PLS_DIR_BYTES=2048, PLS_LOG_BYTES=1024,
    PLS_USED=PLS_MAP_BYTES+PLS_DIR_BYTES+PLS_LOG_BYTES
};
_Static_assert(PLS_USED<=8192 && PLS_DIR+PLS_DIR_BYTES==PLS_LOG,"PilotLog shadow geometry");
#ifdef PL_LIVE_HOST
static uint8_t shadow_data[PLS_USED] __attribute__((aligned(4)));
#else
static uint8_t *const shadow_data=(uint8_t *)(APP_ARC_STAGE-16384u);
#endif
static struct {
    const uint8_t *image;
    unsigned epoch,errors,writes;
    bool map,log,folder,failed;
} shadow;

void PLS_CODE pl_shadow_begin(void){
    if(shadow_active){shadow.failed=true;return;}
    shadow_active=true;
    memset(&shadow,0,sizeof shadow);
    shadow.image=disc;shadow.epoch=generation;
    shadow.writes=drive_writes;shadow.errors=drive_errors;
    if(!writable || writable!=disc){shadow.failed=true;return;}
    memcpy(shadow_data,disc,PLS_MAP_BYTES);
    memcpy(shadow_data+PLS_MAP_BYTES,disc+PLS_DIR,PLS_DIR_BYTES+PLS_LOG_BYTES);
}

// The first write to a cold disc also changes its ID, using a single
// scatter transfer for both map copies. A warm save omits that transfer.
static PLS_CODE uint8_t *pl_shadow_write(u32 at,u32 n){
    if(shadow.failed)return NULL;
    if(!at && n==PLS_MAP_BYTES && !shadow.map && !shadow.log){
        shadow.map=true;
        return shadow_data;
    }
    if(at==PLS_LOG && n==PLS_LOG_BYTES && !shadow.log){
        shadow.log=true;
        return shadow_data+PLS_MAP_BYTES+PLS_DIR_BYTES;
    }
    if(at==PLS_DIR && n==PLS_DIR_BYTES && shadow.log && !shadow.folder){
        shadow.folder=true;
        return shadow_data+PLS_MAP_BYTES;
    }
    shadow.failed=true;
    return NULL;
}

static PLS_CODE int pl_shadow_read(Arm *c,u32 dest,u32 at,u32 n){
    if(shadow.failed || at>PL_ADF_BYTES || n>PL_ADF_BYTES-at ||
       dest>=0x2000000 || n>0x2000000-dest)return 0;
    while(n){
        const uint8_t *src;
        unsigned end;
        if(at<PLS_MAP_BYTES){
            src=shadow_data+at;end=PLS_MAP_BYTES;
        }else if(at<PLS_DIR){
            src=disc+at;end=PLS_DIR;
        }else if(at<PLS_LOG+PLS_LOG_BYTES){
            src=shadow_data+PLS_MAP_BYTES+(at-PLS_DIR);end=PLS_LOG+PLS_LOG_BYTES;
        }else{
            src=disc+at;end=PL_ADF_BYTES;
        }
        unsigned len=n<end-at?n:end-at;
        if(!put(c,dest,src,len))return 0;
        at+=len;dest+=len;n-=len;
    }
    return 1;
}

static PLS_CODE bool pl_shadow_metadata(void){
    const uint8_t *map=shadow_data;
    if(!pl_check_map(disc) || !pl_check_map(map))return false;
    // All allocation bits and layout bytes must be unchanged. The only
    // differences allowed are the check byte and the 16-bit disc ID.
    if(memcmp(disc+1,map+1,23) || memcmp(disc+26,map+26,1024-26))return false;
    unsigned id=disc[24]+256u*disc[25];
    if(map[24]+256u*map[25]!=((id+shadow.map)&65535u))return false;

    const uint8_t *old=disc+PLS_DIR,*next=map+PLS_MAP_BYTES;
    if(!pl_check_folder(old) || !pl_check_folder(next))return false;
    enum { ENTRY=26, CACHE_END=2007 };
    unsigned count=old[5+2*ENTRY]?3:2;
    unsigned seq=old[0]+((old[0]&15)==9?7:1);
    if(next[0]!=(seq>=0xa0?0:seq))return false;
    // FileCore stamps the low byte of the load address and all four bytes
    // of the execution address. The earlier entries, including an optional
    // Gisburne record, must be identical. FileCore also refreshes a second
    // copy of the entries just before the Nick trailer on its first write.
    unsigned stamp=5+(count-1)*ENTRY+10,cache=CACHE_END-count*ENTRY;
    return !memcmp(old+1,next+1,stamp-1) &&
           !memcmp(old+stamp+1,next+stamp+1,3) &&
           !memcmp(old+stamp+8,next+stamp+8,cache-(stamp+8)) &&
           !memcmp(next+cache,next+5,count*ENTRY) &&
           !memcmp(old+CACHE_END,next+CACHE_END,2042-CACHE_END) &&
           !memcmp(old+2043,next+2043,4);
}

bool PLS_CODE pl_shadow_finish(bool success,const uint8_t *expected_log){
    if(!shadow_active)return false;
    bool ok=success && expected_log && !shadow.failed && shadow.folder && shadow.log &&
        disc==shadow.image && writable==disc && generation==shadow.epoch &&
        drive_writes==shadow.writes && drive_errors==shadow.errors &&
        !memcmp(shadow_data+PLS_MAP_BYTES+PLS_DIR_BYTES,expected_log,PLS_LOG_BYTES) &&
        pl_shadow_metadata();
    if(ok){
        if(shadow.map)memcpy(writable,shadow_data,PLS_MAP_BYTES);
        memcpy(writable+PLS_DIR,shadow_data+PLS_MAP_BYTES,PLS_DIR_BYTES+PLS_LOG_BYTES);
        drive_writes+=2u+shadow.map;
    }else if(shadow.map || shadow.log){
        // FileCore may have cached our discarded bytes. Notify it of a
        // medium change on PollChanged before it trusts that state again.
        generation++;
        pl_live_quarantine();
    }
    shadow_active=false;
    return ok;
}
#undef PLS_CODE

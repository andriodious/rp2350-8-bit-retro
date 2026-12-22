// SPDX-License-Identifier: GPL-3.0-only
// A single optional PilotLog transaction, owned by core 0. No plugin
// pointers live past a callback. FileCore itself writes the provisional
// sectors. The normal ADF path is the sole owner of SD verification.
#include "pl_live.h"
#include "pl_disc.h"
#include "drive.h"
#include "sd_persist.h"
#include <string.h>
#include <strings.h>
enum { BYTES=1024, NATIVE_LEN=284, LAST=1020, MAX_TRIES=8192 };
typedef struct {
    uint8_t prior[BYTES],input[BYTES],bound[BYTES],native[NATIVE_LEN];
} Scratch;
#ifdef PL_LIVE_HOST
static Scratch host_scratch;
#define work (&host_scratch)
#else
// Reserved alongside the DiscOp shadow, above HTTP and below upload staging.
_Static_assert(sizeof(Scratch)<=4096,"private log storage");
#define work ((Scratch *)(APP_ARC_STAGE-8192u))
extern bool app_local_buffer(const void *,uint32_t);
#endif

enum phase { EMPTY, STAGED, ARMED, READY, BOUND, GUEST, JOIN, VERIFIED, DONE, SKIP };
static struct transaction {
    enum phase phase;
    bool frame,window,aborted,uncertain;
    uint32_t start,seq,ticket,native,log,tries,writes;
} tx;
static uint32_t next_ticket;
static struct a3000_local_files_v1 files;
bool pl_live_service;
static uint32_t get32(const uint8_t *p){
    uint32_t value;memcpy(&value,p,4);return value;
}
static void put32(uint8_t *p,uint32_t value){memcpy(p,&value,4);}
static bool buffer(const void *p,uint32_t n){
    if(!p || (n==4 && ((uintptr_t)p&3)))return false;
#ifdef PL_LIVE_HOST
    return pl_host_buffer(p,n);
#else
    return app_local_buffer(p,n);
#endif
}
static bool media(void){
    return files.mount_epoch && disc && drive_writable() && jameson_file && !strcasecmp(mounted,"Elite.adf");
}
static bool original(void){
    return !memcmp(disc+tx.native,work->native,NATIVE_LEN);
}
static bool resolve_again(void){
    uint32_t a,b;
    return media() && pl_resolve(disc,PL_ADF_BYTES,&a,&b) && a==tx.native && b==tx.log;
}
static uint32_t inspect(uint32_t *native,uint32_t *log){
    if(tx.uncertain)return A3000_FILE_STALE;
    if(!media())return A3000_FILE_INVALID;
    if(sd_persist_pending() || pl_guest_running())return A3000_FILE_BUSY;
    if(!pl_resolve(disc,PL_ADF_BYTES,native,log))return A3000_FILE_INVALID;
    const uint8_t *p=disc+*log;
    if(pl_record_blank(p))return A3000_FILE_SKIPPED;
    if(!pl_record_valid(p))return A3000_FILE_INVALID;
    return get32(p+16)==pl_crc32(disc+*native,NATIVE_LEN)?A3000_FILE_OK:A3000_FILE_STALE;
}
static uint32_t read_local(uint32_t id,uint32_t epoch,void *dst,uint32_t bytes){
    if(!tx.frame || epoch!=files.mount_epoch)return A3000_FILE_STALE;
    if(id!=A3000_FILE_PILOTLOG || bytes!=BYTES || !buffer(dst,bytes))return A3000_FILE_INVALID;
    uint32_t a,b;
    uint32_t r=inspect(&a,&b);
    if(r==A3000_FILE_OK)memcpy(dst,disc+b,BYTES);
    return r;
}
static uint32_t stage(uint32_t id,uint32_t epoch,uint32_t seq,const void *src,
                      uint32_t bytes,uint32_t *ticket){
    if(!tx.frame || epoch!=files.mount_epoch || seq!=commander_seq || !tx.window)
        return A3000_FILE_STALE;
    if(id!=A3000_FILE_PILOTLOG || bytes!=BYTES || !buffer(src,bytes) || !buffer(ticket,4) ||
       ((uintptr_t)ticket+4>(uintptr_t)src && (uintptr_t)ticket<(uintptr_t)src+bytes))
        return A3000_FILE_INVALID;
    if(!media() || tx.aborted || tx.uncertain)return A3000_FILE_STALE;
    if(tx.phase!=EMPTY){
        if(tx.phase>=DONE)return A3000_FILE_STALE;
        if(memcmp(work->input,src,BYTES))return A3000_FILE_BUSY;
        *ticket=tx.ticket;return A3000_FILE_OK;
    }
    if(!drive_saving() || drive_writes!=tx.start)return A3000_FILE_STALE;
    const uint8_t *p=src;
    if(memcmp(p,"PLG2",4) || get32(p+16) || !pl_record_valid(p))return A3000_FILE_INVALID;
    uint32_t r=inspect(&tx.native,&tx.log);
    if(r!=A3000_FILE_SKIPPED && r!=A3000_FILE_OK)return r;
    uint32_t last=r==A3000_FILE_SKIPPED?0:get32(disc+tx.log+20);
    if(last==UINT32_MAX || get32(p+20)!=last+1)return A3000_FILE_STALE;
    memcpy(work->prior,disc+tx.log,BYTES);
    memcpy(work->input,p,BYTES);
    if(!++next_ticket)++next_ticket;
    tx.ticket=next_ticket;tx.seq=seq;tx.phase=STAGED;
    *ticket=tx.ticket;return A3000_FILE_OK;
}
static uint32_t commit(uint32_t epoch,uint32_t ticket,uint32_t *seq_out){
    if(!tx.frame || epoch!=files.mount_epoch || !ticket || ticket!=tx.ticket || !media())
        return A3000_FILE_STALE;
    if(!buffer(seq_out,4))return A3000_FILE_INVALID;
    if(tx.phase==DONE){*seq_out=tx.seq+1;return A3000_FILE_COMMITTED;}
    if(tx.phase==SKIP || tx.aborted)return A3000_FILE_SKIPPED;
    if(!tx.window || tx.seq!=commander_seq)return A3000_FILE_STALE;
    if(tx.phase==STAGED){
        if(!drive_saving() || tx.start!=drive_writes){tx.phase=SKIP;return A3000_FILE_SKIPPED;}
        tx.phase=ARMED;
    }
    return A3000_FILE_PENDING;
}
static struct a3000_local_files_v1 files={
    sizeof files,1,A3000_PILOTLOG_V1,0,read_local,stage,commit
};
const struct a3000_local_files_v1 *pl_live_frame(bool enter){
    tx.frame=enter && media();
    return tx.frame?&files:NULL;
}
static void skip(void){tx.phase=SKIP;pl_live_service=false;}
void pl_live_mount(void){
    if(!++files.mount_epoch)++files.mount_epoch;
    tx=(struct transaction){0};pl_live_service=false;
}
void pl_live_window(bool open){
    if(tx.phase==GUEST){
        // Finish unwinding guest SWIs even if the pilot was stopped.
        tx.aborted=true;tx.window=false;return;
    }
    if(open){
        tx.phase=EMPTY;tx.start=drive_writes;tx.ticket=0;tx.aborted=false;
        tx.tries=0;pl_live_service=false;
    }else if(tx.phase!=EMPTY && tx.phase!=DONE)skip();
    tx.window=open;
}
void pl_live_quarantine(void){
    // FileCore can still cache a directory sequence after a discarded
    // catalogue update. A new native save must remain possible.
    tx.uncertain=true;
}
void pl_live_cancel(void){
    pl_live_window(false);tx.ticket=0;tx.frame=false;
}
void pl_live_changed(uint32_t at,uint32_t bytes){
    if(tx.phase==ARMED && drive_commander_pending()){
        tx.phase=READY;pl_live_service=true;
    }else if(tx.phase>=READY && tx.phase<=VERIFIED){
        // A later native write, map or catalogue invalidates the join.
        (void)at;(void)bytes;
        if(tx.phase==GUEST)tx.aborted=true;
        else skip();
    }
}
static bool same_window(void){
    return !tx.aborted && tx.window && drive_commander_pending() &&
           tx.seq==commander_seq && media();
}
void pl_live_step(Arm *cpu){
    if(tx.phase==GUEST){
        if(pl_guest_running())return;
        bool valid=pl_guest_success() && same_window() && original() && resolve_again();
        if(!pl_shadow_finish(valid,work->bound)){skip();return;}
        tx.writes=drive_writes;tx.phase=JOIN;pl_live_service=false;return;
    }
    if(!same_window() || ++tx.tries>MAX_TRIES){skip();return;}
    if(tx.phase==READY){
        if(!resolve_again() || memcmp(disc+tx.log,work->prior,BYTES)){skip();return;}
        // Bind only now, after the native data and root catalogue were seen.
        memcpy(work->native,disc+tx.native,NATIVE_LEN);
        memcpy(work->bound,work->input,BYTES);
        put32(work->bound+16,pl_crc32(work->native,NATIVE_LEN));
        put32(work->bound+LAST,pl_crc32(work->bound,LAST));
        tx.phase=BOUND;
    }
    if(tx.phase==BOUND && pl_guest_start(cpu,work->prior,work->bound)){
        pl_shadow_begin();tx.phase=GUEST;
    }
}
bool pl_live_sync(void){
    // A forced sync may drop a late optional log, never the commander.
    // Once started, FileCore must close its handle before a disc switch.
    if(tx.phase==GUEST)return false;
    if(tx.phase==JOIN || tx.phase==VERIFIED){
        if(same_window() && drive_writes==tx.writes && resolve_again() && original() &&
           !memcmp(work->bound,disc+tx.log,BYTES))tx.phase=VERIFIED;
        else skip();
    }else if(tx.phase>=STAGED && tx.phase<=BOUND && drive_commander_pending())skip();
    return true;
}
void pl_live_verified(void){
    // Called ONLY after a full image comparison and successful promotion,
    // including the lost-ack retry path in sd_request.inc.
    if(tx.phase==VERIFIED && tx.window && commander_seq==tx.seq+1 &&
       drive_writes==tx.writes && original() && !memcmp(disc+tx.log,work->bound,BYTES))
        tx.phase=DONE;
}
const char *pl_live_status(void){
    static const char *const labels[]={"idle","staged","armed","ready","bound","guest",
                                      "joined","pending","committed","skipped"};
    return labels[tx.phase];
}

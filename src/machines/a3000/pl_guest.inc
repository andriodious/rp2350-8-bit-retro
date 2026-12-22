// SPDX-License-Identifier: GPL-3.0-only
// Only the validated, pinned mount owner may start this transaction. It keeps
// both buffers alive and blocks SD promotion/disc switches until completion.
// Execute in USR, after FileCore has returned. Never re-enter from DiscOp.
#ifdef __ARM_ARCH_8M_MAIN__
#define PLG_CODE __attribute__((noinline,section(".flashdata.pl_guest")))
#else
#define PLG_CODE
#endif
enum plg_stage {
    PLG_IDLE, PLG_CLAIM, PLG_INFO, PLG_OPEN, PLG_SIZE, PLG_READ,
    PLG_WRITE, PLG_FLUSH, PLG_CLOSE, PLG_REOPEN, PLG_RECHECK,
    PLG_VERIFY, PLG_FINAL, PLG_ABORT, PLG_FREE
};
enum {
    PLG_MODULE=HIGH+0x86ab8, PLG_FILE=0, PLG_FIND=8, PLG_ARGS=16, PLG_GBPB=24,
    PLG_NAME=32, PLG_DATA=64, PLG_BYTES=1024, PLG_SPACE=PLG_DATA+PLG_BYTES
};
static struct {
    enum plg_stage stage;
    const uint8_t *before,*after;
    u32 regs[16],psr,area,handle,stop;
    bool ok;
} plg;

void pl_guest_reset(void){memset(&plg,0,sizeof plg);}
bool pl_guest_running(void){return plg.stage!=PLG_IDLE;}
bool pl_guest_success(void){return !pl_guest_running() && plg.ok;}

// XOS_Module has to be called before we own any scratch RAM and after we
// release it. The verified ROM instruction supplies the SWI number to the
// guest dispatcher. Stop at its return PC, before the next instruction.
static PLG_CODE void plg_module(Arm *c,bool claim){
    plg.stage=claim?PLG_CLAIM:PLG_FREE;
    c->r[0]=claim?6:7;c->r[2]=plg.area;c->r[3]=PLG_SPACE;
    c->r[15]=PLG_MODULE;plg.stop=PLG_MODULE+4;
}
bool PLG_CODE pl_guest_start(Arm *c,const uint8_t *old_log,const uint8_t *new_log){
    Bus *b=active;
    if(!b || !b->rom || !b->ram || !c || !old_log || !new_log || pl_guest_running() ||
       !b->live || b->reason || b->overlay || !b->wimp || b->size!=ROM_SIZE ||
       b->rom[(PLG_MODULE-HIGH)/4]!=0xef02001e || b->reference ||
       (c->psr&(3|IRQMASK|FIQMASK)) || c->pending || c->prefetched_pc ||
       b->ahead || b->lookahead || b->poll_phase || b->learning || b->idle_left)return false;
    pl_guest_reset();
    memcpy(plg.regs,c->r,sizeof c->r);plg.psr=c->psr;
    plg.before=old_log;plg.after=new_log;
    plg_module(c,true);
    return true;
}
static PLG_CODE void plg_finish(Arm *c,bool ok){
    // Back in USR. Preserve the guest's real interrupt transitions and
    // elapsed IOC time. The interrupted user's registers are the only frame.
    memcpy(c->r,plg.regs,sizeof c->r);c->psr=plg.psr;
    c->prefetched_pc=c->prefetched_op=0;
    pl_guest_reset();plg.ok=ok;
}

// The RMA block belongs to this operation only. Go through the bus for
// every word, including page crossings, permissions and code invalidation.
enum plg_access { PLG_STORE, PLG_MATCH, PLG_POISON };
static PLG_CODE bool plg_copy(Arm *c,unsigned off,const void *bytes,unsigned n,enum plg_access op){
    for(unsigned i=0;i<n;i+=4){
        u32 x,a=plg.area+off+i;
        volatile u32 *ptr=bus_ptr(c,a,op!=PLG_MATCH);
        if(!ptr)return false;
        memcpy(&x,(const uint8_t*)bytes+i,4);
        if(op==PLG_MATCH){if(*ptr!=x)return false;}
        else bus_put(c,a,op==PLG_POISON?~x:x,ptr,false);
    }
    return true;
}
static PLG_CODE bool plg_setup(Arm *c){
    // Four user-mode X SWIs, each followed by B . for a bounded slice
    // rendezvous. The caller still services interrupts between CPU slices.
    static const u32 code[]={
        0xef020008,0xeafffffe, 0xef02000d,0xeafffffe,
        0xef020009,0xeafffffe, 0xef02000c,0xeafffffe
    };
    static const char path[PLG_DATA-PLG_NAME]="ADFS::0.$.PilotLog.Jameson";
    return plg_copy(c,0,code,sizeof code,PLG_STORE) &&
           plg_copy(c,PLG_NAME,path,sizeof path,PLG_STORE);
}
static PLG_CODE void plg_call(Arm *c,enum plg_stage next,unsigned swi,u32 reason,u32 arg){
    plg.stage=next;c->r[0]=reason;c->r[1]=arg;
    if(swi==PLG_GBPB){
        c->r[2]=plg.area+PLG_DATA;c->r[3]=PLG_BYTES;c->r[4]=0;
    }
    c->r[15]=plg.area+swi;plg.stop=c->r[15]+4;
}
static PLG_CODE void plg_return(Arm *c){
    u32 *r=c->r,name=plg.area+PLG_NAME,h=plg.handle;
    bool good=!(c->psr&VBIT);
    bool transferred=good && !(c->psr&CBIT) && !r[3] && r[4]==PLG_BYTES && r[2]==plg.area+PLG_SPACE;
    switch(plg.stage){
    case PLG_CLAIM:
        if(!good || (r[2]&3) || r[2]<0x01800000 || r[2]>0x01c00000-PLG_SPACE){
            plg_finish(c,false);
            return;
        }
        plg.area=r[2];
        if(!plg_setup(c))break;
        plg_call(c,PLG_INFO,PLG_FILE,5,plg.area+PLG_NAME);
        return;
    case PLG_INFO:
        if(!good || r[0]!=1 || (r[2]>>8)!=0xfffb6d || r[4]!=PLG_BYTES || r[5]!=3)break;
        // Update an existing file only. Never create, truncate or resize.
        plg_call(c,PLG_OPEN,PLG_FIND,0xc0,name);
        return;
    case PLG_OPEN:
    case PLG_REOPEN:
        if(!good || !r[0])break;
        plg.handle=r[0];
        plg_call(c,plg.stage==PLG_OPEN?PLG_SIZE:PLG_RECHECK,PLG_ARGS,2,r[0]);
        return;
    case PLG_SIZE:
    case PLG_RECHECK:
        if(!good || r[2]!=PLG_BYTES)break;
        // A missing or short transfer must never compare equal to stale RAM.
        if(!plg_copy(c,PLG_DATA,plg.stage==PLG_SIZE?plg.before:plg.after,PLG_BYTES,PLG_POISON))break;
        plg_call(c,plg.stage==PLG_SIZE?PLG_READ:PLG_VERIFY,PLG_GBPB,3,h);
        return;
    case PLG_READ:
        if(!transferred || !plg_copy(c,PLG_DATA,plg.before,PLG_BYTES,PLG_MATCH) ||
           !plg_copy(c,PLG_DATA,plg.after,PLG_BYTES,PLG_STORE))break;
        plg_call(c,PLG_WRITE,PLG_GBPB,1,h);
        return;
    case PLG_WRITE:
        if(!transferred)break;
        plg_call(c,PLG_FLUSH,PLG_ARGS,255,h);
        return;
    case PLG_FLUSH:
        if(!good)break;
        plg_call(c,PLG_CLOSE,PLG_FIND,0,h);
        return;
    case PLG_CLOSE:
        plg.handle=0;
        if(!good)break;
        plg_call(c,PLG_REOPEN,PLG_FIND,0x40,name);
        return;
    case PLG_VERIFY:
        if(!transferred || !plg_copy(c,PLG_DATA,plg.after,PLG_BYTES,PLG_MATCH))break;
        plg_call(c,PLG_FINAL,PLG_FIND,0,h);
        return;
    case PLG_FINAL:
    case PLG_ABORT:
        plg.handle=0;
        plg.ok=good && plg.stage==PLG_FINAL;
        plg_module(c,false);
        return;
    case PLG_FREE:
        plg_finish(c,good && plg.ok);
        return;
    case PLG_IDLE:return;
    }
    if(plg.handle)plg_call(c,PLG_ABORT,PLG_FIND,0,plg.handle);
    else plg_module(c,false);
}

void PLG_CODE pl_guest_execute(Arm *c,unsigned count){
    // The outer scheduler still accounts for the entire service quantum.
    // Only the two short Module calls require exact return detection.
    if(!pl_guest_running()){execute(c,count);return;}
    while(count && pl_guest_running()){
        unsigned n=(plg.stage==PLG_CLAIM || plg.stage==PLG_FREE)?1:count;
        execute(c,n);count-=n;
        if(!(c->psr&3) && c->r[15]==plg.stop)plg_return(c);
    }
    // The final return consumes the remainder of this service quantum as
    // wait time. Resume the original instruction on the next CPU slice.
}
#undef PLG_CODE

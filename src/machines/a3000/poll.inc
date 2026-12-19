// RISC OS OS_Byte 176 polling. Learn the repeating SWI path from the
// running machine, including all banked registers and exception returns.
// Only reuse a period if every store was idempotent and there was no I/O.
// A pending interrupt, external write or departure from the trace ends it.
#include "poll.h"
#ifndef ARC_LCD
static PollPoint host_poll[PERIOD+1];
static PollPoint *arc_poll_buffer(void){return host_poll;}
#endif
static void snapshot(PollPoint *s,Arm *c,Bus *b){
    memcpy(s->cpu,c,CPU_BYTES);
    s->logical=b->logical;s->reads=b->ramreads;s->writes=b->ramwrites;
    s->rom=b->romreads;s->ram=b->ram_steps;s->slow=stats.slow;
}
// Apply the validated CPU state once at the next event or caller boundary.
// No device depends on intermediate CPU registers during this read-only loop.
static bool poll_ready(Bus *b,Arm *c){
    if(!b->poll_phase || b->learning || c->pending || c->prefetched_pc ||
       b->overlay || !b->live || !b->wimp)return false;
    u32 expected;
    memcpy(&expected,arc_poll_buffer()[b->poll_phase-1].cpu+offsetof(Arm,r[15]),4);
    return c->r[15]==expected;
}
static void replay_poll(Bus *b,Arm *c,unsigned n){
    PollPoint *points=arc_poll_buffer();
    unsigned start=b->poll_phase-1,period=b->poll_period;
    unsigned wrap=(start+n)/period,end=(start+n)%period;
    PollPoint *from=points+start,*to=points+end;
    unsigned pending=c->pending,exceptions=c->exceptions,first,last,old;
    memcpy(&first,points[0].cpu+offsetof(Arm,exceptions),4);
    memcpy(&last,points[period].cpu+offsetof(Arm,exceptions),4);
    memcpy(&old,from->cpu+offsetof(Arm,exceptions),4);
    memcpy(c,to->cpu,CPU_BYTES);
    c->pending=pending; // device service may have asserted IRQ or FIQ
    c->exceptions+=exceptions-old+wrap*(last-first);
#define DELTA(x) (to->x-from->x+wrap*(points[period].x-points[0].x))
    b->logical+=DELTA(logical);b->ramreads+=DELTA(reads);
    b->ramwrites+=DELTA(writes);b->romreads+=DELTA(rom);
    b->ram_steps+=DELTA(ram);stats.slow+=DELTA(slow);
#undef DELTA
    b->slots+=n;b->poll_steps+=n;b->poll_phase=end+1;
}

static __attribute__((noinline)) bool poll_slice(Bus *b,Arm *c,unsigned n){
    unsigned i=b->poll_phase;
    if(c->pending||c->prefetched_pc||b->overlay||!b->live||!b->wimp){
        b->learning=b->poll_phase=0;return false;
    }
    PollPoint *points=arc_poll_buffer();
    if(i && !b->learning && !poll_ready(b,c)){b->poll_phase=0;return false;}
    if(!i){
        // A read loop can meet the 64-step scheduler at only five phases.
        // Include the ROM continuation to cover every alignment of the SWI.
        unsigned pc=c->r[15];
        bool dispatcher=pc-0x01f033c0u<=52;
        bool byte_entry=c->r[2]==255 && pc-0x038032ecu<=16;
        if(c->r[0]!=176 || c->r[1] || (c->r[2]!=0 && c->r[2]!=255) ||
           (!dispatcher && !byte_entry) || (c->psr&3)!=3)return false;
        // A zero mask clears the counter. A full mask reads it unchanged.
        // These lengths are candidates only. Require an exact state recurrence.
        b->poll_period=c->r[2]?READ_PERIOD:RESET_PERIOD;
        b->poll_phase=1;
        b->learning=1;
        snapshot(points,c,b);
    }
    unsigned period=b->poll_period;
    if(b->learning){
        unsigned done=0;
        while(done<n && b->poll_phase<=period){
            execute(c,1);done++;
            if(!b->learning){b->poll_phase=0;if(done<n)execute(c,n-done);return true;}
            snapshot(points+b->poll_phase++,c,b);
        }
        if(b->learning && b->poll_phase<=period)return true;
        b->learning=0;b->poll_phase=0;
        // The exception counter is monotonic. Every other byte must recur.
        unsigned ex=offsetof(Arm,exceptions);
        if(memcmp(points[0].cpu,points[period].cpu,ex) ||
           memcmp(points[0].cpu+ex+4,points[period].cpu+ex+4,CPU_BYTES-ex-4)){
            if(done<n)execute(c,n-done);
            return true;
        }
        b->poll_phase=1;
        n-=done;
        if(!n)return true;
    }
    replay_poll(b,c,n);
    return true;
}

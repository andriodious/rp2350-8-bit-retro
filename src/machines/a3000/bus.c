
// SPDX-License-Identifier: GPL-3.0-only
#include "bus.h"
#include "diag.h"
#include <string.h>
Bus *active;
#include "input.inc"
#include "rtc.inc"
#include "sound.inc"
#ifdef A3000_LIVE_LOG
#include "pl_live.h"
#include "pl_guest.inc"
#endif
// A zero final count disables the shortcut. The ROM is immutable after
// reset. Other keyboard layouts continue to use the word-by-word scan.
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((noinline,section(".flashdata.init_scan")))
#endif
static void init_scan(Bus *b,volatile u32 *rom){
    unsigned keys=0;
    for(unsigned i=0;i<128;i++){
        u32 row=rom[(KEY_TABLE-HIGH)/4-i];
        while(row!=~0u){
            if((row&255)>=128 || ++keys>255)return;
            row=0xff000000u|(row>>8);
        }
        b->scan_keys[i+1]=keys;
    }
}
void reset_bus(Bus *b,Arm *c,volatile u32 *ram,volatile u32 *rom,u32 size){
#ifdef A3000_LIVE_LOG
    pl_shadow_finish(false,NULL);
    pl_guest_reset();
    pl_live_mount();
#endif
    memset(c,0,sizeof *c);memset(b,0,sizeof *b);
    memset(b->map,0xff,sizeof b->map);memset(b->rev,0xff,sizeof b->rev);
    // Volatile CMOS defaults: WimpMode 12, language 10 (Desktop), checksum.
    b->nv[20]=12;b->nv[249]=10;b->nv[212]=224;b->nv[63]=246;
    b->ram=ram;b->rom=rom;b->size=size;b->overlay=1;b->shift=12;
    b->ioc[0]=0xff;b->ioc[0x10]=0x90;b->ioc[0x20]=0x40;b->ioc[0x30]=0x80;
    c->psr=IRQMASK|FIQMASK|3;
    // Only the CRC-checked 3.11 image uses the task table fast path.
    b->wimp=size==ROM_SIZE && rom[0x71a64/4]==0xe1550007 && rom[0x71a68/4]==0x228c5080 &&
        rom[0x71a6c/4]==0x22855c14 && rom[0x71a70/4]==0xe4954004 &&
        rom[0x71a74/4]==0xe3140102 && rom[0x71a78/4]==0x0594e000 &&
        rom[0x71a7c/4]==0x031e0001 && rom[0x71a80/4]==0x1a000004 &&
        rom[0x71a84/4]==0xe31e0601 && rom[0x71a88/4]==0x0a000005 &&
        rom[0x71a8c/4]==0xe59420fc && rom[0x71a90/4]==0xe1500002 &&
        rom[0x71a94/4]==0x5a000002 && rom[0x71a98/4]==0xe2566001 &&
        rom[0x71a9c/4]==0x1afffff0;
    // Require an exact match for the complete dotted line loop.
#ifdef __ARM_ARCH_8M_MAIN__
    __attribute__((section(".flashdata.line_ops")))
#endif
    static const u32 line_ops[]={
        0xe8914c00u,0xe35a0000u,0x028caf72u,0x089a4800u,0x059ca54cu,
        0xe24aa001u,0xe1b0e08eu,0xe18eefabu,0xe1a0b08bu,0xe8814c00u,
        0x3a000008u,0xe59ca0bcu,0xe08aa189u,0xe89a0c00u,0xe00aa008u,
        0xe00bb008u,0xe497e000u,0xe18ee00au,0xe02ee00bu,0xe487e000u,
        0xe2500001u,0x0a00000fu,0xe3520000u,0x5a000006u,0xe3560000u,
        0xb2499001u,0xa2899001u,0xe2099007u,0xe0877006u,0xe0922003u,
        0x4affffe0u,0xe1180005u,0x42877004u,0xe1b08578u,0x4275b000u,
        0x42477004u,0xe0422004u,0xeaffffd9u,
    };
    b->line_ok=b->wimp;
    for(unsigned i=0;b->line_ok && i<sizeof line_ops/sizeof *line_ops;i++)
        b->line_ok=rom[0x19b94/4+i]==line_ops[i];
    // Exact instruction guards for read-only ROM searches.
    b->search_ok=b->wimp &&
        rom[0x7c78/4]==0xe592b000 && rom[0x7c7c/4]==0xe35b0000 && rom[0x7c80/4]==0x0a000010 &&
        rom[0x7c84/4]==0xe082200b && rom[0x7c88/4]==0xe592a004 && rom[0x7c8c/4]==0xe05aa003 &&
        rom[0x7c90/4]==0x3afffff8 &&
        rom[0x29ae0/4]==0xe4d2e001 && rom[0x29ae4/4]==0xe35e007f && rom[0x29ae8/4]==0x115e0004 &&
        rom[0x29aec/4]==0x93a0e000 && rom[0x29af0/4]==0xe4c1e001 && rom[0x29af4/4]==0x8afffff9 &&
        rom[0x34300/4]==0x14d10001 && rom[0x34304/4]==0x14c20001 &&
        rom[0x34308/4]==0xe2533001 && rom[0x3430c/4]==0x1afffffb &&
        rom[0xb1b4/4]==0xe15a0009 && rom[0xb1b8/4]==0x15bac004 && rom[0xb1bc/4]==0x113b020c &&
        rom[0xb1c0/4]==0x1afffffb &&
        rom[0x34018/4]==0xe4d03001 && rom[0x3401c/4]==0xe4d24001 && rom[0x34020/4]==0xe33e0000 &&
        rom[0x34024/4]==0x17de3003 && rom[0x34028/4]==0xe33e0000 && rom[0x3402c/4]==0x17de4004 &&
        rom[0x34030/4]==0xe1530004 && rom[0x34034/4]==0x1a000001 && rom[0x34038/4]==0xe3530000 &&
        rom[0x3403c/4]==0x1afffff5 &&
        rom[0x67e34/4]==0xe358002f && rom[0x67e38/4]==0x1358001f && rom[0x67e3c/4]==0x9a000014 &&
        rom[0x67e40/4]==0xe358003a && rom[0x67e44/4]==0xe4d38001 && rom[0x67e48/4]==0x1afffff9 &&
        rom[0x67e60/4]==0xe4938004 && rom[0x67e64/4]==0xe3580202 && rom[0x67e68/4]==0xe3c884ff &&
        rom[0x67e6c/4]==0x23580602 && rom[0x67e70/4]==0xe3c888ff && rom[0x67e74/4]==0x23580a02 &&
        rom[0x67e78/4]==0xe3c88cff && rom[0x67e7c/4]==0x23580020 && rom[0x67e80/4]==0x2afffff6 &&
        rom[0x29a84/4]==0xe7d10003 && rom[0x29a88/4]==0xe350007f && rom[0x29a8c/4]==0x11500004 &&
        rom[0x29a90/4]==0x82833001 && rom[0x29a94/4]==0x8afffffa;
    // Check the entire ROM raster loop once, before caching any entry.
#ifdef __ARM_ARCH_8M_MAIN__
    __attribute__((section(".flashdata.draw_ops")))
#endif
    static const u32 draw_ops[]={
        0xe0130237u,0x17540000u,0xe1a0e236u,0xe31e0010u,0x12800001u,
        0xe013e238u,0x17d4e00eu,0x1080000eu,0xe003e239u,0xe13e02aeu,
        0x17d4e00eu,0x10a0000eu,0xe013e23au,0x17d4e00eu,0x1080000eu,
        0xe013e23bu,0x1754e00eu,0x1080000eu,0xe003e23cu,0xe1b0e2aeu,
        0xe2a0000eu,0xe0110c00u,0x23a0020fu,0xe3500201u,0x93a00000u,
        0xe1905225u,0x32822004u,0x3affffe3u,
    };
    b->draw_ok=b->wimp;
    for(unsigned i=0;b->draw_ok && i<sizeof draw_ops/sizeof *draw_ops;i++)
        b->draw_ok=rom[0x1721c4/4+i]==draw_ops[i];
    b->poll_ok=b->wimp && rom[0x225e0/4]==0xe33ef302 && rom[0x225e4/4]==0xe33ef000 &&
        rom[0x225e8/4]==0xe5dc100a && rom[0x225ec/4]==0xe1310000 &&
        rom[0x225f0/4]==0x0afffffa;
    b->key_ok=b->wimp && rom[0x24ae8/4]==0xe7103101 && rom[0x24aec/4]==0xe3730001 &&
        rom[0x24af0/4]==0x0a000009 && rom[0x24af4/4]==0xe20350ff && rom[0x24af8/4]==0xe28b204c &&
        rom[0x24afc/4]==0xe1a052a5 && rom[0x24b00/4]==0xe7922105 && rom[0x24b04/4]==0xe203501f &&
        rom[0x24b08/4]==0xe1a02512 && rom[0x24b0c/4]==0xe1b05fa2 && rom[0x24b10/4]==0x1a000005 &&
        rom[0x24b14/4]==0xe1843423 && rom[0x24b18/4]==0xeafffff3 && rom[0x24b1c/4]==0xe2811001 &&
        rom[0x24b20/4]==0xe3310080 && rom[0x24b24/4]==0x1affffef;
    if(b->key_ok)init_scan(b,rom);
    // Check every ROM instruction on the buffered OS_BGet path and its vector literal.
    b->bget_ok=b->wimp && rom[0xa1c4/4]==0x7d8 &&
        rom[0x3290/4]==0xe92d4000 && rom[0x3294/4]==0xe3a0a00a &&
        rom[0x3298/4]==0xeb001bca && rom[0xa1c8/4]==0xe35a0030 &&
        rom[0xa1cc/4]==0x21b0f00e && rom[0xa1d0/4]==0xe92d4000 &&
        rom[0xa1d4/4]==0xe33ef000 && rom[0xa1d8/4]==0xe51fe01c &&
        rom[0xa1dc/4]==0xe79ea10a && rom[0xa1e0/4]==0xe1a0e00f &&
        rom[0xa1e4/4]==0xe89a9400 && rom[0x31c04/4]==0xe92d0b00 &&
        rom[0x31c08/4]==0xe89c4b01 && rom[0x31c0c/4]==0xe13e0001 &&
        rom[0x31c10/4]==0x0599e004 && rom[0x31c14/4]==0x01300b3e &&
        rom[0x31c18/4]==0x07d8000e && rom[0x31c1c/4]==0x028ee001 &&
        rom[0x31c20/4]==0x0589e004 && rom[0x31c24/4]==0x08bd4b00 &&
        rom[0x31c28/4]==0x03def30e && rom[0x329c/4]==0xe8bd4000 &&
        rom[0x32a0/4]==0xe3cee202 && rom[0x32a4/4]==0x238ee202 &&
        rom[0x32a8/4]==0xea9c0037;
    active=b;rom_cache_init();
}
void bus_trace(Arm *c,u32 pc,u32 op){
    (void)c;
    Bus *b=active;
    if(pc>=HIGH&&!b->high)b->high=pc;
    b->pc[b->slots&15]=pc;b->op[b->slots&15]=op;b->slots++;
    if(pc==b->prev)b->loop++;else b->loop=0;
    b->prev=pc;
    if(b->loop>b->maxloop)b->maxloop=b->loop;
}
static void events(Arm *c){
    Bus *b=active;
    if((b->ioc[16]&b->ioc[24])||(b->ioc[32]&b->ioc[40]))c->pending|=IRQMASK;
    else c->pending&=~IRQMASK;
    if(b->ioc[48]&b->ioc[56])c->pending|=FIQMASK;else c->pending&=~FIQMASK;
}
static u32 ioread(u32 a){
    Bus *b=active;
    b->ioread++;
    if((a&0x238000)!=0x200000)return 0xffffffffu;
    unsigned k=a&0x7c;
    uint8_t x=b->ioc[k];
    if(!k)x=((x&63)|0xc0)&~b->pull;
    if(k==20||k==36||k==52)x=b->ioc[k-4]&b->ioc[k+4];
    if(k==4){x=b->rx;b->ioc[32]&=127;b->reads++;}
    return x*0x01010101u;
}
static void iowrite(Arm *c,u32 a,u32 value){
    Bus *b=active;b->iowrite++;
    if((a&0x238000)!=0x200000)return;
    unsigned k=a&0x7c;
    uint8_t v=value;
    if(!k)rtc_edge(b,v);
    if(k==4)command(b,v);
    if(k==20)b->ioc[16]&=~(v&0x7c);
    else if(k==0||k==24||k==40||k==56)b->ioc[k]=v;
    else if(k>=64 && k<96){
        unsigned i=(k-64)>>4;
        switch(k&15){
            case 0:b->latch[i]=(b->latch[i]&0xff00)|v;break;
            case 4:b->latch[i]=(b->latch[i]&255)|(v<<8);break;
            case 8:b->timer[i]=b->latch[i]+1;b->running|=1u<<i;break;
            case 12:b->ioc[k-12]=b->timer[i];b->ioc[k-8]=b->timer[i]>>8;break;
        }
    }
    events(c);
}
static void cam(Bus *b,u32 a){
    // Remapping can also revoke an older logical alias of this page.
    memset(b->direct_page,0,sizeof b->direct_page);
    memset(b->texture_page,0,sizeof b->texture_page);
    unsigned n=b->shift-12;
    unsigned phys=(a&127);
    if(n==3)phys=(phys&~6)|((phys&2)<<1)|((phys&4)>>1);
    if(n)phys=(phys>>n)|((phys&((1u<<n)-1))<<(7-n));
    unsigned logical=((a>>b->shift)&((1u<<(23-b->shift))-1))|(((a>>10)&3)<<(23-b->shift));
    if(b->rev[phys]>=0&&b->map[b->rev[phys]]==(int)phys)b->map[b->rev[phys]]=-1;
    b->map[logical]=phys;b->rev[phys]=logical;b->perms[phys]=(a>>8)&3;b->camwrites++;
}
volatile u32 *bus_ptr(Arm *c,u32 a,bool write){
    Bus *b=active;
    if(a>>26)goto fault;
    if(a>=0x02000000)b->overlay=0;
    if(!write&&(b->overlay||a>=0x03400000)){
        b->romreads++;
        // Our synchronous drive never acquires a physical floppy FIQ.
        if(b->virtual_floppy && (a&~3u)==0x038e6640){
            static u32 flags;flags=b->rom[0xe6640/4]&~2u;return &flags;
        }
        return b->rom+((a&(b->size-1))>>2);
    }
    if(a<0x02000000){
        int pp=b->map[a>>b->shift];
        if(pp<0)goto fault;
        if(!(c->psr&3)){
            unsigned priv=b->perms[pp],os=(b->control>>12)&1;
            if(priv>=2?(!os||write):(priv&&write&&!os))goto fault;
        }
        a=((u32)pp<<b->shift)|(a&((1u<<b->shift)-1));
        b->logical++;
    }else if(!(c->psr&3))goto fault;
    if(a<0x03000000){
        if(write)b->ramwrites++;else b->ramreads++;
        return b->ram+((a&(RAM_SIZE-1))>>2);
    }
    b->learning=0;
    if(!write)b->io=ioread(a);
    return &b->io;
fault:
    b->learning=b->poll_phase=0;
    if(!b->unmapped)b->firstfault=a;
    b->unmapped++;return NULL;
}
static __attribute__((noinline)) void put_io(Arm *c,u32 a,u32 val,bool byte){
    Bus *b=active;
    if(byte)val=(val&255)*0x01010101u;
    if(b->touches<12){b->first[b->touches]=val;b->first_addr[b->touches]=a;}
    b->touches++;b->lastaddr=a;b->lastval=val;
    if(a<0x03400000)iowrite(c,a,val);
    else if(a<0x03600000){b->vid[val>>26]=val;b->vidwrites++;}
    else if(a<HIGH){
        b->memwrites++;
        unsigned index=(a>>17)&7;
        b->reg[index]=(a&0x1fffc)<<2;
        if(index==4){b->queued=1;b->ioc[32]&=~2u;}
        if(index==6){reload_audio(b);b->audio_time=0;}
        if(index==7){
            memset(b->direct_page,0,sizeof b->direct_page);
            memset(b->texture_page,0,sizeof b->texture_page);
            b->control=a&65535;b->shift=12+((a>>2)&3);
        }
    }else cam(b,a);
}
static __attribute__((noinline)) void slow_put(Arm *c,u32 a,u32 val,volatile u32 *ptr,bool byte){
    Bus *b=active;
    if(ptr!=&b->io){
        if(__builtin_expect(!b->learning,1))b->poll_phase=0;
        else if(byte?((volatile uint8_t*)ptr)[a&3]!=(uint8_t)val:*ptr!=val)b->learning=0;
        unsigned off=(unsigned)(ptr-b->ram)*4;
        // ptr is word aligned, including for byte writes. A single word
        // cannot touch a second physical code page.
        if(__builtin_expect(b->code_pages[off>>12],0))code_write(b,off,4);
        if(b->live){
            unsigned delta=off-b->reg[0];
            if(delta<81920 || off-b->reg[3]<256)b->learning=0;
            if(delta<81920){unsigned y=delta/320;b->dirty[y/32]|=1u<<(y&31);}
            if(off-b->reg[3]<256)b->cursor_dirty=1;
        }
        if(byte)((volatile uint8_t*)ptr)[a&3]=val;else *ptr=val;
        return;
    }
    put_io(c,a,val,byte);
}
void bus_put(Arm *c,u32 a,u32 val,volatile u32 *ptr,bool byte){
    Bus *b=active;
    if(ptr!=&b->io && !b->learning){
        unsigned off=(unsigned)(ptr-b->ram)*4;
        if(!b->code_pages[off>>12] && off-b->reg[0]>=81920 && off-b->reg[3]>=256){
            b->poll_phase=0;
            if(byte)((volatile uint8_t*)ptr)[a&3]=val;else *ptr=val;
            return;
        }
    }
    slow_put(c,a,val,ptr,byte);
}
#include "wait.inc"
#include "poll.inc"
// Group only complete idle intervals. Stop at the first boundary where
// a device can change state. Use the normal 64-step path for queued input.
// Head and tail are monotonic queue indices. XOR is zero exactly when empty.
// Only the zero/nonzero result matters for signed mouse deltas.
static __attribute__((noinline)) unsigned idle_chunk(Bus *b,unsigned budget){
    if(budget<128 || b->loop>=2048 || b->unmapped>128 || !b->live ||
       ((b->head^b->tail) | b->poll | (unsigned)b->dx | (unsigned)b->dy) ||
       (b->ioc[16]&b->ioc[24]) || (b->ioc[32]&b->ioc[40]) ||
       (b->ioc[48]&b->ioc[56]))return 64;
    unsigned limit=budget&~63u;
    unsigned elapsed=b->ticks-b->vsync;
    if(elapsed>=160000)return 64;
    unsigned until=160000-elapsed;
    if(b->delay && b->delay<until)until=b->delay;
    for(unsigned i=0;i<2;i++)if(b->running&(1u<<i)){
        if(!b->timer[i])return 64;
        if(b->timer[i]<=until/4)until=b->timer[i]*4;
    }
    if((b->control&0x800) && b->soundend){
        unsigned period=64*((b->vid[48]&255)+2);
        if(b->audio_time>=period)return 64;
        if(period-b->audio_time<until)until=period-b->audio_time;
    }
    unsigned n=(until+63)&~63u;
    return n<limit?n:limit;
}
static inline __attribute__((always_inline)) void advance_slices(Arm *c,u32 budget,bool joining){
    Bus *b=active;
    while(budget&&!b->reason){
        unsigned start=budget;
        // Keep servicing the IOC, keyboard, sound and VSYNC during a
        // desktop yield. Wake before executing any interrupt handler.
        if(__builtin_expect(b->idle_left!=0,0) &&
           (c->pending || b->head!=b->tail || b->dx || b->dy || b->delay ||
            b->poll || b->stage || !b->desktop_idle || b->reference ||
            b->vid[56]!=0xe000007a || c->r[15]!=0x03870d1c))b->idle_left=0;
#ifdef A3000_LIVE_LOG
        // Only a staged, catalogued native save can arm this. Nothing in
        // the interpreter's instruction dispatch or translation loops.
        bool helper=false;
        if(joining && pl_live_service){
            pl_live_step(c);
            helper=pl_guest_running();
        }
#else
        (void)joining;
        const bool helper=false;
#endif
        bool wait=!helper&&budget>=64&&waiting(b,c);
        bool replay=!helper && !wait && b->poll_phase && !b->reference && poll_ready(b,c);
        do{
            // Poll replay and already executed steps have no CPU work
            // until the next event. Coalesce only whole service periods
            // within the covered prefix. A partial tail still runs below.
            unsigned chunk=budget>64?64:budget;
            if(wait || replay)chunk=budget>=64?idle_chunk(b,budget):budget;
            else if(b->ahead>=128 && budget>=128)chunk=idle_chunk(b,b->ahead<budget?b->ahead:budget);
#ifdef A3000_LIVE_LOG
            if(__builtin_expect(helper,0))pl_guest_execute(c,chunk);
            else
#endif
            if(__builtin_expect(b->idle_left!=0,0)){
                unsigned limit=b->idle_left<budget?b->idle_left:budget;
                chunk=limit>=128?idle_chunk(b,limit):limit>64?64:limit;
                b->idle_steps+=chunk;b->idle_left-=chunk;
            }else if(b->ahead){
                unsigned n=b->ahead;
                if(n>=chunk)b->ahead=n-chunk;
                else{
                    b->ahead=0;
                    b->lookahead=budget-chunk;
                    execute(c,chunk-n);
                    b->lookahead=0;
                }
            }else if(!wait && !replay){
                if(b->size==ROM_SIZE && !b->reference){
                    if((!b->poll_phase && c->r[0]!=176) || !poll_slice(b,c,chunk)){
                        b->lookahead=budget-chunk;
                        unsigned n=b->code_end && c->r[13]==15?continue_indexed(c,chunk):0;
                        if(n<chunk)execute(c,chunk-n);
                        else b->ahead=n-chunk;
                        b->lookahead=0;
                    }
                }else execute_v3(c,chunk);
            }
            budget-=chunk;
            b->ticks+=chunk;
            // With no delayed byte, queued key, poll or motion, service_input is a no-op.
            if(__builtin_expect(b->delay | (b->head^b->tail) | b->poll | (unsigned)b->dx | (unsigned)b->dy,0))
                service_input(b,chunk);
            sound_step(b,chunk);
            for(unsigned i=0;i<2;i++)if(b->running&(1u<<i)){
                unsigned dt=chunk/4;
                if(b->timer[i]<=dt){
                    b->ioc[16]|=32<<i;b->timer[i]=b->latch[i]+1;
                }else b->timer[i]-=dt;
            }
            if(b->ticks-b->vsync>=160000){b->vsync=b->ticks;b->ioc[16]|=8;}
            events(c);
            if(b->loop>=2048)b->reason=1;
            if(b->unmapped>128)b->reason=2;
            if(!b->live&&c->exceptions>100000)b->reason=3;
        }while((wait?budget>=64:replay && budget) && !c->pending && !b->reason);
        if(replay)replay_poll(b,c,start-budget);
        if(wait)advance_wait(b,c,start-budget);
    }
}
#ifdef A3000_LIVE_LOG
// Keep the optional scheduler out of the 64-step hot loop. The two
// specialisations use identical IOC/timer accounting. A DiscOp can arm
// service during a slice, which then switches on the next advance call.
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((noinline,section(".flashdata.pl_scheduler")))
#endif
static
void advance_join(Arm *c,u32 budget){advance_slices(c,budget,true);}
#endif
void advance(Arm *c,u32 budget){
#ifdef A3000_LIVE_LOG
    if(__builtin_expect(pl_live_service,0)){advance_join(c,budget);return;}
#endif
    advance_slices(c,budget,false);
}
int diagnostic(Bus *b,Arm *c,volatile u32 *ram){
    // The bus uses the same pointer type for RAM and ROM. bus_ptr only
    // exposes ROM on reads, so the boot diagnostic can run in place.
    reset_bus(b,c,ram,(volatile u32 *)diag_rom,sizeof diag_rom);
    advance(c,128);
    int ok=b->high==HIGH+64&&!b->overlay&&b->shift==13&&b->camwrites==1&&
        b->memwrites==2&&b->vidwrites==1&&b->ioc[24]==32&&c->exceptions==1&&
        c->last_vector==8&&!b->unmapped&&ram[64]==0x55aa33cc&&ram[65]==0x600d0007&&
        c->r[15]==HIGH+0xb8;
    active=NULL;return ok;
}

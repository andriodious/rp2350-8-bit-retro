// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "arm2.h"
#include <stdbool.h>
enum { COLUMN_OPS=46, COLUMN_BYTES=4*COLUMN_OPS };
enum { RAM_SIZE=2<<20, ROM_SIZE=2<<20, HIGH=0x3800000 };
typedef struct {
 volatile u32 *ram,*rom;
 uint8_t nv[256],index,bit,data,pull,phase,nack;unsigned nvreads,nvwrites;
 u32 virtual_floppy,probes,size,overlay,slots,pc[16],op[16],first[12],first_addr[12],touches;
 u32 high,romreads,ramreads,ramwrites,logical,ioread,iowrite,vidwrites,camwrites,memwrites,unmapped;
 u32 lastaddr,lastval,firstfault,firstfaultpc,firstvec,reg[8],vid[64],control;
 // The CAM supplies seven physical bits. Reserve -1 for an unmapped page.
 int8_t map[8192];
 int16_t rev[128];
 uint8_t perms[128],ioc[128];
 u32 shift,io,timeout,ticks,timer[2],latch[2],tick[2],running,vsync;
 unsigned batched,dirty[8],wimp,scansteps,cursor_dirty;
 unsigned release_at,live,reference,rx,delay,mode,stage,second,tx,reads,acks,keys,mouse,head,tail,queue[128],poll; int dx,dy;
 u32 start,prev,loop,maxloop,reason;
 unsigned poll_ok,wait_steps,ram_steps,key_ok,key_steps;
 unsigned soundbase,soundend,soundpos,audio_time,queued,reloads,samples,audible;
 // Physical byte interval for a decoded RAM run, invalidated by any alias.
 unsigned code_first,code_end,indexed_steps;
 struct { uint8_t dest,shift; } packing[32];
 unsigned poll_phase,learning,poll_steps;
 // 32 KiB user-read translations. Zero denotes a miss, 1..64 a RAM page.
 uint8_t texture_page[1024];
 unsigned column_end,column_steps,fill_steps,slope_steps;
 unsigned unpack_steps,bget_steps,bget_ok,poll_period;
 // Extra budget beyond this service slice and event-safe steps already executed.
 unsigned lookahead,ahead;
 unsigned divide_end,linked;
 unsigned translated_ok,thumb_steps,alu_steps,motion_steps;
 // Conservative physical page history. Only reset_bus clears it.
 // False positives use the normal line and trace invalidation checks.
 uint8_t code_pages[RAM_SIZE/4096];
 unsigned rotation_end; // Exclusive physical end of verified rotation code.
 // Unrestricted 32 KiB pages only. Flush on CAM or MEMC control changes.
 volatile u32 *direct_page[1024];
 // Exclusive physical bounds for checked geometry instruction sequences.
 unsigned packet_end,scale_end,face_end;
 unsigned point_end; // Exclusive physical end of verified point projection.
 unsigned extent_end;
 unsigned offset_end;
 unsigned basis_end;
 unsigned sample_end; // Exclusive end of verified four-sample RAM loop.
 // Verified ADF compatibility, cleared by reset_bus.
 unsigned elite_media,elite_clips;
 // Desktop scheduler idle hint, enabled only after startup.
 unsigned draw_ok,search_ok,line_ok,desktop_idle,idle_at,idle_clock,idle_left,idle_steps;
 // Number of key codes before each row of the standard ROM table.
 uint8_t scan_keys[129];
} Bus;
enum { KEY_TABLE=0x039208e4 };
enum { POINT_BYTES=50*4, DIVIDE_BYTES=353*4, TRACE_BYTES=0x864, ROTATION_OPS=71 };
// Every guest RAM writer, including bulk helpers and host-side patches,
// must notify this hook of its physical byte range before the next fetch.
extern uint8_t decoded_bits[];
void retire_ram(Bus *,unsigned,unsigned);
void invalidate_code(Bus *,unsigned,unsigned);
static inline void code_write(Bus*b,unsigned off,unsigned size){
    if(__builtin_expect(!b->code_pages[off>>12] && (off&4095)+size<=4096,1))return;
    invalidate_code(b,off,size);
}
extern Bus *active;
volatile u32 *bus_ptr(Arm *c,u32 a,bool write);
void bus_put(Arm *c,u32 a,u32 v,volatile u32 *ptr,bool byte);
void bus_trace(Arm *c,u32 pc,u32 op);
void reset_bus(Bus *b,Arm *c,volatile u32 *ram,volatile u32 *rom,u32 size);
void advance(Arm *c,u32 budget);
int diagnostic(Bus *b,Arm *c,volatile u32 *ram);
void key(Bus*,unsigned,bool);

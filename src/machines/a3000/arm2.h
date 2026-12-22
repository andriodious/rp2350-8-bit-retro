// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
typedef uint32_t u32;
enum { PCMASK=0x03fffffc, IRQMASK=1<<27, FIQMASK=1<<26 };
// Only the standalone interpreter uses this map. On the Presto it runs
// the startup tests (two pages, one alias and one unmapped page).
// The live machine always maps its RAM and ROM through Bus.
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
enum { PAGES=4 };
#else
enum { PAGES=512 };
#endif
#define NBIT 0x80000000u
#define ZBIT 0x40000000u
#define CBIT 0x20000000u
#define VBIT 0x10000000u
// R15 internally holds just the address of the next instruction.
// PSR includes flags, interrupt masks and mode in their original R15 positions.
typedef struct {
    u32 r[16],psr,usr[7],fiq[7],sp_lr[4][2],exceptions,last_vector,pending;
    u32 prefetched_pc,prefetched_op;
    volatile u32 *page[PAGES]; // 4 KiB standalone pages
    uint8_t ro[PAGES];
} Arm;
unsigned continue_indexed(Arm *cpu,unsigned slots);
void execute(Arm *cpu,unsigned slots);
void set_status(Arm *cpu,u32 psr);
void execute_v3(Arm *cpu,unsigned slots);
typedef struct {unsigned decodes,slow,regions,evictions,invalidated,cycles;} Stats;
extern Stats stats;
typedef struct {unsigned alu,mul,single,multi,branch,skip;} Profile;
Profile sample_mix(Arm *c,unsigned slots);
void rom_cache_init(void);

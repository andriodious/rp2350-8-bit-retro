// Single-owner ARM2 to Thumb-2 translator for indexed fetch blocks.
// The recogniser in indexed_decode validates every source word. Only
// the output register and shift are variable. Host addresses always
// come from the live translation table and trusted physical RAM base.
// Scratch registers hold the entire result until the final commit.
#if defined(__arm__) && defined(__thumb__) && !defined(NO_THUMB_INDEX)
#define THUMB_INDEX 1
enum { THUMB_GROUPS=16 };
extern const uint16_t ti_head[],ti_loop[],ti_pixel[],ti_pack[],ti_tail[],ti_end[];
__asm__(
".pushsection .text.ti_template,\"ax\",%progbits\n"
".syntax unified\n.thumb\n.balign 4\n"
"ti_head:\n"
"push.w {r0,r3-r11,lr}\n"
"ldm.w r0,{r8-r11}\n"
"ldrd r4,r5,[r0,#16]\n"
"ldrd r6,r7,[r0,#24]\n"
"mov.w r0,#-1\n"
"asrs r6,#5\n asrs r7,#5\n"
// r0 holds the high bytes of y and x in bits 31:24 and 15:8.
// Pack them together only on a tile change. The initial -1 cannot match.
// r12 holds the host tile base and [sp+4] saves the guest base.
// No writes or mapping changes can intervene within this read-only run.
// r2 points to the live direct-page table. A missing or protected
// page exits without committing. r1 holds the validated page pointer.
// The caller guarantees an aligned guest table with 256 KiB of address space.
// r3 is the verified first group in this translated block.
// Only a complete group can enter the single-tile copy. Each signed
// step is at most 2^26. Fifteen monotone steps cannot wrap a full
// coordinate and return to the same top byte through another tile.
"cbz r1,4f\n"
"sub.w lr,r4,r6,lsl #4\n add lr,r6\n eor.w lr,lr,r4\n"
"lsrs.w lr,lr,#24\n bne 4f\n"
"sub.w lr,r5,r7,lsl #4\n add lr,r7\n eor.w lr,lr,r5\n"
"lsrs.w lr,lr,#24\n it eq\n moveq r3,r1\n"
"4: bx r3\n"
"ti_loop:\n"
"pkhtb r3,r5,r4,asr #16\n and.w r3,r3,#0xff00ff00\n"
"cmp r3,r0\n beq 3f\n mov r0,r3\n"
"ubfx lr,r3,#8,#8\n orr.w r3,lr,r3,lsr #16\n"
"ldr.w lr,[sp]\n ldr.w lr,[lr,#48]\n"
"add.w r3,lr,r3,lsl #2\n"
"lsr.w lr,r3,#15\n"
"ldr.w r1,[r2,lr,lsl #2]\n cbz r1,1f\n"
"ubfx r3,r3,#0,#15\n ldr.w r12,[r1,r3]\n"
"str.w r12,[sp,#4]\n"
// A 256-byte tile wholly within one 32 KiB page needs just one
// translation. Roll back straddling tiles to the per-byte C path.
"ubfx r3,r12,#0,#15\n cmp.w r3,#0x7f00\n bhi 1f\n"
"cmp.w r12,#0x02000000\n bcs 1f\n"
"lsr.w lr,r12,#15\n ldr.w r1,[r2,lr,lsl #2]\n cbz r1,1f\n"
"add.w r12,r1,r3\n b 3f\n"
"1: add sp,#8\n movs r0,#0\n pop.w {r4-r11,pc}\n"
"3: ti_pixel: ubfx r3,r4,#20,#4\n"
"ubfx lr,r5,#20,#4\n"
"add.w r3,r3,lr,lsl #4\n"
"ldrb.w r3,[r12,r3]\n"
"2:\n"
"subs r4,r4,r6\n subs r5,r5,r7\n"
"ti_pack:\n"
"mov.w r8,r3\n"
"ti_tail:\n"
"pop {r0,r2}\n stm.w r0,{r8-r11}\n"
"strd r4,r5,[r0,#16]\n"
"str r3,[r0,#32]\n"
"adds r5,r5,r7\n"
"ubfx r5,r5,#20,#4\n"
"str r5,[r0,#36]\n"
"str r2,[r0,#40]\n"
"movs r0,#1\n pop.w {r4-r11,pc}\n"
"ti_end:\n.popsection\n");

static uint16_t translated[THUMB_GROUPS*80+64] __attribute__((aligned(4)));
typedef unsigned (*ThumbIndex)(u32*,volatile u32*,volatile u32*const*,uintptr_t);
static uintptr_t single_tile;
static uintptr_t group_entry[THUMB_GROUPS+1];
// High-stride spans change tiles frequently. Keep the table address in r0
// and translate the actual byte on every access, including page crossings.
extern const uint16_t ts_head[],ts_loop[],ts_tail[],ts_end[];
__asm__(
".pushsection .text.ts_template,\"ax\",%progbits\n"
".syntax unified\n.thumb\n.balign 4\n"
"ts_head:\n"
"push.w {r0,r4-r11,lr}\n"
"ldm.w r0,{r8-r11}\n"
"ldrd r4,r5,[r0,#16]\n"
"ldrd r6,r7,[r0,#24]\n"
"ldr r0,[r0,#48]\n"
"asrs r6,#5\n asrs r7,#5\n"
"bx r3\n"
"ts_loop:\n"
"lsrs r3,r5,#24\n lsls r3,#8\n orr.w r3,r3,r4,lsr #24\n"
"add.w r3,r0,r3,lsl #2\n"
"lsr.w lr,r3,#15\n ldr.w r1,[r2,lr,lsl #2]\n cbz r1,1f\n"
"ubfx r3,r3,#0,#15\n ldr.w r12,[r1,r3]\n"
"ubfx r3,r4,#20,#4\n ubfx lr,r5,#20,#4\n"
"add.w r3,r3,lr,lsl #4\n add r3,r12\n"
"cmp.w r3,#0x02000000\n bcs 1f\n"
"lsr.w lr,r3,#15\n ldr.w r1,[r2,lr,lsl #2]\n cbnz r1,2f\n"
"1: add sp,#4\n movs r0,#0\n pop.w {r4-r11,pc}\n"
"2: ubfx r3,r3,#0,#15\n ldrb r3,[r1,r3]\n"
"subs r4,r4,r6\n subs r5,r5,r7\n"
"mov.w r8,r3\n"
"ts_tail:\n"
"pop {r0}\n stm.w r0,{r8-r11}\n"
"strd r4,r5,[r0,#16]\n str r3,[r0,#32]\n"
"adds r5,r5,r7\n ubfx r5,r5,#20,#4\n"
"str r5,[r0,#36]\n str.w r12,[r0,#40]\n"
"movs r0,#1\n pop.w {r4-r11,pc}\n"
"ts_end:\n.popsection\n");
// Both templates consume the same decoded packing description. Only
// replace the private generated buffer between completed calls.
static bool streaming;
static unsigned contrary;
static __attribute__((noinline)) bool emit_index(Bus *b,bool stream){
    unsigned count=THUMB_GROUPS;
    const uint16_t *begin=stream?ts_head:ti_head,*loop=stream?ts_loop:ti_loop;
    const uint16_t *finish=stream?ts_tail:ti_tail,*end=stream?ts_end:ti_end;
    unsigned head=(uintptr_t)loop-(uintptr_t)begin;
    unsigned body=(uintptr_t)finish-(uintptr_t)loop;
    unsigned tail=(uintptr_t)end-(uintptr_t)finish;
    unsigned pixel=(uintptr_t)ti_tail-(uintptr_t)ti_pixel;
    unsigned extra=stream?0:body+(count-1)*pixel+tail;
    if(body<4 || pixel<4 || head+body*count+tail+extra>sizeof translated)return false;
    uint16_t *out=translated;
    memcpy(out,begin,head);out+=head/2;
    for(unsigned i=0;i<count;i++){
        unsigned d=8+b->packing[i].dest,s=b->packing[i].shift;
        group_entry[i]=(uintptr_t)out|1u;
        memcpy(out,loop,body);out+=body/2;
        // ADD.W Rd,Rd,r3,LSL #s or MOV.W Rd,r3
        out[-2]=s?0xeb00|d:0xea4f;
        out[-1]=((s>>2)<<12)|(d<<8)|((s&3)<<6)|3;
    }
    group_entry[count]=(uintptr_t)out|1u;
    memcpy(out,finish,tail);
    single_tile=0;
    if(!stream){
        out+=tail/2;
        single_tile=(uintptr_t)out|1u;
        // Copy the checked first translation, then just the packed
        // pixel suffix for the remaining 15 steps. All reads stay live.
        for(unsigned i=0;i<count;i++){
            unsigned size=i?pixel:body;
            memcpy(out,(void *)((group_entry[i+1]&~1u)-size),size);
            out+=size/2;
        }
        memcpy(out,finish,tail);
    }
    __asm volatile("dsb\n isb":::"memory");
    return true;
}
static bool translate_index(Bus *b,unsigned count){
    contrary=0;streaming=false;
    return count==THUMB_GROUPS && emit_index(b,false);
}
static inline unsigned fast_index(u32 *r,Bus *b,unsigned group){
    // Coordinates are advanced by signed deltas shifted right five.
    // At half a tile per step or above, favour direct byte translation.
    // Stick with the current template through short changes of stride.
    bool jump=(r[6]+0x10000000u)>=0x20000000u || (r[7]+0x10000000u)>=0x20000000u;
    if(jump==streaming)contrary=0;
    else if(++contrary>=32){
        if(emit_index(b,jump))streaming=jump;
        contrary=0;
    }
    return ((ThumbIndex)((uintptr_t)translated|1u))(r,(volatile u32 *)(group?0:single_tile),b->direct_page,group_entry[group]);
}
// End a partial invocation before the first pixel outside its budget.
// This SRAM template is private to core 0. The branch offset is derived
// only from template sizes and the verified group index.
static __attribute__((noinline)) unsigned partial_run(u32 *r,Bus *b,unsigned start,unsigned end){
    if(start>=end || end>=THUMB_GROUPS)return 0;
    volatile uint16_t *next=(volatile uint16_t *)(group_entry[end]&~1u);
    uintptr_t tail=group_entry[THUMB_GROUPS]&~1u;
    unsigned delta=tail-(uintptr_t)next-4;
    if(delta>2046)return 0;
    uint16_t saved=*next;
    *next=0xe000u|(delta>>1);
    __asm volatile("dsb\n isb":::"memory");
    unsigned ok=((ThumbIndex)((uintptr_t)translated|1u))(r,NULL,b->direct_page,group_entry[start]);
    *next=saved;
    __asm volatile("dsb\n isb":::"memory");
    return ok;
}
#endif

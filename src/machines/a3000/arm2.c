// SPDX-License-Identifier: GPL-3.0-only
#include "bus.h"
#include <stdbool.h>
static u32 *bank(Arm *c,unsigned mode,unsigned i){
    if(mode==1)return c->fiq+(i-8);
    if(i<13 || !mode)return c->usr+(i-8);
    return &c->sp_lr[mode][i-13];
}
void set_status(Arm *c,u32 psr){
    unsigned old=c->psr&3,mode=psr&3;
    if(old!=mode){
        for(unsigned i=8;i<=14;i++)*bank(c,old,i)=c->r[i];
        for(unsigned i=8;i<=14;i++)c->r[i]=*bank(c,mode,i);
    }
    c->psr=psr&~PCMASK;
}
static void restore(Arm *c,u32 p){
    if(c->psr&3)set_status(c,p);
    else c->psr=(p&0xf0000000u)|(c->psr&0x0fffffff);
}
static void trap(Arm *c,unsigned vec,u32 link){
    // The ROM walks unmapped logical pages during its MEMC power-on test.
    if(active&&active->wimp&&!active->live&&vec==16&&link==0x0380257c&&active->unmapped){
        active->probes++;if(!--active->unmapped)active->firstfault=0;
    }
    if(active && !active->firstvec){active->firstvec=vec;active->firstfaultpc=(link-(vec==16||vec==20?8:4))&PCMASK;}
    u32 old=c->psr;
    set_status(c,(old&~3u)|IRQMASK|(vec==28?FIQMASK|1:vec==24?2:3));
    c->r[14]=(link&PCMASK)|old;
    c->r[15]=vec;c->exceptions++;c->last_vector=vec;
}
static inline bool condition(unsigned cond,u32 p){
    bool n=p&NBIT,z=p&ZBIT,k=p&CBIT,v=p&VBIT,ok;
    switch(cond>>1){
        case 0:ok=z;break;case 1:ok=k;break;case 2:ok=n;break;case 3:ok=v;break;
        case 4:ok=k&&!z;break;case 5:ok=n==v;break;case 6:ok=!z&&n==v;break;
        default:ok=true;
    }
    return ok^(cond&1);
}
static inline u32 ror(u32 x,unsigned n){return (x>>(n&31))|(x<<((-n)&31));}
static inline u32 shift(u32 x,unsigned kind,unsigned n,bool reg,u32 *carry){
    if(!n){
        if(reg||!kind)return x;
        if(kind==3){u32 y=(*carry<<31)|(x>>1);*carry=x&1;return y;}
        n=32;
    }
    switch(kind){
        case 0:*carry=n<=32?(x>>(32-n))&1:0;return n<32?x<<n:0;
        case 1:*carry=n<=32?(x>>(n-1))&1:0;return n<32?x>>n:0;
        case 2:if(n>32)n=32;*carry=(x>>(n-1))&1;return (u32)((int32_t)x>>(n==32?31:n));
        default:x=ror(x,n);*carry=x>>31;return x;
    }
}
static inline volatile u32 *word(Arm *c,u32 addr,bool write){
    if(active)return bus_ptr(c,addr,write);
    unsigned p=addr>>12;
    if(p>=PAGES||!c->page[p]||(write&&c->ro[p]))return 0;
    return c->page[p]+((addr>>2)&1023);
}
static inline u32 nz(u32 x){return (x&NBIT)|(x?0:ZBIT);}
static inline u32 *userreg(Arm *c,unsigned i){
    unsigned m=c->psr&3;
    if(i>=8 && (m==1||(m&&i>=13)))return c->usr+(i-8);
    return c->r+i;
}
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
__attribute__((optimize("Os")))
#endif
static void multiple(Arm *c,u32 op,u32 pc){
    unsigned rn=(op>>16)&15, list=op&65535;
    bool load=op&(1<<20),up=op&(1<<23),pre=op&(1<<24),s=op&(1<<22);
    bool user=s&&(!load||!(list&32768));
    u32 base=rn==15?(pc+8)&PCMASK:c->r[rn];
    unsigned size=list?4*__builtin_popcount(list):64;
    if(!list)list=32768;
    u32 end=up?base+size:base-size,addr=(up?base:end)+4*(pre==up);
    bool wb=(op&(1<<21))&&rn!=15;
    unsigned first=__builtin_ctz(list);
    for(;list;list&=list-1,addr+=4){
        unsigned i=__builtin_ctz(list);
        volatile u32 *ptr=word(c,addr,!load);
        if(!ptr){trap(c,addr>>26?20:16,pc+8);return;}
        u32 *reg=user&&i<15?userreg(c,i):c->r+i;
        if(load){
            u32 val=*ptr;
            if(i==15){
                // LDM with PC and status restore must update the original mode bank.
                if(wb&&i==first)c->r[rn]=end;
                c->r[15]=val&PCMASK;if(s)restore(c,val);return;
            }
            else *reg=val;
        }else {
            u32 value=i==15?((pc+12)&PCMASK)|c->psr:wb&&i==rn&&i!=first?end:*reg;
            if(active)bus_put(c,addr,value,ptr,false);else *ptr=value;
        }
        if(i==first&&wb&&!(load&&rn==first))c->r[rn]=end;
    }
}
// Elite's unrolled line loop can advance y before plotting its last
// pixel. A 45-degree line ending at y=0 then attempts a byte on row -1.
// Only classify the precise unmapped top-edge store, never map the page.
static bool __attribute__((noinline)) elite_edge(Arm *c,u32 pc,u32 op,u32 addr){
    Bus *b=active;
    const unsigned base=0x1fd8000;
    if(!b||!b->elite_media||!b->live||b->overlay||b->shift!=15||
       b->vid[56]!=0xe000007c||b->unmapped!=1||b->firstfault!=addr||
       (c->psr&3)||op!=0xe4c61000||addr<base-320||addr>=base||
       b->map[addr>>15]>=0||b->map[base>>15]<0)return false;
    if(pc!=0x2809c&&pc!=0x280c8&&pc!=0x280f4&&pc!=0x28120)return false;
    u32 *r=c->r;
    if(r[6]!=addr||r[9]!=~0u||r[12]!=-320u||r[5]!=~0u||
       r[8]!=addr-(base-320)||r[7]!=r[0]+1||r[0]!=r[10]||r[0]>256)return false;
    int page=b->map[0x4db44>>15];
    if(page<0||page>=RAM_SIZE/32768||b->ram[page*8192+(0x5b44/4)]!=base)return false;
    b->elite_clips++;b->firstfault=0;b->unmapped--;
    return true;
}
// Keep the fetched and cached fallbacks in one body on the M33.
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((noinline,noclone,optimize("Os")))
#else
__attribute__((noinline))
#endif
static void interpret(Arm *c,unsigned slots,bool cached,u32 opcode){
    u32 *r=c->r;
    while(slots--){
        u32 pc=r[15],p=c->psr;
        if(c->pending&~p&(IRQMASK|FIQMASK)){
            trap(c,(c->pending&~p&FIQMASK)?28:24,pc+4);continue;
        }
        u32 op=opcode;
        if(!cached){
        volatile u32 *fetch=word(c,pc,false);
        if(!fetch){trap(c,12,pc+4);continue;}
        op=*fetch;
        if(c->prefetched_pc){
            if(c->prefetched_pc==pc)op=c->prefetched_op;
            c->prefetched_pc=0;
        }
        if(active)bus_trace(c,pc,op);
        }
        r[15]=(pc+4)&PCMASK;
        if(op>>28!=14&&!condition(op>>28,p))continue;
        unsigned rn=(op>>16)&15,rd=(op>>12)&15,rm=op&15;
        u32 a=rn==15?(pc+8)&PCMASK:r[rn],carry=(p>>29)&1;
        bool s=op&(1<<20);
        switch((op>>25)&7){
        case 5:
            if(op&(1<<24))r[14]=r[15]|p;
            r[15]=(pc+8+(op<<2))&PCMASK;continue;
        case 4:multiple(c,op,pc);continue;
        case 6:case 7:
            trap(c,(op&0x0f000000)==0x0f000000?8:4,pc+4);continue;
        case 2:case 3:{
            bool load=s,byte=op&(1<<22),pre=op&(1<<24);
            u32 off=op&4095;
            if(op&(1<<25)){
                if(op&16){trap(c,4,pc+4);continue;}
                off=shift(rm==15?((pc+8)&PCMASK)|p:r[rm],(op>>5)&3,(op>>7)&31,false,&carry);
            }
            u32 next=(op&(1<<23))?a+off:a-off,addr=pre?next:a;
            volatile u32 *ptr=word(c,addr,!load);
            if(!ptr){
                if(elite_edge(c,pc,op,addr))continue;
                trap(c,addr>>26?20:16,pc+8);continue;
            }
            volatile uint8_t *bp=(volatile uint8_t*)ptr+(addr&3);
            u32 value=rd==15?((pc+12)&PCMASK)|p:r[rd];
            if(load)value=byte?*bp:ror(*ptr,8*(addr&3));
            else if(active){
                // ARM2 has fetched the next instruction before the store lands.
                if((addr&~3u)==pc+4 && addr<0x02000000){
                    c->prefetched_pc=pc+4;c->prefetched_op=*ptr;
                }
                bus_put(c,addr,value,ptr,byte);
            }
            else if(byte)*bp=(uint8_t)value;else *ptr=value;
            if((!pre||(op&(1<<21)))&&rn!=15)r[rn]=next;
            if(load)r[rd]=rd==15?value&PCMASK:value;
            continue;
        }
        default:break;
        }
        u32 b;
        if(op&(1<<25)){
            unsigned rot=((op>>8)&15)*2;
            b=ror(op&255,rot);if(rot)carry=b>>31;
        }else{
            if((op&0x90)==0x90){
                if((op&0x0fc000f0)!=0x90||rn==15){trap(c,4,pc+4);continue;}
                u32 product=r[rm]*r[(op>>8)&15]+((op&(1<<21))?r[rd]:0);
                r[rn]=product;
                if(s)c->psr=(p&0x3fffffff)|nz(product);
                continue;
            }
            bool reg=op&16;
            b=rm==15?((pc+(reg?12:8))&PCMASK)|p:r[rm];
            if(op&0xff0)b=shift(b,(op>>5)&3,reg?r[(op>>8)&15]&255:(op>>7)&31,reg,&carry);
        }
        unsigned fn=(op>>21)&15;
        bool test=fn>=8&&fn<=11,arith=false;
        u32 result,overflow=p&VBIT;
        switch(fn){
            case 0:case 8:result=a&b;break;
            case 1:case 9:result=a^b;break;
            case 3:case 7:{u32 tmp=a;a=b;b=tmp;} // fall through
            case 2:case 6:case 10:b=~b; // fall through
            case 4:case 5:case 11:{
                u32 ci=(fn>=5&&fn<=7)?((p>>29)&1):(fn==2||fn==3||fn==10);
                result=a+b+ci;
                carry=result<a||(ci&&result==a);
                overflow=(~(a^b)&(a^result)&NBIT)>>3;
                arith=true;break;
            }
            case 12:result=a|b;break;case 13:result=b;break;
            case 14:result=a&~b;break;default:result=~b;
        }
        if(!test)r[rd]=rd==15?result&PCMASK:result;
        if(s){
            if(rd==15)restore(c,result);
            else c->psr=(p&0x0fffffff)|nz(result)|(carry<<29)|(arith?overflow:p&VBIT);
        }
    }
}

#if defined(__GNUC__) && !defined(__clang__)
__attribute__((noclone))
#endif
void execute_v3(Arm*c,unsigned slots){interpret(c,slots,false,0);}
static __attribute__((noinline)) void cached_step(Arm*c,u32 op){interpret(c,1,true,op);}
#include <string.h>
// Single-CPU four-way (desktop eight-way) set-associative cache. Full-page mappings are fixed during
// execute(). The caller may modify memory or remap pages between calls.
enum { SETS=64, WAYS=4, LINES=SETS*WAYS, WORDS=32, LINE_BYTES=WORDS*4 };
typedef struct {
    void *handler;
    union {
        struct {
            u32 arg;
            uint16_t pass;
            // Full bytes avoid shift/mask operations in the dispatch loop.
            // Non-device block transfers use either a register list or
            // four explicit indices. The device handler uses arg's low half.
            union {uint16_t list;struct {uint8_t d,m;};};
            uint8_t n;
            uint8_t s;
            uint8_t amount;
            union {uint8_t pack_shift,writeback;};
        };
        // Entry WORDS is a permanent null handler. Its unused operands
        // hold the physical source and virtual tag for the preceding line.
        struct {volatile u32 *source;u32 tag;};
    };
} Decoded;
typedef struct {
    Decoded ops[WORDS+1];
} Region;
static Region cache[LINES];
static unsigned edge_end,edge_kinds,span_end;
static uint8_t age[LINES];
// Only one virtual address can own a physical line at a time. The
// decoded branch targets depend on the guest PC, so retire the old
// owner even when its source bytes remain identical.
_Static_assert(LINE_BYTES==128 && LINES<=256,"RAM decoder index layout");
uint8_t decoded_bits[RAM_SIZE/LINE_BYTES/8];
static uint8_t owner[RAM_SIZE/LINE_BYTES];
static __attribute__((noinline)) void bind_ram(Region *line,volatile u32 *src,unsigned index){
    Region *old=cache+owner[index];
    if(old->ops[WORDS].source==src){
        old->ops[WORDS].source=NULL;
        for(unsigned i=0;i<WORDS;i++)old->ops[i].handler=NULL;
    }
    if(line->ops[WORDS].source)for(unsigned i=0;i<WORDS;i++)line->ops[i].handler=NULL;
    line->ops[WORDS].source=src;
    owner[index]=line-cache;
    active->code_pages[index>>5]|=1;
    decoded_bits[index>>3]|=1u<<(index&7);
}

// Reusing a cache entry can leave a stale reverse index. Check the
// physical pointer before touching handlers. A write spanning two lines
// may hit a decoded line even if the first one was never executed.
void retire_ram(Bus *b,unsigned off,unsigned bytes){
    unsigned last=(off+bytes-1)>>7;
    for(unsigned i=off>>7;i<=last;i++){
        Region *line=cache+owner[i];
        if(line->ops[WORDS].source==b->ram+i*WORDS){
            unsigned first=i==(off>>7)?(off>>2)&31:0;
            unsigned end=i==last?(((off+bytes-1)>>2)&31)+1:WORDS;
            for(unsigned j=first;j<end;j++)line->ops[j].handler=NULL;
        }else decoded_bits[i>>3]&=~(1u<<(i&7));
    }
}
static __attribute__((noinline)) void retire_runs(Bus*b,unsigned off,unsigned size){
    if(off<span_end && off+size>span_end-112)span_end=0;
    if(off<edge_end && off+size>edge_end-4096)edge_end=0;
    if(b->divide_end && off<b->divide_end+(TRACE_BYTES-DIVIDE_BYTES) &&
       off+size>b->divide_end-DIVIDE_BYTES)b->divide_end=b->linked=0;
    if(off<b->packet_end && off+size>b->packet_end-100)b->packet_end=0;
    if(off<b->scale_end && off+size>b->scale_end-148)b->scale_end=0;
    if(off<b->face_end && off+size>b->face_end-64)b->face_end=0;
    if(off<b->rotation_end && off+size>b->rotation_end-ROTATION_OPS*4)b->rotation_end=0;
    if(off<b->column_end && off+size>b->column_end-COLUMN_BYTES)b->column_end=0;
    if(off<b->offset_end && off+size>b->offset_end-112*4)b->offset_end=0;
    if(off<b->sample_end && off+size>b->sample_end-88)b->sample_end=0;
    if(off<b->extent_end && off+size>b->extent_end-57*4)b->extent_end=0;
    if(off<b->basis_end && off+size>b->basis_end-80)b->basis_end=0;
    if(off<b->point_end && off+size>b->point_end-POINT_BYTES)b->point_end=0;
    if(off<b->code_end && off+size>b->code_first)b->code_end=0;
}
// Keep the uncommon checks out of each inlined RAM writer.
__attribute__((noinline)) void invalidate_code(Bus *b,unsigned off,unsigned size){
    if(__builtin_expect((decoded_bits[off>>10]&(1u<<((off>>7)&7))) ||
        ((off&127)+size>128),0))retire_ram(b,off,size);
    // Bit 0 tracks decoded lines, bit 1 tracks specialised instruction runs.
    // Writes spanning pages must check every cached physical range.
    if(!(b->code_pages[off>>12]&2) && (off&4095)+size<=4096)return;
    retire_runs(b,off,size);
}
// Use the normal bus for overlays, physical addresses and permission faults.
static __attribute__((noinline)) volatile u32 *refill_direct(Bus*b,u32 addr){
    if(b->shift!=15)return 0;
    int pp=b->map[addr>>15];
    if(pp<0 || b->perms[pp])return 0;
    return b->direct_page[addr>>15]=b->ram+((pp&63)<<13);
}
static inline __attribute__((always_inline)) volatile u32 *mapped_word(Arm*c,u32 addr,bool write){
    Bus *b=active;
    if(addr<0x02000000 && !b->overlay){
        volatile u32 *page=b->direct_page[addr>>15];
        if(page || (page=refill_direct(b,addr))){
            b->logical++;
            if(write)b->ramwrites++;else b->ramreads++;
            return page+((addr&32767)>>2);
        }
    }
    return bus_ptr(c,addr,write);
}
// Keep a single mapping for every live decoded line. Switch only at
// a cache miss, after sustained indexed work, before selecting a new line.
static unsigned line_fold=3;
static inline unsigned set_base(u32 addr,unsigned ways){
    unsigned line=addr>>7;
    return ((line^(line>>line_fold))*ways)&(LINES-1);
}
static inline void reset_tags(void){
    for(unsigned j=0;j<LINES;j++)cache[j].ops[WORDS].tag=~0u;
}
void rom_cache_init(void){span_end=edge_end=0;line_fold=3;reset_tags();memset(decoded_bits,0,sizeof decoded_bits);stats=(Stats){0};}
static uint8_t watched[PAGES];
Stats stats;

// Flag all writable aliases of each fetched physical page. Physical pages
// are non-overlapping or exactly aliased, as in the v3 page table.
static void watch_page(Arm *c,unsigned page){
    if(watched[page])return;
    unsigned aliases=0;
    for(unsigned i=0;i<PAGES;i++)if(c->page[i]==c->page[page]){
        watched[i]=2;aliases++;
    }
    if(aliases==1)watched[page]=1;
}
// Two-bit re-reference prediction. A reused line outranks fresh lines.
// Under sustained misses, age all candidates until one can retire.
static uint8_t recent[512];
// ROM modules separated by 64 KiB used to overwrite each other's hints.
// Keep RAM hints identical to fast_jump. Always verify the full tag.
static inline unsigned recent_index(u32 tag){
    if(tag>=HIGH)tag^=tag>>3;
    return (tag>>7)&511;
}
static __attribute__((noinline)) Region *acquire_miss(Arm *c,u32 tag){
    // Direct hint for a recently executed branch target. Validate the
    // full tag on every hit, including after reset or replacement.

    _Static_assert(LINES<=256,"cache hint index overflow");
    unsigned hash=recent_index(tag);
    if(active && line_fold!=8){
        // Draw spreads code across widely separated ROM modules.
        // Keep the boot and Mode 13 layouts, including the existing
        // indexed-rendering threshold. Never switch with live tags.
        unsigned fold=active->indexed_steps>=65536?8:
            (active->desktop_idle && active->vid[56]==0xe000007a?9:3);
        if(line_fold!=fold){reset_tags();line_fold=fold;}
    }
    // Only Mode 12 uses eight ways. The layout changes at reset_tags()
    // above, never while decoded tags from the previous mapping are live.
    unsigned ways=line_fold==9?8:WAYS;
    unsigned base=set_base(tag,ways),victim=LINES,oldest=0;
    for(unsigned j=base;j<base+ways;j++){
        if(cache[j].ops[WORDS].tag==tag){age[j]=0;recent[hash]=j;return cache+j;}
        if(cache[j].ops[WORDS].tag==~0u){victim=j;oldest=4;}
        else if(victim==LINES||age[j]>oldest){oldest=age[j];victim=j;}
    }
    Region *line=cache+victim;
    if(oldest<4){
        stats.evictions++;
        for(unsigned j=base;j<base+ways;j++)age[j]+=3-oldest;
    }
    // Give most new lines low priority. Occasionally insert at age
    // two so a sequential stream cannot pin stale lines indefinitely.
    age[victim]=(stats.regions&31) ? 3 : 2;
    if(!active)watch_page(c,tag>>12);
    line->ops[WORDS].tag=tag;
    line->ops[WORDS].source=active?(tag<HIGH?NULL:active->rom+((tag&(ROM_SIZE-1))>>2)):c->page[tag>>12]+((tag&4095)>>2);
    #if defined(__GNUC__) && !defined(__clang__)
    #pragma GCC unroll 32
    #endif
    for(unsigned i=0;i<WORDS;i++)line->ops[i].handler=0;
    stats.regions++;
    recent[hash]=victim;
    return line;
}
static inline __attribute__((always_inline)) Region *acquire(Arm *c,u32 tag){
    unsigned hit=recent[recent_index(tag)];
    if(__builtin_expect(cache[hit].ops[WORDS].tag==tag,1)){
        age[hit]=0;
        return cache+hit;
    }
    return acquire_miss(c,tag);
}
static inline void discard(Decoded *op){
    if(op->handler){op->handler=0;stats.invalidated++;}
}
static __attribute__((noinline)) void invalidate(Arm *c,u32 addr,unsigned n){
    if(watched[addr>>12]==1){
        for(unsigned i=0;i<n;i++,addr+=4){
            unsigned ways=line_fold==9?8:WAYS;
            unsigned base=set_base(addr,ways);
            for(unsigned j=base;j<base+ways;j++)
                if(cache[j].ops[WORDS].tag==(addr&~127u)){
                    discard(&cache[j].ops[(addr>>2)&31]);
                    break;
                }
        }
        return;
    }
    // The same physical page can appear under several guest addresses.
    unsigned offset=(addr&4095)>>2;
    for(unsigned j=0;j<LINES;j++){
        Region *line=&cache[j];
        if(line->ops[WORDS].tag==~0u || c->page[line->ops[WORDS].tag>>12]!=c->page[addr>>12])continue;
        unsigned start=(line->ops[WORDS].tag&4095)>>2;
        for(unsigned i=0;i<n;i++){
            unsigned pos=offset+i-start;
            if(pos<WORDS)discard(line->ops+pos);
        }
    }
}
// ARM2 2-bit Booth step count. One nominal clock per S, N or I cycle.
// Timing is reported only for slices with no fallback instructions.
static inline unsigned mul_cycles(u32 x){
    unsigned m=(34u-__builtin_clz(x|1u))/2;
    return m>16?16:m;
}
static inline u32 arithmetic_flags(u32 p,u32 a,u32 b,u32 x,bool carry){
    return (p&0x0fffffff)|nz(x)|(carry?CBIT:0)|((~(a^b)&(a^x)&NBIT)>>3);
}
// The ARM2 NZCV bits occupy the same positions in APSR.
static inline u32 sub_psr(u32 p,u32 a,u32 b){
#if defined(__ARM_ARCH_8M_MAIN__) && defined(__thumb__)
    u32 flags;
    __asm__("cmp %1,%2\n mrs %0,apsr" : "=r"(flags) : "r"(a),"r"(b) : "cc");
    return (p&0x0fffffffu)|(flags&0xf0000000u);
#else
    return arithmetic_flags(p,a,~b,a-b,a>=b);
#endif
}
static inline u32 add_psr(u32 p,u32 a,u32 b){
#if defined(__ARM_ARCH_8M_MAIN__) && defined(__thumb__)
    u32 flags;
    __asm__("cmn %1,%2\n mrs %0,apsr" : "=r"(flags) : "r"(a),"r"(b) : "cc");
    return (p&0x0fffffffu)|(flags&0xf0000000u);
#else
    return arithmetic_flags(p,a,b,a+b,a+b<a);
#endif
}
static inline bool scan_word(Bus*b,u32 a,u32 *dest){
    if(a&3)return false;
    if(a>=0x03400000 && a<0x04000000 && a!=0x038e6640){
        *dest=b->rom[(a&(ROM_SIZE-1))>>2];b->romreads++;return true;
    }
    if(a>=0x02000000)return false;
    unsigned sh=b->shift;int pp=b->map[a>>sh];
    if(pp<0)return false;
    u32 off=((u32)pp<<sh)|(a&((1u<<sh)-1));
    *dest=b->ram[(off&(RAM_SIZE-1))>>2];b->ramreads++;b->logical++;return true;
}
static inline u32 clip_rect(u32 *r,u32 p){
    if((int32_t)r[6]<(int32_t)r[2])r[6]=r[2];
    if((int32_t)r[7]<(int32_t)r[3])r[7]=r[3];
    if((int32_t)r[8]>(int32_t)r[4])r[8]=r[4];
    if((int32_t)r[9]>(int32_t)r[5])r[9]=r[5];
    if((int32_t)r[6]<(int32_t)r[8])return sub_psr(p,r[7],r[9]);
    else return sub_psr(p,r[6],r[8]);
}
#include "desktop_line.inc"
#include "desktop_move.inc"

// Fold complete rows only. The caller has already checked the scan code,
// supervisor mode and event horizon. Always re-read the live bitmap and
// handle any nonzero word, partial row or unmapped address normally.
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
__attribute__((noinline,optimize("Os")))
#else
__attribute__((noinline))
#endif
static unsigned quiet_scan(Bus *b,u32 *r,u32 *flags,u32 *pc,unsigned room){
    if(!b->elite_media || !b->live || r[0]!=KEY_TABLE || b->shift!=15 || !b->scan_keys[128])return 0;
    volatile u32 *map=line_ram(b,r[11]+76,16);
    if(!map || (map[0]|map[1]|map[2]|map[3]))return 0;
    unsigned start=r[1],pending=0,used=0;
    if(*pc==0x03824aec){
        // The first LDR has already retired. Its register is authoritative.
        for(u32 w=r[3];w!=~0u;w=0xff000000u|(w>>8)){
            if((w&255)>=128)return 0;
            pending++;
        }
        start++;
        used=5+12*pending;
    }
    // Six instructions per row including LDR, and twelve per unpressed
    // key. Leave an exact fit to the original loop. It may exit with
    // five slots left before the final CMN.
    unsigned low=start,high=128,base=b->scan_keys[start];
    while(low<high){
        unsigned mid=(low+high+1)/2;
        if(used+6*(mid-start)+12*(b->scan_keys[mid]-base)<room)low=mid;
        else high=mid-1;
    }
    unsigned rows=low-start,keys=b->scan_keys[low]-base;
    b->romreads+=rows;
    b->ramreads+=keys+pending;b->logical+=keys+pending;
    if(keys+pending)r[2]=r[5]=0;
    r[3]=~0u;r[1]=low;
    *flags=(*flags&0x0fffffffu)|CBIT|nz(low^128);
    *pc=low==128?0x03824b28:0x03824ae8;
    return used+6*rows+12*keys;
}
static __attribute__((noinline))
unsigned clip_entry_run(Bus *b,u32 *r,u32 *flags,u32 *next_pc,unsigned slots){
    u32 p=*flags;
    // STMFD, mode check and bounds load. Complete all accesses in guest
    // order, including when a workspace alias overlaps the stack.
    if(slots<6 || b->overlay || b->learning || b->poll_phase || b->shift!=15 ||
       b->reference || b->vid[56]!=0xe000007a || r[12]>0x01fff754)return 0;
    u32 sp=r[13]-20,workspace=r[12];
    volatile u32 *stack=line_ram(b,sp,20),*mode=line_ram(b,workspace+0x8a8,4);
    volatile u32 *bounds=line_ram(b,workspace+44,16);
    if(!stack || !mode || !bounds || ((sp&4095)>4076))return 0;
    if(!(p&3) && (b->perms[(unsigned)b->map[sp>>15]] ||
        b->perms[(unsigned)b->map[(workspace+0x8a8)>>15]] ||
        b->perms[(unsigned)b->map[(workspace+44)>>15]]))return 0;
    unsigned off=(unsigned)(stack-b->ram)*4;
    if(b->code_pages[off>>12] || off+16-b->reg[0]<81936 || off+16-b->reg[3]<272)
        return 0;
    stack[0]=r[2];stack[1]=r[3];stack[2]=r[4];stack[3]=r[5];stack[4]=r[14];
    r[13]=sp;r[14]=*mode;p=sub_psr(p,r[14],1);
    b->ramwrites+=5;b->ramreads++;b->logical+=6;
    if(r[14]<=1){
        // The conditional return uses the original saved registers.
        *next_pc=stack[4]&PCMASK;r[13]+=20;
        b->ramreads+=5;b->logical+=5;*flags=p;return 4;
    }
    r[14]=workspace+44;
    r[2]=bounds[0];r[3]=bounds[1];r[4]=bounds[2];r[5]=bounds[3];
    b->ramreads+=4;b->logical+=4;
    // Clamping can immediately reject the rectangle. Keep the actual
    // stack stores visible and consume the conditional return in the same slice.
    if(slots>=17){
        p=clip_rect(r,p);
        *flags=p;
        if(((p&NBIT)!=0)==((p&VBIT)!=0)){
            for(unsigned i=0;i<4;i++)r[i+2]=stack[i];
            *next_pc=stack[4]&PCMASK;r[13]+=20;
            b->ramreads+=5;b->logical+=5;return 17;
        }
        *next_pc=0x0386d8c8;return 17;
    }
    *flags=p;*next_pc=0x0386d89c;return 6;
}

#include "desktop_search.inc"
// RISC OS masked word copy. Preserve forward order even for aliased pages.
// Only batch whole LDR/AND/EOR/STR/TEQ/BNE iterations within this slice.
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((section(".flashdata.mask_copy")))
#endif
static __attribute__((noinline))
unsigned mask_copy(Bus *b,u32 *r,u32 psr,unsigned slots){
    if(slots<6 || !(psr&3) || b->shift!=15 || b->overlay || b->reference ||
       b->learning || b->poll_phase || r[6]<=r[5] || ((r[6]-r[5])&3))return 0;
    unsigned n=(r[6]-r[5])/4;
    if(n>slots/6)n=slots/6;
    if(n>1024)n=1024;
    volatile u32 *src=line_ram(b,r[4],4*n),*dst=line_ram(b,r[5],4*n);
    if(!src || !dst)return 0;
    unsigned off=(unsigned)(dst-b->ram)*4,last=off+4*n-1;
    if((off>>12)!=(last>>12) || b->code_pages[off>>12] ||
       last-b->reg[0]<81920+4*n-1 || last-b->reg[3]<256+4*n-1)return 0;
    u32 val=0;
    for(unsigned i=0;i<n;i++){
        val=(src[i]&r[1])^r[2];
        dst[i]=val;
    }
    r[9]=val;r[4]+=4*n;r[5]+=4*n;
    b->logical+=2*n;b->ramreads+=n;b->ramwrites+=n;
    return n*6;
}

#include "indexed.inc"

// A reused physical page may still have its historical code bit. Preserve
// specialised runs and check every reverse owner before clearing that bit.
// Stale owners are harmless only when their source no longer matches.
static __attribute__((noinline)) unsigned page_live(Bus *b,unsigned page){
 if(b->code_pages[page]!=1)return b->code_pages[page];
 for(unsigned i=page*32;i<page*32+32;i++){
   if(cache[owner[i]].ops[WORDS].source==b->ram+i*WORDS)return 1;
 }
 b->code_pages[page]=0;
 return 0;
}
#include "blit.inc"
#include "edge.inc"
#include "rle.inc"
#include "unpack.inc"
#include "bget.inc"
// The indexed block can finish beyond this service slice. Use only
// the unspent part of the original window for its verified store tail.
// Recheck the entire horizon before allowing stores, including DMA guards
// in texture_tail. Do not let the nested run borrow another window.
static __attribute__((noinline)) unsigned dispatch_index(Arm *c,u32 *pc,u32 *psr,
        unsigned slots,unsigned off){
    Bus *b=active;
    unsigned used=indexed_run(b,c->r,off,slots);
    b->indexed_steps+=used;
    *pc+=4*used;
    if(used<=slots)return used;
    unsigned extra=b->lookahead;
    if(!extra || extra>1024 || used+3>slots+extra ||
       off+4*used!=b->code_end || !texture_window(b,extra))return used;
    b->lookahead=0;
    used+=texture_tail(c,pc,psr,slots+extra-used);
    b->lookahead=extra;
    return used;
}
// Continue a write-watched RAM run without entering the general decoder.
unsigned continue_indexed(Arm *c,unsigned slots){
    Bus *b=active;
    u32 pc=c->r[15];
    if(pc<0x8000 || pc>=0x02000000 || (c->psr&3) || c->pending ||
       c->prefetched_pc || b->overlay || !b->live)return 0;
    volatile u32 *v=indexed_read(b,pc);
    if(!v)return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(off<b->code_first || off>=b->code_end)return 0;
    unsigned n=dispatch_index(c,&c->r[15],&c->psr,slots,off);
    b->ram_steps+=n;b->slots+=n;b->ramreads+=n;b->logical+=n;
    return n;
}
static __attribute__((noinline)) unsigned memory_run(Arm *c,volatile u32 *ins,u32 *flags,u32 *pc,unsigned slots){
    if(*pc==0x0381ce40){
        if(ins[0]!=0xe4949004 || ins[1]!=0xe0099001 || ins[2]!=0xe0299002 ||
           ins[3]!=0xe4859004 || ins[4]!=0xe1350006 || ins[5]!=0x1afffff9)return 0;
        unsigned n=mask_copy(active,c->r,*flags,slots);
        if(n){
            *flags=(*flags&~(NBIT|ZBIT))|nz(c->r[5]^c->r[6]);
            if(c->r[5]==c->r[6])*pc+=24;
            active->batched+=n-1;
        }
        return n;
    }
    // All decoded forms use the direct memory handler on a guard miss.
    if(*ins!=0xe5903004)return plot_bytes(c,ins,*flags,pc,slots);
    // LDR key,[node,#4]; CMP key,limit; MOVGT prev,node;
    // LDRGT node,[node]; BGT back. Both loads share a mapped page.
    u32 *r=c->r,p=*flags,here=*pc;
    unsigned used=0;
    if(!(p&3) && ins[1]==0xe1530001 && ins[2]==0xc1a04000 &&
       ins[3]==0xc5900000 && ins[4]==0xcafffffa){
        unsigned reads=0, limit=slots, extra=active->lookahead;
        if(extra && extra<=1024 && !c->pending && texture_window(active,extra))limit+=extra;
        if(limit<5)return 0;
        u32 page=~0u;
        volatile u32 *base=NULL;
        do{
            if((r[0]&3) || (r[0]&4095)>4088)break;
            if((r[0]&~4095u)!=page){
                page=r[0]&~4095u;
                base=indexed_read(active,page);
                if(!base)break;
            }
            volatile u32 *node=base+((r[0]&4095)>>2);
            r[3]=node[1];reads++;used+=5;
            if((int32_t)r[3]<=(int32_t)r[1]){here+=20;break;}
            r[4]=r[0];r[0]=node[0];reads++;
        }while(limit-used>=5);
        if(used){
            p=arithmetic_flags(p,r[3],~r[1],r[3]-r[1],r[3]>=r[1]);
            active->ramreads+=reads;active->logical+=reads;
            *flags=p;*pc=here;return used;
        }
    }
    return 0;
}

// Four repeats of ADD, LDRB, SUBS, MOVMI, STRB followed by CMP and BLT.
// Guard the exact sequence on one physical page. Writes via any alias retire it.
static __attribute__((noinline)) bool sample_decode(Bus *b,volatile u32 *v,unsigned off){
    if((off&4095)>4096-88 || v[20]!=0xe15c000a || v[21]!=0xbaffffe9)return false;
    for(unsigned i=0;i<20;i+=5){
        if(v[i]!=0xe0844002 || v[i+1]!=0xe7d50424 || v[i+2]!=0xe0500081 ||
           v[i+3]!=0x43a00000 || v[i+4]!=0xe6cc000b)return false;
    }
    b->code_pages[off>>12]|=2;
    b->sample_end=off+88;
    return true;
}
static __attribute__((noinline)) unsigned sample_run(Arm*c,u32 *psr,u32 *pc,unsigned slots,volatile u32*v){
    Bus*b=active;
    unsigned off=(unsigned)(v-b->ram)*4;
    // Only the four ADDs in the verified range can enter this handler.
    if(b->sample_end-1-off>=88 && !sample_decode(b,v,off))return 0;
    u32 *r=c->r, p=*psr;
    u32 pos=r[4],inc=r[2],base=r[5],delta=r[1]<<1,to=r[12],stride=r[11];
    unsigned a=base+((pos+inc)>>8),sh=b->shift;
    if(a>=0x02000000 || to>=0x02000000 || b->learning)return 0;
    int src=b->map[a>>sh],dst=b->map[to>>sh];
    if(src<0 || dst<0)return 0;
    if(!(p&3) && ((b->perms[src]>=2 && !(b->control&4096)) ||
        b->perms[dst]>=2 || (b->perms[dst] && !(b->control&4096))))return 0;
    unsigned mask=(1u<<sh)-1;
    unsigned from=(((unsigned)src<<sh)|(a&mask))&(RAM_SIZE-4096);
    unsigned page=(((unsigned)dst<<sh)|(to&mask))&(RAM_SIZE-4096);
    if(b->code_pages[page>>12] || page+4095-b->reg[0]<81920+4095 ||
       page+4095-b->reg[3]<256+4095)return 0;
    volatile uint8_t *input=(volatile uint8_t*)b->ram+from;
    volatile uint8_t *output=(volatile uint8_t*)b->ram+page;
    unsigned until=(b->sample_end-off)/4, end=*pc+until*4;
    unsigned first=a,dest=to, count=0, left=slots;
    u32 value=0;
    // Use ordered byte accesses even when input and output alias. Stop
    // before a page change, and never cross an event service boundary.
    do {
        pos+=inc;
        value=input[a&4095];
        u32 result=value-delta;
        output[to&4095]=(result&NBIT)?0:result;
        to+=stride;
        count++;left-=5;until-=5;
        if(until==2 && left>=2){
            left-=2;
            if((int32_t)to>=(int32_t)r[10]){until=0;break;}
            until=22;
        }
        a=base+((pos+inc)>>8);
    }while(left>=5 && ((a^first)|(to^dest))<4096);
    r[0]=((value-delta)&NBIT)?0:value-delta;
    r[4]=pos;r[12]=to;
    *psr=(!until || until==22)?sub_psr(p,to,r[10]):sub_psr(p,value,delta);
    *pc=end-until*4;
    b->poll_phase=0;b->ramreads+=count;b->ramwrites+=count;b->logical+=count*2;
    return slots-left;
}

#if defined(__GNUC__) && !defined(__clang__)
// Keep the common dispatch paths together in the M33 interpreter.
// Avoid GCC tail merging here to reduce branches between opcode handlers.
__attribute__((optimize("no-reorder-blocks","ira-region=one","no-gcse","no-tree-tail-merge")))
#endif
__attribute__((noinline))
void execute(Arm *c,unsigned slots){
    Bus *const bus=active;
    u32 *r=c->r,p=c->psr,pc=r[15],region=~0u;
    Decoded *block=cache[0].ops,*q=block;
    volatile u32 *source=0;
    if(!bus)stats=(Stats){0};
    if(!slots)return;
    // Interrupt inputs can only be changed by the caller between slices.
    if(!bus&&c->pending){stats.slow=slots;execute_v3(c,slots);return;}
    if(!bus){reset_tags();memset(watched,0,sizeof watched);}
    if(bus && pc>=HIGH)bus->loop=0;
    // Charge decoded fetches to RAM by default. Count consecutive ROM
    // fetches by the difference in remaining slots at entry and exit.
    // execute_v3 charges its own fetch, so exclude it from the total.
    u32 cycles=slots,fetches=slots,rom_start=0,rom_reads=0;
    goto lookup;
enter:
    pc=region+((unsigned)(q-block)<<2);
lookup:
    if(!slots)goto done;
    if(bus && (pc<HIGH || (c->pending&~p&(IRQMASK|FIQMASK)))){
        if(__builtin_expect(rom_start!=0,0)){
            rom_reads+=rom_start-slots;rom_start=0;
        }
        // Include the desktop loader and IRQ routines in the RAM decoder.
        // Recheck mapping and privilege on entry. Physical writes invalidate
        // decoded words via code_write, including writes to RAM aliases.
        if(pc>=0x8000 && pc<0x02000000 && bus->live &&
            !bus->overlay && !c->prefetched_pc && !c->pending){
            unsigned off;
            volatile u32 *base=bus->direct_page[pc>>15];
            if(base){
                off=(unsigned)(base-bus->ram)*4+(pc&32767);
            }else{
                unsigned sh=bus->shift;
                int pp=bus->map[pc>>sh];
                if(pp<0 || (!(p&3) && bus->perms[pp]>=2 && !(bus->control&4096)))goto fetch_slow;
                off=(((unsigned)pp<<sh)|(pc&((1u<<sh)-1)))&(RAM_SIZE-1);
                if(sh==15 && !bus->perms[pp])bus->direct_page[pc>>15]=bus->ram+((pp&63)<<13);
            }
            {
                u32 tag=pc&~127u;
                if(off<bus->code_end && off>=bus->code_first && !(p&3)){
                    unsigned used=dispatch_index(c,&pc,&p,slots,off);
                    if(used){
                        if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
                        slots-=used;goto lookup;
                    }
                }
                if(off==bus->code_end && off){
                    unsigned used=texture_tail(c,&pc,&p,slots);
                    if(used){
                        if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
                        slots-=used;goto lookup;
                    }
                }
                if(off<bus->column_end && bus->column_end-off<=COLUMN_BYTES && !(p&1)){
                    unsigned phase=COLUMN_OPS-(bus->column_end-off)/4;
                    unsigned used=column_run(c,&p,&pc,phase,slots);
                    if(used){
                        bus->column_steps+=used;
                        if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
                        slots-=used;goto lookup;
                    }
                }
                if(region!=tag){
                    region=tag;block=acquire(c,tag)->ops;
                }
                source=bus->ram+((off&~127u)>>2);
                if(__builtin_expect(block[WORDS].source!=source,0))
                    bind_ram((Region*)block,source,off>>7);
                q=block+((pc&127)>>2);goto dispatch;
            }
        }
fetch_slow:
        fetches--;r[15]=pc;c->psr=p;execute_v3(c,1);stats.slow++;
        pc=r[15];p=c->psr;slots--;if(pc>=HIGH)bus->loop=0;goto lookup;
    }
    if(!rom_start)rom_start=slots;
    if(bus&&!bus->high){bus->high=pc;bus->overlay=0;}
    // ROM wait for a byte updated by an interrupt. The two TEQP
    // instructions toggle IRQ masking. Only fold with neither line pending,
    // in supervisor mode, and never cross a device service boundary.
    if(pc==0x038225e0 && slots>=5 && bus && bus->poll_ok && (p&3)==3 &&
       (r[14]&3)==3 && !c->pending && !bus->overlay && r[12]<0x01fffff6){
        Bus*b=bus;u32 a=r[12]+10,shift=b->shift;
        int pp=b->map[a>>shift];
        if(pp>=0){
            u32 off=(((u32)pp<<shift)|(a&((1u<<shift)-1)))&(RAM_SIZE-1);
            u32 v=((volatile uint8_t*)b->ram)[off];
            unsigned used=v==r[0]?slots:5;
            unsigned tail=used%5,loads=used/5+(tail>=3);
            r[1]=v;p=r[14]&~PCMASK;
            if(!tail||tail==4)p=(p&~(NBIT|ZBIT))|nz(v^r[0]);
            if(tail==1)p^=IRQMASK;
            b->ramreads+=loads;b->logical+=loads;b->batched+=used-1;
            b->wait_steps+=used;
            slots-=used;pc+=v==r[0]?tail*4:20;
            if(!slots)goto done;
        }
    }
    // RISC OS 3.11 keyboard table walk. Run complete iterations only.
    // No device reads or guest stores. IRQ state and input change at slice boundaries.
    if((pc==0x03824ae8||pc==0x03824aec) && bus && bus->key_ok &&
       slots>=6 && (p&3)==3 && !bus->overlay && r[4]==0xff000000 &&
       r[1]<128 && r[11]<0x01ffff80){
        // The table walk only reads RAM and ROM. For live Elite, fold
        // complete iterations up to the next device event, just as for
        // polygon edges. The outer loop still services every sound tick.
        Bus *b=bus;
        unsigned room=slots;
        if(b->elite_media && b->live && !c->prefetched_pc)room+=geometry_window(c,b);
        unsigned before=room;
        if(room>=120 && !c->prefetched_pc)
            room-=quiet_scan(b,r,&p,&pc,room);
        while(room>=6 && r[1]<128){
            if(pc==0x03824ae8){
                u32 addr=r[0]-4*r[1];
                if(!scan_word(b,addr,&r[3]))break;
                pc+=4;room--;
            }
            if(r[3]==~0u){
                r[1]++;p=(p&0x0fffffffu)|CBIT|nz(r[1]^128);
                room-=5;
                if(r[1]==128){pc=0x03824b28;break;}
                pc=0x03824ae8;
            }else{
                if(room<12)break;
                unsigned k=r[3]&255;u32 x;
                if(!scan_word(b,r[11]+76+4*(k>>5),&x))break;
                r[2]=x<<(k&31);r[5]=r[2]>>31;
                p=(p&0x0fffffffu)|nz(r[5])|((r[2]>>1)&CBIT)|
                    (r[3]==0x7fffffff?VBIT:0);
                if(r[5]){pc=0x03824b2c;room-=10;break;}
                r[3]=r[4]|(r[3]>>8);room-=12;
            }
        }
        unsigned consumed=before-room;
        b->key_steps+=consumed;b->batched+=consumed;
        if(consumed>slots){
            unsigned extra=consumed-slots;
            b->ahead=extra;fetches+=extra;rom_start+=extra;
            goto done;
        }
        slots-=consumed;
        if(!slots)goto done;
    }
    if(pc==0x03871a64 && bus && bus->wimp){
        slots-=wimp_scan(bus,r,&p,&pc,slots);
        if(!slots)goto done;
    }
    if((pc&~127u)!=region){
        unsigned page=pc>>12;
        if(!bus && (page>=PAGES || !c->page[page])){
            r[15]=pc;c->psr=p;
            execute_v3(c,1);stats.slow++;
            pc=r[15];p=c->psr;slots--;
            goto lookup;
        }
        region=pc&~127u;
        Region *line=acquire(c,region);
        block=line->ops;
        source=line->ops[WORDS].source;
    }
    q=block+((pc&127)>>2);
dispatch:
#if defined(__ARM_ARCH_8M_MAIN__) && defined(__thumb__)
    // RP2350 executable SRAM and XIP addresses have bit 31 clear.
    // Conditional handlers set this bit at decode. Null still means
    // undecoded or invalidated, including the end-of-line sentinel.
    {
        uintptr_t h=(uintptr_t)q->handler;
have_handler:
        if((intptr_t)h<=0){
            if(!h){
                if(q==block+WORDS)goto enter;
                goto decode;
            }
            if(!((q->pass>>(p>>28))&1))goto next;
            h&=0x7fffffffu;
        }
        goto *(void*)h;
next:
        // Advance and fetch in one M33 instruction. The permanent
        // end-of-line entry makes the read safe on the final step.
        _Static_assert(sizeof(Decoded)==16,"M33 decoded stride");
        __asm__("ldr %0,[%1,#16]!" : "=&r"(h),"+r"(q) : : "memory");
        if(!--slots)goto enter;
        goto have_handler;
    }
#else
    if(__builtin_expect(!q->handler,0)){
        if(q==block+WORDS)goto enter;
        goto decode;
    }
    if(__builtin_expect(!((q->pass>>(p>>28))&1),0))goto next;
    goto *q->handler;
next:
    ++q;
    if(__builtin_expect(!--slots,0))goto enter;
    goto dispatch;
#endif
jump:
    --slots;
    goto lookup;
done:
    if(bus){
        // At slice end any open ROM run has consumed its whole budget.
        u32 ramsteps=fetches-rom_reads-rom_start;
        bus->slots+=fetches;bus->romreads+=fetches-ramsteps;
        bus->ramreads+=ramsteps;bus->logical+=ramsteps;
        bus->ram_steps+=ramsteps;
    }
    // The live M33 scheduler charges guest steps. Keep the optional
    // standalone cycle estimate in host and timing-instrumented builds.
#if defined(__ARM_ARCH_8M_MAIN__) && !defined(ARM2_REPORT_CYCLES)
    stats.cycles=0;
#else
    stats.cycles=stats.slow?0:cycles;
#endif
    r[15]=pc;c->psr=p;return;
#ifdef DISKS
media:{
    c->psr=p;r[15]=region+4*(q-block);
    extern int drive_call(Arm*);
    bus->learning=0;
    if(drive_call(c)){pc=r[15];p=c->psr;goto jump;}
}
#endif
slow:
    c->psr=p;r[15]=region+((unsigned)(q-block)<<2);
    // Generic stores may cross pages or write individual bytes. Flush
    // conservatively even on a partial abort. Other slow ops do not write.
    if(bus){
        cached_step(c,q->arg);stats.slow++;
        pc=r[15];p=c->psr;goto jump;
    }
    u32 raw=source[q-block];
    execute_v3(c,1);stats.slow++;
    if(!bus && !(raw&(1u<<20)) && (((raw>>26)&3)==1 || ((raw>>25)&7)==4)){
        for(unsigned j=0;j<LINES;j++){
            if(cache[j].ops[WORDS].tag!=~0u){
                for(unsigned i=0;i<WORDS;i++)stats.invalidated+=!!cache[j].ops[i].handler;
                cache[j].ops[WORDS].tag=~0u;
            }
        }
        region=~0u;
    }
    pc=r[15];p=c->psr;goto jump;

#define A r[q->n]
#define B r[q->m]
#define D r[q->d]
#define I q->arg
// Fast paths may consume only this slice. The IOC advances at its usual boundary.
get_entry:{
    // The verified veneer starts and ends with ordinary stack
    // transfers. On a non-BGet SWI retain their decoded operands.
    if(slots<14 || p!=0x68000003 || !enter_get(c,source+(q-block))){
        if(slots<8 || (p&3)!=3 || !desktop_swi(bus,r,source+(q-block)))goto logical_block;
        p=(p&(VBIT|0x0fffffffu))|nz(r[11]);
        bus->batched+=7;slots-=7;q+=7;goto next;
    }
    slots-=14;p=0x80000003;pc=0x03803290;goto lookup;
}
swi_dispatch:{
    // TEQP, two compares, conditional BIC, range check and vector load.
    // The veneer and its table are writable. Recheck the sequence and
    // fetch the current target, without caching the selected service.
    if(slots<6 || (p&3)!=3 || (r[10]&3)!=3 || c->pending || r[11]>=256 ||
       bus->overlay || (bus->vid[56]!=0xe000007a &&
       !(bus->vid[56]==0xe000007c && bus->elite_media && bus->live)))goto teqp_i;
    volatile u32 *v=source+(q-block);
    if(v[1]!=0xe35b0017 || v[2]!=0x135b0034 || v[3]!=0x13cee201 ||
       v[4]!=0xe35b0c01 || v[5]!=0x379ff10b)goto teqp_i;
    volatile u32 *entry=supervisor_span(bus,0x01f033fc+4*r[11],4);
    if(!entry)goto teqp_i;
    if(r[11]!=23 && r[11]!=52)r[14]&=~VBIT;
    p=sub_psr(r[10]&~PCMASK,r[11],256);
    pc=*entry&PCMASK;bus->logical++;bus->ramreads++;
    bus->batched+=5;slots-=6;goto lookup;
}
get_exit:{
    if(slots<8 || (p&3)!=3 || !leave_get(c,source+(q-block)))goto logical_block;
    slots-=8;p=r[14]&~PCMASK;pc=r[14]&PCMASK;goto lookup;
}
bget:{
    if(slots<25 || p!=0x80000003 || c->pending || bus->overlay ||
       !buffered_get(c))goto slow;
    slots-=25;pc=0x01f0338c;goto lookup;
}
unpack:{
    unsigned distance;
    unsigned used=slots>=8?unpack_bits(r,&p,source+(q-block),slots,&distance):0;
    if(!used){r[12]=1;goto next;}
    bus->unpack_steps+=used;
    slots-=used;pc=region+4*(q-block)+distance;goto lookup;
}
countdown:{
    u32 a=A,n=slots/2;
    if(a && n>a)n=a;
    if(!n){D=a-1;p=sub_psr(p,a,1u);goto next;}
    u32 last=a-n;
    D=last;p=arithmetic_flags(p,last+1,~1u,last,last!=~0u);
    u32 extra=n*2-1;
    bus->batched+=extra;
    slots-=extra;pc=region+4*(q-block)+(last?0:8);goto jump;
}
ioc_byte:{
    // Use the real IOC bus handlers. The base can change after decode.
    if(A!=0x03200000 || !(p&3))goto slow;
    c->psr=p;
    u32 addr=A+(I&4095);
    if(I&(1u<<20))D=*bus_ptr(c,addr,false)&255;
    else bus_put(c,addr,D,bus_ptr(c,addr,true),true);
    // A write can expose an interrupt before the following instruction.
    if(c->pending){pc=region+4*(q-block+1);goto jump;}
    goto next;
}
timer_poll:{
    Bus*b=bus;
    if(r[2]!=0x03200000||!(p&3)||b->touches<12)goto slow;
    // Short final slice of STRB / LDRB / TEQ. The latch is independent
    // of the stored byte. Retain the precise next PC even on a mismatch.
    if(slots<4 && q->amount==4 && !c->pending){
        // Keep bus side effects and IOC interrupt recomputation intact.
        c->psr=p;
        volatile u32 *port=bus_ptr(c,0x0320004c,true);
        bus_put(c,0x0320004c,r[0],port,true);
        if(c->pending){pc=region+4*(q-block+1);goto jump;}
        if(slots>=2)r[14]=*bus_ptr(c,0x03200040,false)&255;
        if(slots==3)p=(p&0x3fffffff)|nz(r[14]^r[1]);
        pc=region+4*(q-block+slots);b->batched+=slots-1;slots=0;goto done;
    }
    if(slots<q->amount)goto slow;
    // The latched timer is constant until the next IOC tick. Collapse
    // complete 4- or 5-instruction repeats and preserve the final flags and I/O.
    u32 timer=b->timer[0],v=timer&255,used=0,iters=0;
    if(slots<7 && r[1]!=v)goto slow;
    b->ioc[64]=v;b->ioc[68]=timer>>8;
    if(r[1]!=v){
        r[1]=v;u32 a=r[0];r[0]=a-1;
        p=sub_psr(p,a,1u);
        used=7;iters=1;
    }
    if(!used||r[0]){
        unsigned more=(slots-used)/q->amount;
        if(more){p=(p&0x3fffffff)|ZBIT;used+=q->amount*more;iters+=more;}
    }
    r[14]=v;b->io=v*0x01010101u;b->touches+=iters;b->ioread+=iters;b->iowrite+=iters;
    b->lastaddr=0x0320004c;b->lastval=((used==7&&iters==1?r[0]+1:r[0])&255)*0x01010101u;
    unsigned extra=used-1;b->batched+=extra;slots-=extra;
    pc=region+4*(q-block)+((used==7&&!r[0])?28:0);goto jump;
}
teq_lsr:{
    unsigned n=q->amount;
    p=(p&(VBIT|0x0fffffffu))|nz(A^(B>>n))|(((B>>(n-1))&1)*CBIT);
    goto next;
}
eors_const:
    D=A^I;p=(p&0x3fffffff)|nz(D);
    if(q->amount)p=(p&~CBIT)|((I>>2)&CBIT);
    goto next;
teqi:{
    p=(p&0x3fffffff)|nz(A^I);
    if(q->amount)p=(p&~CBIT)|((I>>2)&CBIT);
    goto next;
}
teq_lsl:{
    unsigned n=q->amount;
    p=(p&(VBIT|0x0fffffffu))|nz(A^(B<<n))|(((B>>(32-n))&1)*CBIT);
    goto next;
}
teqr:p=(p&0x3fffffff)|nz(A^B);goto next;
cmni:{u32 a=A;p=add_psr(p,a,I);goto next;}
bic:D=A&~B;goto next;
bici:D=A&~I;goto next;
bicsi:D=A&~I;p=(p&0x3fffffff)|nz(D);if(q->amount)p=(p&~CBIT)|((I>>2)&CBIT);goto next;
and_lsl_reg:{
    unsigned n=r[q->s]&255;
    D=A&(n<32?B<<n:0);goto next;
}
mvni:D=~I;goto next;
tst_rotated:{
    unsigned rot=(I>>7)&30;u32 imm=ror(I&255,rot);
    p=(p&0x3fffffff)|nz(A&imm);
    if(rot)p=(p&~CBIT)|((imm>>2)&CBIT);
    goto next;
}
sub_flags:{u32 a=A;D=a-I;p=sub_psr(p,a,I);goto next;}
masked_words:{
    // LDMIA of source and mask, then a masked read-modify-write.
    // Verify each group before dispatch. Only aligned logical spans with
    // normal permissions qualify. Every store still goes through bus_put.
    volatile u32 *ins=source+(q-block);
    unsigned here=region+4*(q-block),used=0;
    while(slots-used>=6 && ((here+4*used)&4095)<=4096-24 && !(p&3)){
        if(ins[0]!=0xe8ba4080 || (ins[1]&~4095u)!=0xe5948000 ||
           ins[2]!=0xe008800e || ins[3]!=0xe0077006 || ins[4]!=0xe1877008)break;
        unsigned delta=ins[1]&4095;
        if(ins[5]!=(0xe5847000u|delta))break;
        u32 from=r[10],to=r[4]+delta;
        if(((from|to)&3) || (from&4095)>4088 || to>=0x02000000 ||
           (to&~3u)==here+4*(used+6))break;
        volatile u32 *data=indexed_read(bus,from);
        if(!data)break;
        int pp=bus->map[to>>bus->shift];
        if(pp<0 || (bus->perms[pp] && (bus->perms[pp]>=2 || !(bus->control&4096))))break;
        volatile u32 *dst=indexed_read(bus,to);
        if(!dst)break;
        r[7]=data[0];r[14]=data[1];r[10]=from+8;
        r[8]=*dst&r[14];r[7]=(r[7]&r[6])|r[8];
        bus_put(c,to,r[7],dst,false);
        bus->logical+=4;bus->ramreads+=3;bus->ramwrites++;
        used+=6;ins+=6;
        if(!((here+4*used)&4095))break;
    }
    if(used){
        slots-=used;pc=here+4*used;goto lookup;
    }
    goto logical_block;
}
// Broadcast one fill word to the seven other STM registers. Check
// every source instruction, including any changed through a RAM alias.
broadcast:{
    u32 here=region+4*(q-block);
    if(slots>=7 && (here&4095)<=4096-28){
        volatile u32 *src=source+(q-block);
        for(unsigned i=1;i<7;i++)if(src[i]!=0xe1a06005u+(i<<12))goto mov;
        for(unsigned i=6;i<=12;i++)r[i]=r[5];
        pc=here+28;slots-=7;
        if(slots>=2 && !(p&3) && (here&4095)<=4096-36 && src[7]==0xe8231fe0){
            unsigned n=fill_run(bus,r,src+7,slots);
            bus->fill_steps+=n;
            pc+=4*n;slots-=n;
        }
        goto lookup;
    }
    goto mov;
}
fill_blocks:{
    if(!(p&3) && slots>=2){
        unsigned count=fill_run(bus,r,source+(q-block),slots);
        if(count){
            bus->fill_steps+=count;
            slots-=count;pc=region+4*(q-block+count);goto lookup;
        }
    }
    goto logical_block;
}
raster:{
    pc=region+4*(q-block);
    unsigned n=raster_run(c,source+(q-block),&p,&pc,slots);
    if(!n)goto add_asr;
    slots-=n-1;goto fast_jump;
}
elite_runs:{
    pc=region+4*(q-block);
    unsigned n=elite_rle(c,source+(q-block),&p,&pc,slots,RASTER_CYCLES);
    if(!n)goto load_mapped_imm;
    bus->batched+=n-1;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
strip_clear:{
    pc=region+4*(q-block);
    unsigned n=clear_strips(c,source+(q-block),&pc,&p,slots,RASTER_CYCLES);
    if(!n)goto logical_block;
    bus->batched+=n-1;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
span_start:{
    pc=region+4*(q-block);
    unsigned n=span_head(c,source+(q-block),&pc,&p,slots,RASTER_CYCLES);
    if(!n)goto logical_block;
    bus->batched+=n-1;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n;goto lookup;
}
span_row:{
    pc=region+4*(q-block);
    unsigned n=span_rows(c,r,source+(q-block),&p,&pc,slots);
    if(!n)goto logical_block;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
graphics_block:{
    pc=region+4*(q-block);
    unsigned n=graphics_run(c,source+(q-block),&p,&pc,slots);
    if(!n)goto logical_block;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
vertex:{
    pc=region+4*(q-block);
    unsigned n=trace_run(c,source+(q-block),&p,&pc,slots);
    if(!n)goto logical_block;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
edge:{
    pc=region+4*(q-block);
    unsigned n=edge_run(c,source+(q-block),&p,&pc,slots);
    if(!n)goto subs;
    slots-=n-1;goto fast_jump;
}
bounds_pair:{
    // LDM, four signed comparisons and conditional moves, STM.
    // Recheck the whole sequence in one page before touching any registers.
    unsigned here=region+4*(q-block);
    volatile u32 *v=source+(q-block);
    if(slots<10 || (p&3) || (here&4095)>4096-40 ||
       v[1]!=0xe1510004 || v[2]!=0xb1a04001 || v[3]!=0xe1530004 ||
       v[4]!=0xb1a04003 || v[5]!=0xe1510006 || v[6]!=0xc1a06001 ||
       v[7]!=0xe1530006 || v[8]!=0xc1a06003 || v[9]!=0xe8890050)goto logical_block;
    u32 addr=r[9];
    volatile u32 *dst=write_span(bus,addr,8);
    if(!dst)goto logical_block;
    int32_t lo=dst[0],hi=dst[1],a=r[1],b=r[3];
    if(a<lo)lo=a;
    if(b<lo)lo=b;
    if(a>hi)hi=a;
    p=sub_psr(p,(u32)b,(u32)hi);
    r[4]=lo;r[6]=b>hi?b:hi;
    bus_put(c,addr,r[4],dst,false);
    bus_put(c,addr+4,r[6],dst+1,false);
    bus->logical+=4;bus->ramreads+=2;bus->ramwrites+=2;
    slots-=10;pc=here+40;goto lookup;
}
pop_pc:{
    // LDMIA sp!,{pc} keeps the current PSR. Use the standard block
    // path on overlays, faults or addresses outside logical memory.
    u32 addr=r[13];
    if(addr>=0x02000000 || bus->overlay)goto slow;
    volatile u32 *v=mapped_word(c,addr,false);
    if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
    pc=*v&PCMASK;r[13]=addr+4;
    goto fast_jump;
}
// A timer may split the line loop before a mask load or a shift.
// Resume these single instructions without re-running earlier stores.
dotted_masks:{
    u32 a=r[10];
    if(a-HIGH>ROM_SIZE-8 || (a&3) || a==0x038e663c || a==0x038e6640)goto slow;
    volatile u32 *mask=bus->rom+((a-HIGH)>>2);
    r[10]=mask[0];r[11]=mask[1];bus->romreads+=2;
    goto next;
}
dotted_shift:r[14]|=r[11]>>31;goto next;
dotted_test:
    if(slots>=7){
        pc=0x03819c10;
        unsigned used=desktop_line(c,bus,r,&p,&pc,slots);
        if(used){bus->batched+=used-1;slots-=used;goto lookup;}
    }
    p=(p&0x3fffffff)|nz(r[8]&r[5]);goto next;
dotted_rotate:{
    unsigned n=r[5]&255;
    r[8]=ror(r[8],n);
    p=(p&(0x0fffffff|VBIT))|nz(r[8])|(n?(r[8]>>31)*CBIT:p&CBIT);
    goto next;
}
search_loop:{
    pc=region+4*(q-block);
    unsigned used=desktop_search(bus,r,&p,&pc,slots);
    if(!used){
        if(pc==0x03834018 || pc==0x03867e60)goto direct;
        if(pc==0x03830be8)goto logical_block;
        if(pc==0x03871b10)goto teqr;
        if(pc==0x0380e5a4)goto load_mapped_imm;
        if(pc==0x038c2620)goto sub_flags;
        if(pc==0x03829aac)goto load_mapped_imm;
        if(pc==0x03808018 || pc==0x0380b1b4)goto cmp;
        if(pc==0x03807c78)goto load_imm;
        if(pc==0x03807fd4 || pc==0x03829ae0)goto direct;
        goto slow;
    }
    bus->batched+=used-1;slots-=used;goto lookup;
}
dotted_line:{
    pc=region+4*(q-block);
    unsigned used=desktop_line(c,bus,r,&p,&pc,slots);
    if(!used){
        if(pc==0x03819b94)goto logical_block;
        if(pc==0x03819bc0)goto load_imm;
        if(pc==0x03819be4)goto sub_flags;
        goto cmpi;
    }
    bus->batched+=used-1;slots-=used;goto lookup;
}
stack_word:{
    // Single-register ROM pushes and pops. On a mapped stack the
    // effective address is word aligned even when the saved SP is not.
    Bus *b=bus;
    u32 sp=r[13],addr=sp+(int8_t)q->s;
    if(addr>=0x02000000 || b->overlay)goto logical_block;
    volatile u32 *page=b->direct_page[addr>>15];
    if(!page)goto logical_block;
    volatile u32 *v=page+((addr&32767)>>2);
    if(I&(1u<<20)){
        b->logical++;b->ramreads++;r[13]=sp+4;
        if(I&32768){pc=*v&PCMASK;goto jump;}
        r[14]=*v;goto next;
    }
    unsigned off=(unsigned)(v-b->ram)*4;
    if(b->learning || b->code_pages[off>>12] || off-b->reg[0]<81920 ||
       off-b->reg[3]<256)goto logical_block;
    b->logical++;b->ramwrites++;r[13]=sp-4;*v=r[14];goto next;
}
desktop_relocate:{
    pc=region+4*(q-block);
    unsigned used=desktop_move(bus,r,&p,&pc,slots);
    if(!used)goto logical_block;
    cycles+=used/2-(pc!=region+4*(q-block)?2:0);
    bus->batched+=used-1;slots-=used;goto lookup;
}
logical_block:{
    // Translate one aligned logical span once. Keep unusual register
    // banking, partial aborts, overlays and page crossings in the interpreter.
    Bus *b=bus;
    u32 base=A,size=q->amount,addr=base+(int8_t)q->s;
    // Match multiple(): LDM/STM use aligned words even for a byte-end
    // pointer. Only the memory address is rounded, never the writeback.
    addr&=~3u;
    if((addr&4095)+size>4096 || b->overlay)goto slow;
    bool load=I&(1u<<20);
    volatile u32 *v;
    unsigned list=I&65535;
    if(addr>=0x02000000){
        // Immutable ROM vectors. Keep aliases and the floppy flag on the bus.
        if(!load || b->size!=ROM_SIZE || addr-HIGH>ROM_SIZE-size ||
           0x038e6640u-addr<size)goto slow;
        v=b->rom+((addr-HIGH)>>2);
        b->romreads+=size>>2;
        A=base+(int8_t)q->writeback;
        goto load_list;
    }
    // Account for all words together on a direct RAM hit. bus_ptr
    // accounts for the first word itself on the permission-checked path.
    volatile u32 *page=b->direct_page[addr>>15];
    unsigned extra=size>>2;
    if(page || (page=refill_direct(b,addr)))v=page+((addr&32767)>>2);
    else{
        v=bus_ptr(c,addr,!load);
        if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
        extra--;
    }
    b->logical+=extra;
    A=base+(int8_t)q->writeback;
    if(load){
        b->ramreads+=extra;
load_list:
        for(unsigned mask=list&32767;mask;mask&=mask-1)r[__builtin_ctz(mask)]=*v++;
        if(list&32768){
            u32 val=*v;pc=val&PCMASK;
            if(I&(1u<<22)){c->psr=p;restore(c,val);p=c->psr;}
            goto jump;
        }
    }else{
        b->ramwrites+=extra;
        unsigned off=(unsigned)(v-b->ram)*4;
        if(b->learning && (off-b->reg[0]<81920 || off+size-4-b->reg[0]<81920 ||
           off-b->reg[3]<256 || off+size-4-b->reg[3]<256))b->learning=0;
        if(b->learning){
            unsigned j=0;
            for(unsigned l=list;l;l&=l-1)
                if(v[j++]!=r[__builtin_ctz(l)])b->learning=0;
        }
        // Aligned mapped spans never cross a physical 4 KiB page here.
        if(__builtin_expect(b->code_pages[off>>12],0))invalidate_code(b,off,size);
        if(b->live){
            // Test the last word against a range extended by the span.
            unsigned end=off+size-4,last=end-b->reg[0];
            if(last<81920+size-4){
                unsigned first=off-b->reg[0];
                unsigned y=(first<81920?first:0)/320,z=(last<81920?last:81919)/320;
                b->dirty[y>>5]|=1u<<(y&31);b->dirty[z>>5]|=1u<<(z&31);
            }
            if(end-b->reg[3]<256+size-4)b->cursor_dirty=1;
        }
        if(list==0x1fe0){
            // Common eight-register screen fill. Values need not be equal.
            for(unsigned i=5;i<=12;i++)v[i-5]=r[i];
        }else if(list==0x1ffe){
            for(unsigned i=1;i<=12;i++)v[i-1]=r[i];
        }else for(;list;list&=list-1)*v++=r[__builtin_ctz(list)];
    }
    goto next;
}
memory_run_entry:{
    pc=region+4*(q-block);
    unsigned used=memory_run(c,source+(q-block),&p,&pc,slots);
    if(!used)goto direct;
    if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
    slots-=used;goto lookup;
}
store_local:{
    u32 here=region+4*(q-block),addr=here+8-(I&4095);
    if(addr>=0x02000000 || (addr&~3u)==here+4)goto slow;
    volatile u32 *ptr=mapped_word(c,addr,true);
    if(!ptr){c->psr=p;trap(c,16,here+8);pc=r[15];p=c->psr;goto jump;}
    bus_put(c,addr,D,ptr,false);goto next;
}
store_countdown:{
    // Aligned STR Rd,[pc,#imm] / SUBS Rd,Rd,#1 / BPL. Only the
    // final stored value is observable between device service boundaries.
    unsigned here=region+4*(q-block),offset=8+(I&4095);
    volatile u32 *ins=source+(q-block);
    if(!(p&3) && !(D&NBIT) && offset>8 && !(offset&3) &&
       (here&4095)+offset<4096 && ins[1]==(0xe2500001u|(q->d<<16)|(q->d<<12)) &&
       ins[2]==0x5afffffcu){
        // Consume a partial final iteration as well. The store precedes
        // the subtract, so the last write and final flags can differ.
        unsigned addr=here+offset,groups=slots/3;
        unsigned used=groups>D?3*(D+1):slots;
        unsigned stores=(used+2)/3,subs=(used+1)/3;
        volatile u32 *ptr=mapped_word(c,addr,true);
        if(!ptr){c->psr=p;trap(c,16,here+8);pc=r[15];p=c->psr;goto jump;}
        bus_put(c,addr,D-(stores-1),ptr,false);
        D-=subs;
        if(subs)p=arithmetic_flags(p,D+1,~1u,D,D!=~0u);
        bus->ramwrites+=stores-1;bus->logical+=stores-1;
        slots-=used;
        pc=here+(groups>=stores && (D&NBIT)?12:4*(used%3));goto lookup;
    }
    goto slow;
}
poll_word:{
    // LDR Rd,[Rn] / CMP Rd,#0 / BNE back. Only fold a stable logical
    // RAM read. Recheck both subsequent instructions even on a cache hit.
    volatile u32 *ins=source+(q-block);
    if(slots>=3 && !(p&3) && !(A&3) &&
       ins[1]==(0xe3500000u|((unsigned)q->d<<16)) && ins[2]==0x1afffffcu){
        volatile u32 *v=indexed_read(bus,A);
        if(v){
            D=*v;
            unsigned used=D?slots:3,loads=(used+2)/3;
            p=(p&0x0fffffffu)|CBIT|nz(D);
            bus->ramreads+=loads;bus->logical+=loads;
            slots-=used;
            pc=region+4*((unsigned)(q-block)+(D?used%3:3));
            goto lookup;
        }
    }
    goto direct;
}
scan_bytes:{
    // Scan backwards across a 128-byte row, wrapping the column on MI.
    volatile u32 *v=source+(q-block);
    unsigned here=region+4*(q-block);
    if(!(p&3) && (here&4095)<=4096-32 && v[1]==0xe7d29385 &&
       v[2]==0xe3590000 && v[3]==0x1a00000b && v[4]==0xe2544001 &&
       v[5]==0x42844080 && v[6]==0xe2500001 && v[7]==0x5afffff7){
        // Empty cells and rejected map objects both reach the column
        // decrement. Never speculate through a visible object's handler.
        unsigned limit=slots+geometry_window(c,bus);
        if(limit<8){D=A+B;goto next;}
        unsigned used=0,reads=0;
        bool filter=(here&4095)<=4096-96 && v[16]==0xe35900f8 &&
            v[17]==0xaafffff1 && v[18]==0xe35900c8 && v[19]==0xba000003 &&
            v[20]==0xe3140001 && v[21]==0x1affffed &&
            v[22]==0xe3150001 && v[23]==0x1affffeb;
        do{
            u32 base=r[11]+r[4],a=base+(r[5]<<7);
            volatile u32 *ptr=indexed_read(bus,a);
            if(!ptr)break;
            r[2]=base;r[9]=((volatile uint8_t*)ptr)[a&3];reads++;
            if(r[9]){
                unsigned extra=r[9]>=248?2:r[9]<200?0:(r[4]&1)?6:(r[5]&1)?8:0;
                if(!filter || !extra || limit-used<8+extra){
                    p=(p&0x0fffffffu)|CBIT;here+=64;used+=4;break;
                }
                used+=extra;
            }
            if(--r[4]&NBIT)r[4]+=128;
            u32 x=r[0]--;
            p=sub_psr(p,x,1u);
            used+=8;
            if(r[0]&NBIT){here+=32;break;}
        }while(limit-used>=8);
        if(used){
            bus->ramreads+=reads;bus->logical+=reads;
            pc=here;
            if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
            slots-=used;goto lookup;
        }
    }
    D=A+B;goto next;
}
sample_bytes:{
    if(slots>=5){
        pc=region+4*(q-block);
        unsigned used=sample_run(c,&p,&pc,slots,source+(q-block));
        if(used){slots-=used;goto lookup;}
    }
    D=A+B;goto next;
}
column:{
    volatile u32 *v=source+(q-block);
    unsigned off=(unsigned)(v-bus->ram)*4;
    // User and IRQ modes use the current bank. This block never changes
    // mode, and all helpers still require user-accessible logical spans.
    if(!(p&1) && slots>=3 && (off+COLUMN_BYTES==bus->column_end || column_decode(bus,v,off))){
        pc=region+4*(q-block);
        unsigned used=column_run(c,&p,&pc,0,slots);
        if(used){
            bus->column_steps+=used;
            if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
            slots-=used;goto lookup;
        }
    }
}
direct:{
    u32 base=A,off=(I&(1u<<25))?(B<<q->amount):I&4095,addr=I&(1<<24)?(I&(1<<23)?base+off:base-off):base;
    if(addr>=0x03000000){
        // Ordinary ROM byte/word reads need no I/O decode. Keep stores,
        // overlays, drive interception and invalid addresses on the bus.
        if(!(I&(1<<20)) || addr-HIGH>=ROM_SIZE || bus->overlay ||
           (addr&~3u)==0x038e6640 || bus->size!=ROM_SIZE)goto slow;
        volatile u32 *src=bus->rom+((addr-HIGH)>>2);
        u32 value=I&(1<<22)?((volatile uint8_t*)src)[addr&3]:ror(*src,8*(addr&3));
        bus->romreads++;
        if(!(I&(1<<24)) || (I&(1<<21)))A=(I&(1<<24))?addr:base+off;
        D=value;goto next;
    }
    if(region<HIGH && !(I&(1<<20)) && (addr&~3u)==region+4*(q-block)+4)goto slow;
    volatile u32 *v=mapped_word(c,addr,!(I&(1<<20)));
    if(!v){
        pc=region+4*(q-block);c->psr=p;
        if(elite_edge(c,pc,I,addr))goto next;
        trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;
    }
    bool byte=I&(1<<22);
    if(I&(1<<20)){
        u32 value=byte?((volatile uint8_t*)v)[addr&3]:ror(*v,(addr&3)*8);
        if(!(I&(1<<24)) || (I&(1<<21)))A=(I&(1<<24))?addr:base+off;
        D=value;
    }else {bus_put(c,addr,D,v,byte);if(!(I&(1<<24)))A=base+off;}
    goto next;
}
load_mapped_imm:{
    // Immediate LDR[B] post-index and positive LDRB without writeback.
    // Defer all exceptional cases before modifying either register.
    u32 addr=A;
    if(I&(1<<24))addr+=I&4095;
    Bus *b=bus;
    if(addr>=0x02000000 || b->overlay)goto direct;
    volatile u32 *page=b->direct_page[addr>>15];
    if(!page)goto direct;
    b->logical++;b->ramreads++;
    volatile u32 *ptr=page+((addr&32767)>>2);
    u32 value=(I&(1<<22))?((volatile uint8_t*)ptr)[addr&3]:ror(*ptr,(addr&3)*8);
    if(!(I&(1<<24)))A=addr+(I&4095);
    D=value;goto next;
}
// Pre-indexed positive immediate word loads and stores need no shift, writeback
// or byte lane selection. Keep the original opcode for the slow path.
load_imm:{
    u32 addr=A+(I&4095);
    if(addr>=0x03000000)goto direct;
    volatile u32 *v=mapped_word(c,addr,false);
    if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
    D=ror(*v,(addr&3)*8);goto next;
}
store_imm:{
    u32 addr=A+(I&4095);
    if(addr>=0x03000000 || (region<HIGH && (addr&~3u)==region+4*(q-block)+4))goto slow;
    volatile u32 *v=mapped_word(c,addr,true);
    if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
    bus_put(c,addr,D,v,false);goto next;
}
adds_lsl:{u32 a=A,b=B<<q->amount,x=a+b;D=x;p=add_psr(p,a,b);goto next;}
basis:{
    pc=region+4*(q-block);
    unsigned n=basis_setup(c,source+(q-block),p,pc,slots);
    if(!n)goto lsl;
    pc+=4*n;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
indexed:{
    if(slots>=INDEX_OPS && !(p&3)){
        volatile u32 *src=source+(q-block);
        unsigned off=(unsigned)(src-bus->ram)*4;
        if((off>=bus->code_first && off<bus->code_end) || indexed_decode(bus,src)){
            pc=region+4*(unsigned)(q-block);
            unsigned used=dispatch_index(c,&pc,&p,slots,off);
            if(used){
                if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
                slots-=used;
                goto lookup;
            }
        }
    }
    D=B>>q->amount;goto next;
}
// Two equally shifted coordinates followed by an ADD with a left shift.
// Validate both following instructions in writable memory on every visit.
// On a slice boundary or a changed word, execute only the first shift.
packed_index:{
    unsigned idx=q-block;
    u32 mask=(I&(1u<<24))?~0u:A;
    D=mask&(B>>q->amount);
    if(slots<3 || source[idx+1]!=I ||
       source[idx+2]!=(0xe0800000u|(q->d<<16)|(q->d<<12)|(q->pack_shift<<7)|q->s))goto next;
    r[q->s]=mask&(r[I&15]>>q->amount);
    D+=r[q->s]<<q->pack_shift;
    slots-=2;q+=2;goto next;
}
cmp_lsl:p=sub_psr(p,A,B<<q->amount);goto next;
rsb_reg:D=B-A;goto next;
cmp_lsr:p=sub_psr(p,A,B>>q->amount);goto next;
subs_lsr:{u32 a=A,b=B>>q->amount;D=a-b;p=sub_psr(p,a,b);goto next;}
adds_asr:{u32 a=A,b=(u32)((int32_t)B>>q->amount);D=a+b;p=add_psr(p,a,b);goto next;}
and_asr:D=A&((u32)((int32_t)B>>q->amount));goto next;
and_lsr:D=A&(B>>q->amount);goto next;
sub_asr:D=A-(u32)((int32_t)B>>q->amount);goto next;
add_lsr:D=A+(B>>q->amount);goto next;
subs_lsl:{u32 a=A,b=B<<q->amount,x=a-b;D=x;p=sub_psr(p,a,b);goto next;}
head_select:{
    pc=region+4*(q-block);
    unsigned n=choose_head(c,source+(q-block),&p,&pc,slots);
    if(n){slots-=n-1;goto fast_jump;}
    goto literal;
}
literal:{
    u32 addr=I;volatile u32 *v=mapped_word(c,addr,false);
    if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
    D=ror(*v,(addr&3)*8);goto next;
}
lsl:D=B<<q->amount;goto next;
rotate_right:D=ror(B,q->amount);goto next;
subs_asr:{
    u32 a=A,b=(u32)((int32_t)B>>q->amount),x=a-b;
    D=x;p=sub_psr(p,a,b);goto next;
}
lsr:D=B>>q->amount;goto next;
asr:D=(u32)((int32_t)B>>q->amount);goto next;
lsls:{unsigned n=q->amount;u32 x=B;D=x<<n;p=(p&0x1fffffff)|nz(D)|(((x>>(32-n))&1)<<29);goto next;}
add_asr:D=A+(u32)((int32_t)B>>q->amount);goto next;
load_word_asr:{
    u32 addr=A+(u32)((int32_t)B>>q->amount);
    if(addr>=0x02000000)goto slow;
    volatile u32 *v=mapped_word(c,addr,false);
    if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
    D=ror(*v,(addr&3)*8);goto next;
}
load_byte_lsr:{
    u32 addr=A+(B>>q->amount);
    if(addr>=0x03000000)goto slow;
    volatile u32 *v=mapped_word(c,addr,false);
    if(!v){pc=region+4*(q-block);c->psr=p;trap(c,16,pc+8);pc=r[15];p=c->psr;goto jump;}
    D=((volatile uint8_t*)v)[addr&3];goto next;
}
lsrs:{unsigned n=q->amount;u32 x=B;D=x>>n;p=(p&0x1fffffff)|nz(D)|(((x>>(n-1))&1)<<29);goto next;}
add_lsl:D=A+(B<<q->amount);goto next;
sub_lsl:D=A-(B<<q->amount);goto next;
adds:{u32 a=A,b=B,x=a+b;D=x;p=add_psr(p,a,b);goto next;}
subs:{u32 a=A,b=B,x=a-b;D=x;p=sub_psr(p,a,b);goto next;}
cmn:{u32 a=A,b=B;p=add_psr(p,a,b);goto next;}
adr:D=I;goto next;
add: D=A+B;goto next;
addsi:{u32 a=A,b=I;D=a+b;p=add_psr(p,a,b);goto next;}
addi: D=A+I;goto next;
sub: D=A-B;goto next;
subi: D=A-I;goto next;
rsbi: D=I-A;goto next;
asrs:{
    unsigned n=q->amount;u32 x=B;
    D=(u32)((int32_t)x>>n);
    p=(p&0x1fffffff)|nz(D)|(((x>>(n-1))&1)<<29);goto next;
}
signed_product:{
    // MOVS d,m / RSBMI d,d,#0 / MUL d,n,d / RSBMI d,d,#0.
    // Negations cancel modulo 2^32, including for INT_MIN. The first
    // instruction supplies N,Z and preserves C,V. Recheck live followers.
    volatile u32 *v=source+(q-block);
    if(slots<4 || v[1]!=I || v[2]!=(0xe0000090u|(q->d*0x10100u)|q->n) ||
       v[3]!=I)goto movs;
    u32 x=B;
    D=x*A;p=(p&0x3fffffffu)|nz(x);
    cycles+=mul_cycles(x&NBIT?0u-x:x);
    slots-=3;q+=3;goto next;
}
movs: D=B;p=(p&0x3fffffff)|nz(D);goto next;
andreg: D=A&B;goto next;
andi: D=A&I;goto next;
andsi: D=A&I;p=(p&0x3fffffff)|nz(D);if(q->amount)p=(p&~CBIT)|((I>>2)&CBIT);goto next;
eor: D=A^B;goto next;
eori: D=A^I;goto next;
orr: D=A|B;goto next;
orri: D=A|I;goto next;
mov: D=B;goto next;
movi: D=I;goto next;
tst_reg:p=(p&0x3fffffff)|nz(A&B);goto next;
rsbs_i:{u32 a=A;D=I-a;p=sub_psr(p,I,a);goto next;}
tsti:p=(p&0x3fffffff)|nz(A&I);goto next;
short_div:{
    pc=region+4*(q-block);
    volatile u32 *src=source+(q-block);
    unsigned n;
    if(*src==0xe1510000)n=quotient_ladder(c,src,r,&p,&pc,slots);
    else{
        n=short_divide(src,r,&p,pc,slots);
        if(n)pc+=44;
    }
    if(!n)goto cmp;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
slope:{
    pc=region+4*(q-block);
    volatile u32 *v=source+(q-block);
    unsigned used=divide_run(v,r,&p,&pc,slots,c);
    if(!used)used=slope_run(v,r,&p,&pc,slots);
    if(used){
        bus->slope_steps+=used;
        if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
        slots-=used;goto lookup;
    }
}
copy_bytes:{
    // CMP, MOVMI, LDRBPL, STRB, ADD, ADD, CMP, BNE. Preserve forward
    // overlapping copies and stop before any store into the loop itself.
    unsigned here=region+4*(q-block),used=0;
    volatile u32 *v=source+(q-block);
    if(slots>=8 && (here&4095)<=4096-32 &&
       v[1]==0x43a0e000 && v[2]==0x55dce000 && v[3]==0xe7cbe000 &&
       v[4]==0xe28cc001 && v[5]==0xe2800001 && v[6]==0xe1500009 && v[7]==0x1afffff7){
        Bus *b=bus;
        do{
            u32 a=r[12],dst=r[11]+r[0];
            volatile u32 *out=write_span(b,dst&~3u,4);
            if(!out || (out>=v && out<v+8))break;
            u32 byte=0;
            if(!((a-r[4])&NBIT)){
                volatile u32 *src=indexed_read(b,a);
                if(!src)break;
                byte=((volatile uint8_t*)src)[a&3];
                b->logical++;b->ramreads++;
            }
            r[14]=byte;
            bus_put(c,dst,byte,out,true);
            b->logical++;b->ramwrites++;
            r[12]++;r[0]++;used+=8;
        }while(r[0]!=r[9] && slots-used>=8);
        if(used){
            p=sub_psr(p,r[0],r[9]);
            slots-=used;pc=here+(r[0]==r[9]?32:0);goto lookup;
        }
    }
    goto cmp;
}
clip_entry:{
    unsigned used=clip_entry_run(bus,r,&p,&pc,slots);
    if(!used)goto logical_block;
    bus->batched+=used-1;slots-=used;goto lookup;
}
desktop_clip:{
    // Four signed clamps followed by CMP and CMPLT. Keep the flags of
    // the first comparison if the second is skipped. Never cross an IRQ slice.
    if(slots<10)goto cmp;
    p=clip_rect(r,p);
    bus->batched+=9;q+=9;slots-=9;goto next;
}
key_load:
    if((p&3)!=3 || bus->overlay || !scan_word(bus,r[0]-4*r[1],&r[3]))goto slow;
    pc=0x03824aec;
    goto jump;
gradient:{
    pc=region+4*(q-block);
    unsigned n=gradient_divide(c,source+(q-block),&p,slots,RASTER_CYCLES);
    if(!n)goto cmp;
    pc+=44;bus->batched+=n-1;
    if(n>slots){bus->ahead=n-slots;fetches+=n-slots;goto done;}
    slots-=n-1;goto fast_jump;
}
edge_walk:{
    pc=region+4*(q-block);
    unsigned used=polygon_run(c,source+(q-block),q->amount,&pc,&p,slots,RASTER_CYCLES);
    if(!used)goto cmp;
    bus->batched+=used-1;
    if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
    slots-=used-1;goto fast_jump;
}
span_width:{
    // CMP, three MOVGTs, SUB and CMP. This may straddle a decoded
    // line. Check the live suffix within one mapped page on every hit.
    unsigned i=q-block;
    u32 here=region+4*i;
    volatile u32 *v=source+i;
    if(slots<6 || (here&4095)>4096-24 ||
       v[1]!=0xc1a01007 || v[2]!=0xc1a07000 || v[3]!=0xc1a00001 ||
       v[4]!=0xe0478000 || v[5]!=0xe3580003)goto cmp;
    u32 a=r[0],b=r[7];
    if((int32_t)a>(int32_t)b){r[1]=b;r[7]=a;r[0]=b;}
    r[8]=r[7]-r[0];
    p=sub_psr(p,r[8],3);
    pc=here+24;slots-=5;goto fast_jump;
}
cmp:{u32 a=A,b=B;p=sub_psr(p,a,b);goto next;}
clip_pair:{
    // Two signed range tests, each followed by a conditional branch.
    // For in-range points all four branches fall through. Revalidate
    // writable code and preserve flags from the last comparison.
    unsigned idx=q-block;
    if(slots>=8 && region<HIGH && bus && ((region+4*idx)&4095)<=4096-32){
        volatile u32 *v=source+idx;
        u32 a=r[1],b=r[3];
        if(I==255 && (a|b)<256 &&
           v[1]>>24==0xca && v[2]==0xe3510000 && v[3]>>24==0xba &&
           v[4]==0xe35300ff && v[5]>>24==0xca && v[6]==0xe3530000 && v[7]>>24==0xba){
            p=sub_psr(p,b,0u);
        }else if(I==0 && r[0]<320 && r[2]<320 &&
           v[1]>>24==0xba && v[2]==0xe3520000 && v[3]>>24==0xba &&
           v[4]==0xe3500d05 && v[5]>>24==0xaa && v[6]==0xe3520d05 && v[7]>>24==0xaa){
            p=arithmetic_flags(p,r[2],~320u,r[2]-320,0);
        }else goto cmpi;
        slots-=8;pc=region+4*(idx+8);goto lookup;
    }
}
sprite_origin:{
    pc=region+4*(q-block);
    unsigned used=sprite_origin(c,source+(q-block),&p,&pc,slots);
    if(!used)goto cmpi;
    if(used>slots){bus->ahead=used-slots;fetches+=used-slots;goto done;}
    slots-=used;goto lookup;
}
cmpi:{u32 a=A,b=I;p=sub_psr(p,a,b);goto next;}
adds_rot:{
    u32 a=A,b=ror(B,q->amount),x=a+b;
    D=x;p=add_psr(p,a,b);goto next;
}
adc_lsl:D=A+(B<<q->amount)+((p>>29)&1);goto next;
mov_shift_reg:{
    unsigned count=r[q->s]&255;
    cycles++;
    if(I&64)D=(u32)((int32_t)B>>(count>31?31:count));
    else D=count<32?((I&32)?B>>count:B<<count):0;
    goto next;
}
link_pc:
    D=I|p;goto next;
swi_trap:
    c->psr=p;trap(c,8,I);pc=r[15];p=c->psr;goto jump;
teqp_i:{
    // Rn reads the address only for PC. A PSR change may expose a
    // pending interrupt or change register banks, so re-enter lookup.
    u32 value=(q->n==15?0:A)^I;
    pc=(region+4*(q-block)+4)&PCMASK;
    c->psr=p;restore(c,value);p=c->psr;goto jump;
}
flags_return:{
    u32 value=(q->s==0x39)?A|I:A&~I;
    pc=value&PCMASK;c->psr=p;restore(c,value);p=c->psr;goto jump;
}
cmp_pc:p=sub_psr(p,(region+4*(q-block)+8)&PCMASK,I);goto next;
orr_imm_shift:D=A|((I&32)?B>>q->amount:B<<q->amount);goto next;
bic_lsl:D=A&~(B<<q->amount);goto next;
cmp_asr:p=sub_psr(p,A,(u32)((int32_t)B>>q->amount));goto next;
orr_shift:{
    unsigned n=r[q->s]&255;
    D=A|((n>=32)?0:(I&32)?B>>n:B<<n);
    cycles++;goto next;
}
jump_table:{
    // Preindexed positive LDR pc, with either an immediate displacement
    // or a shifted register. Leave unaligned loads to the interpreter.
    u32 address=A+((I&(1u<<25))?(B<<q->amount):(I&4095));
    if((p&3) || (address&3))goto slow;
    volatile u32 *entry=indexed_read(bus,address);
    if(!entry)goto slow;
    pc=*entry&PCMASK;
    bus->logical++;bus->ramreads++;
    goto jump;
}
eor_lsr_reg:{
    cycles++;
    unsigned amount=r[q->s]&255;
    D=A^(amount<32?B>>amount:0);goto next;
}
mla:cycles+=mul_cycles(r[q->s]);A=B*r[q->s]+D;goto next;
mul:cycles+=mul_cycles(r[q->s]);A=B*r[q->s];goto next;
wimp_skip:{
    // Taken BNE over the task wakeup path, SUBS and conditional loop.
    // A short slice must still stop at the original branch target.
    if(slots<3 || c->pending)goto branch;
    p=sub_psr(p,r[6],1);r[6]--;
    cycles+=r[6]?4:2;bus->scansteps+=3;slots-=3;
    pc=r[6]?0x03871a64:0x03871aa0;goto lookup;
}
wimp_empty:{
    // RISC OS 3.11 has scanned all 128 task slots without selecting
    // a runnable task. Yield only on a second short, empty pass in
    // the same centisecond. Never infer idleness from a busy task.
    Bus *b=bus;
    if(b->desktop_idle && b->live && !b->reference && !b->overlay &&
       b->vid[56]==0xe000007a && (p&(IRQMASK|FIQMASK|3))==3 &&
       !r[6] && (p&ZBIT) && !c->pending && !c->prefetched_pc &&
       !b->learning && !b->ahead && !b->poll_phase){
        unsigned elapsed=b->ticks-b->idle_at;
        if(elapsed>=1800 && elapsed<=6800 && r[0]==b->idle_clock &&
           b->head==b->tail && !b->dx && !b->dy && !b->delay && !b->poll && !b->stage){
            // Finish this branch. Leave the PC at the next polling pass.
            unsigned tail=slots-1;
            b->idle_left=39936;
            b->idle_steps+=tail;
            fetches-=tail;rom_start-=tail;
            pc=I;goto done;
        }
        b->idle_at=b->ticks;b->idle_clock=r[0];
    }
    goto branch;
}
rom_local:
    // A branch inside the current immutable line needs no translation.
    // Keep interrupt entry and the three ROM service loops on lookup.
    cycles+=2;pc=I;
    if(c->pending)goto jump;
    if(!--slots)goto done;
    q=block+q->amount;goto dispatch;
bl:
#ifdef A3000_ELITE_LINK
    // Suppress guest AI updates only for injected vessels during live training.
    {
        extern int link_is_live;
        if(link_is_live){
            unsigned call=region+4*(q-block);
            if((r[0]==0x6eff8||r[0]==0x6f0f4) &&
               ((I==0xa560&&call==0xa074)||(I==0x11514&&call==0xc3e0)))goto next;
            if(I==0x2dda0&&call==0x15e44&&(r[0]==0x6ef14||r[0]==0x6f010))goto next;
        }
    }
#endif
    r[14]=(region+((unsigned)(q-block)<<2)+4)|p;
branch:cycles+=2;pc=I;
fast_jump:
    // Fused runs leave one step to charge here, just like a branch.
    // No MEMC changes intervene on these paths. Within the same 4 KiB
    // page the physical offset is linear, even for larger mappings.
    // Check both tag and backing pointer before reusing a hinted line.
    // Leave ROM polls, texture entry points and misses to normal lookup.
    if(region<HIGH && slots>1 && bus && !c->pending && !c->prefetched_pc){
        u32 tag=pc&~127u;
        if(tag!=region){
            volatile u32 *next_source;
            if((tag^region)<4096){
                next_source=source+((int32_t)(tag-region)>>2);
            }else{
                // Cross a page only through a live unrestricted translation.
                // Match the physical backing as well as the virtual tag.
                if(tag<0x8000 || tag>=0x02000000 || !bus->live || bus->overlay)goto jump;
                volatile u32 *page=bus->direct_page[tag>>15];
                if(!page)goto jump;
                next_source=page+((tag&32767)>>2);
            }
            unsigned off=4*(unsigned)(next_source-bus->ram)+(pc&127);
            if((off>=bus->code_first && off<=bus->code_end) ||
               (bus->column_end-off<=COLUMN_BYTES))goto jump;
            unsigned hit=recent[(tag>>7)&511];
            Decoded *target=cache[hit].ops;
            if(target[WORDS].tag!=tag || target[WORDS].source!=next_source)goto jump;
            region=tag;source=next_source;block=target;
        }
        slots--;q=block+((pc&127)>>2);goto dispatch;
    }
    goto jump;
return_psr:{
    u32 value=B;
    pc=value&PCMASK;c->psr=p;restore(c,value);p=c->psr;
    goto jump;
}
// Verified ROM groups only. A short slice executes the initial opcode alone.
unpack_real:{
    // BASIC five-byte real. CMP clears V on this path. Final MOVS
    // rotates a one into bit 31, setting N and C irrespective of TEQ.
    u32 addr=r[0]&~3u;
    if(slots<17 || r[9]>=128 || addr>=0x02000000 ||
       (addr&4095)>4088 || bus->overlay)goto cmpi;
    volatile u32 *page=bus->direct_page[addr>>15];
    if(!page)goto cmpi;
    volatile u32 *v=page+((addr&32767)>>2);
    // The two conditional shifts compose for a 3-byte offset.
    u32 a=v[0],b=v[1],shift=(r[0]&3)*8;
    bus->logical+=2;bus->ramreads+=2;
    r[2]=r[0]<<31;
    a=(a>>shift)|(u32)(((uint64_t)b<<32)>>shift);
    r[1]=(b>>shift)&255;r[3]=a&NBIT;
    r[0]=a|(r[1]?NBIT:0);r[9]=NBIT;
    p=(p&0x0fffffffu)|NBIT|CBIT;
    slots-=15;q+=15;goto next;
}
lookup_value:{
    u32 addr=(r[8]+((r[11]&254u)<<3))&~3u;
    if(slots<4 || addr>=0x02000000 || (addr&4095)>4080 || bus->overlay)goto andi;
    volatile u32 *page=bus->direct_page[addr>>15];
    if(!page)goto andi;
    volatile u32 *v=page+((addr&32767)>>2);
    r[0]=v[0];r[1]=v[1];r[4]=v[2];r[9]=v[3];
    bus->logical+=4;bus->ramreads+=4;
    p=sub_psr(p,r[4],r[11]);slots-=3;q+=3;goto next;
}
// Fold the ROM whitespace check and character classification. On a space
// the branch returns to this instruction. Execute that case normally.
classify_byte:{
    u32 addr=r[11],table=region+4*(q-block)+20+4*0xd6;
    if(slots<6 || addr>=0x02000000 || bus->overlay ||
       table-HIGH>ROM_SIZE-1024 || 0x038e6640u-table<1024)goto direct;
    volatile u32 *page=bus->direct_page[addr>>15];
    if(!page)goto direct;
    u32 byte=((volatile unsigned char*)page)[addr&32767];
    if(byte==32)goto direct;
    r[11]=addr+1;r[4]=table;
    r[10]=bus->rom[((table-HIGH)>>2)+byte];
    bus->logical++;bus->ramreads++;bus->romreads++;
    p=sub_psr(p,r[10],256);
    slots-=5;q+=5;goto next;
}
token_byte:{
    u32 addr=A,base=region+4*(q-block)+12;
    if(slots<3 || addr>=0x02000000 || bus->overlay || bus->size!=ROM_SIZE ||
       base-HIGH>ROM_SIZE-1024 || 0x038e6640u-base<1024)goto direct;
    volatile u32 *page=bus->direct_page[addr>>15];
    if(!page)goto direct;
    u32 byte=((volatile unsigned char*)page)[addr&32767];
    A=addr+1;r[10]=byte;
    r[4]=bus->rom[((base-HIGH)>>2)+byte];
    bus->logical++;bus->ramreads++;bus->romreads++;
    pc=(base+4+r[4])&PCMASK;slots-=2;goto jump;
}
table_load:{
    u32 addr=((region+4*(q-block)+8)&PCMASK)+(B<<2);
    if(addr-HIGH>=ROM_SIZE || bus->overlay || bus->size!=ROM_SIZE ||
       addr==0x038e6640)goto slow;
    D=bus->rom[(addr-HIGH)>>2];
    bus->romreads++;
    goto next;
}
table_branch:
    pc=(I+(B<<q->amount))&PCMASK;goto jump;
offset_branch:
    pc=(A+(B<<q->amount))&PCMASK;goto jump;
movs_const:
    D=I;p=(p&(q->amount?0x1fffffffu:0x3fffffffu))|nz(I)|
          (q->amount?((I>>2)&CBIT):0);goto next;
add_pc:cycles+=2;pc=(A+I)&PCMASK;goto jump;
movpc:cycles+=2;pc=B&PCMASK;goto fast_jump;
ldr:{
    u32 addr=A+I;
    volatile u32 *v=word(c,addr,false);
    if(!v)goto slow;
    cycles+=2;D=ror(*v,(addr&3)*8);goto next;
}
str:{
    u32 addr=A+I;
    volatile u32 *v=word(c,addr,true);
    if(!v)goto slow;
    *v=D;cycles++;
    if(watched[addr>>12]){
        if((addr&~127u)==region && watched[addr>>12]==1)
            discard(block+((addr>>2)&31));
        else invalidate(c,addr,1);
    }
    goto next;
}
ldmia:{
    u32 addr=A;
    volatile u32 *v=word(c,addr,false);
    if(!v || (addr&4095)>4096-I)goto slow;
    cycles+=1+(I>>2);
    if(I==16){
        r[q->d]=v[0];r[q->m]=v[1];r[q->s]=v[2];r[q->amount]=v[3];
    }else for(unsigned list=q->list;list;list&=list-1)r[__builtin_ctz(list)]=*v++;
    if(q->writeback)A=addr+I;
    goto next;
}
stmia:{
    u32 addr=A;
    volatile u32 *v=word(c,addr,true);
    if(!v || (addr&4095)>4096-I)goto slow;
    cycles+=I>>2;
    if(I==16){
        v[0]=r[q->d];v[1]=r[q->m];v[2]=r[q->s];v[3]=r[q->amount];
    }else for(unsigned list=q->list;list;list&=list-1)*v++=r[__builtin_ctz(list)];
    if(watched[addr>>12])invalidate(c,addr,I>>2);
    if(q->writeback)A=addr+I;
    goto next;
}
#undef A
#undef B
#undef D
#undef I
decode:{
    unsigned idx=(unsigned)(q-block);
    u32 op=source[idx];
    unsigned rn=(op>>16)&15,rd=(op>>12)&15,rm=op&15,rs=(op>>8)&15;
    q->n=rn;q->d=rd;q->m=rm;q->s=rs;q->amount=(op>>7)&31;
    q->handler=&&slow;
    static const uint16_t masks[16]={0xf0f0,0xf0f,0xcccc,0x3333,0xff00,0xff,0xaaaa,0x5555,0xc0c,0xf3f3,0xaa55,0x55aa,0xa05,0xf5fa,0xffff,0x0};
    q->pass=masks[op>>28];
    stats.decodes++;
    unsigned key=(op>>20)&255;
    if((op&0x0e000000)==0x0a000000){
        q->handler=(op&(1<<24))?&&bl:&&branch;
        q->arg=(region+idx*4+8+(op<<2))&PCMASK;
        if(region<0x01f03380)goto decoded;
        if(bus && region>=HIGH && !(op&(1u<<24)) && (q->arg&~127u)==region &&
           region!=0x03822580 && region!=0x03824a80 && region!=0x03871a00){
            q->amount=(q->arg&127)>>2;q->handler=&&rom_local;
        }
        if(region==0x03871a80 && idx==0 && bus && bus->wimp)
            q->handler=&&wimp_skip;
        if(region==0x03871a80 && idx==8 && op==0xeafffc9d && bus && bus->wimp)
            q->handler=&&wimp_empty;
        goto overrides;
    }else if((op&0x0ffffff0)==0x01a0f000 && rm!=15){
        q->handler=&&movpc;
        if(region<0x01f03380)goto decoded;
        goto overrides;
    }else if(bus && key>=0x40){
        // The device decoder replaces standalone load/store handlers.
        // Avoid unpacking a register list or computing offsets twice.
        goto device_decode;
    }else if((key&0xfc)==0x88 && rn!=15 && (op&0xffff) &&
              !(op&0x8000) && !(op&(1u<<rn))){
        q->list=op&65535;q->arg=4*__builtin_popcount(q->list);
        if(q->arg==16){
            unsigned l=q->list;
            q->d=__builtin_ctz(l);l&=l-1;
            q->m=__builtin_ctz(l);l&=l-1;
            q->s=__builtin_ctz(l);l&=l-1;
            q->amount=__builtin_ctz(l);
        }
        q->writeback=(key>>1)&1;q->handler=(key&1)?&&ldmia:&&stmia;
    }else if((key&0xf6)==0x50 && rn!=15 && rd!=15){
        q->arg=(key&8)?op&4095:0u-(op&4095);
        q->handler=(key&1)?&&ldr:&&str;
    }else if(rn!=15 && rd!=15){
        if((key&0xe0)==0x20){
            q->arg=ror(op&255,2*((op>>8)&15));
            switch(key){
                case 0x27:q->handler=&&rsbs_i;break;
                case 0x20:q->handler=&&andi;break;
                case 0x21:q->handler=&&andsi;q->amount=(op>>8)&15;break;
                case 0x22:q->handler=&&eori;break;
                case 0x24:q->handler=&&subi;break;
                case 0x26:q->handler=&&rsbi;break;
                case 0x28:q->handler=&&addi;break;
                case 0x29:q->handler=&&addsi;break;
                case 0x31:if(!(op&0xf00))q->handler=&&tsti;break;
                case 0x33:q->amount=(op>>8)&15;q->handler=&&teqi;break;
                case 0x37:q->handler=&&cmni;break;
                case 0x3c:q->handler=&&bici;break;
                case 0x3d:q->handler=&&bicsi;q->amount=(op>>8)&15;break;
                case 0x3e:q->handler=&&mvni;break;
                case 0x35:q->handler=(region<HIGH && op==0xe3520010)?&&sprite_origin:(op==0xe35100ff || op==0xe3500000)?&&clip_pair:&&cmpi;break;
                case 0x38:q->handler=&&orri;break;
                case 0x3a:q->handler=&&movi;break;
            }
        }else if(rm!=15){
            if((op&0xff0)==0){
                switch(key){
                    case 0x00:q->handler=&&andreg;break;
                    case 0x02:q->handler=&&eor;break;
                    case 0x04:q->handler=&&sub;break;
                    case 0x08:q->handler=&&add;break;
                    case 0x11:q->handler=&&tst_reg;break;
                    case 0x13:q->handler=&&teqr;break;
                    case 0x1c:q->handler=&&bic;break;
                    case 0x15:q->handler=&&cmp;break;
                    case 0x18:q->handler=&&orr;break;
                    case 0x1a:q->handler=&&mov;break;
                    case 0x1b:q->handler=&&movs;break;
                }
            }
            if(key==9 && (op&0x70)==0x60 && q->amount)q->handler=&&adds_rot;
            if(key==10 && !(op&0x70))q->handler=&&adc_lsl;
            if(key==0 && (op&0xf0)==0x10 && rs!=15)q->handler=&&and_lsl_reg;
            if(key==2 && (op&0xf0)==0x30 && rs!=15)q->handler=&&eor_lsr_reg;
            if((key==0||key==2) && (op&0xf0)==0x90 && rs!=15)
                q->handler=key?&&mla:&&mul;
        }
    }
    // Route data accesses
    // through MEMC/IOC and recheck interrupts after each slow operation.
    if(bus){
device_decode:
        // Specialise only within the matching ARM instruction class.
        switch(key>>5){
        case 0:
            if(rn!=15&&rd!=15&&rm!=15&&!(op&16)){
                if(q->amount){
                    if(key==0x1a){
                        if((op&96)==0)q->handler=&&lsl;
                        if((op&96)==32)q->handler=&&lsr;
                        if((op&96)==64)q->handler=&&asr;
                        if((op&96)==96)q->handler=&&rotate_right;
                    }
                    if(key==0x1b&&!(op&96))q->handler=&&lsls;
                    if(key==8&&(op&96)==64)q->handler=&&add_asr;
                    if(key==0x1b&&(op&96)==32)q->handler=&&lsrs;
                    if(key==0x1b&&(op&96)==64)q->handler=&&asrs;
                    if(key==9&&!(op&96))q->handler=&&adds_lsl;
                    if(key==0x13 && !(op&96))q->handler=&&teq_lsl;
                    if(key==0x15&&!(op&96))q->handler=&&cmp_lsl;
                    if(key==0x15&&(op&96)==32)q->handler=&&cmp_lsr;
                    if(key==5&&(op&96)==32)q->handler=&&subs_lsr;
                    if(key==9&&(op&96)==64)q->handler=&&adds_asr;
                    if(key==0&&(op&96)==64)q->handler=&&and_asr;
                    if(key==0&&(op&96)==32)q->handler=&&and_lsr;
                    if(key==4&&(op&96)==64)q->handler=&&sub_asr;
                    if(key==8&&(op&96)==32)q->handler=&&add_lsr;
                    if(key==5&&(op&96)==64)q->handler=&&subs_asr;
                    if(key==5&&!(op&96))q->handler=&&subs_lsl;
                    if(key==8&&!(op&96))q->handler=&&add_lsl;
                    if(key==4&&!(op&96))q->handler=&&sub_lsl;
                }else if(!(op&96)){
                    if(key==6)q->handler=&&rsb_reg;
                    if(key==9)q->handler=&&adds;
                    if(key==5)q->handler=&&subs;
                    if(key==0x17)q->handler=&&cmn;
                }
            }
            // Only fuse unconditional RAM instructions with the same mask and
            // shift. The first result must not overwrite the shared mask.
            if(region<HIGH && idx+2<WORDS && op>>28==14 &&
               (q->handler==&&lsr || (q->handler==&&and_lsr && rd!=rn))){
                u32 second=source[idx+1],third=source[idx+2];
                unsigned dest=(second>>12)&15,src=second&15;
                if((second&~0xf00fu)==(op&~0xf00fu) && dest!=15 && dest!=rd && src!=15 &&
                   (third&~0xf80u)==(0xe0800000u|(rd<<16)|(rd<<12)|dest)){
                    q->s=dest;q->pack_shift=(third>>7)&31;
                    q->arg=second;q->handler=&&packed_index;
                }
            }
            if(region<HIGH && (op==0xe093a148 || op==0xe093a14a))q->handler=&&graphics_block;
            if(region<HIGH && op==0xe1a0080b)q->handler=&&basis;
            if(region<HIGH && op==0xe1a08c24)q->handler=&&indexed;
            if(key==0x15 && region<HIGH){
                if(op==0xe15b0003 || op==0xe1510000)q->handler=&&short_div;
                if(op==0xe1570006 || op==0xe1560007)q->handler=&&slope;
                if(op==0xe157000a && region+4*idx==0x4bdb4 && bus->elite_media)
                    q->handler=&&gradient;
                if(op==0xe1510003 && bus->elite_media){
                    switch((region+4*idx)&4095){
                    case 0x4a0:q->amount=X_MAJOR;q->handler=&&edge_walk;break;
                    case 0x560:q->amount=Y_MAJOR;q->handler=&&edge_walk;break;
                    case 0xd7c:q->amount=CLIP_X_MAJOR;q->handler=&&edge_walk;break;
                    case 0xe9c:q->amount=CLIP_Y_MAJOR;q->handler=&&edge_walk;break;
                    }
                }
                if(op==0xe1500007)q->handler=&&span_width;
            }
            if(region<HIGH && op==0xe1a06005)q->handler=&&broadcast;
            if((op&0x0ffffff0)==0x01b0f000 && rm!=15)q->handler=&&return_psr;
            if(region<HIGH && idx+3<WORDS && (op&0xffff0ff0u)==0xe1b00000u &&
               rd!=15 && rm!=15 && q->handler==&&movs){
                u32 neg=0x42600000u|rd*0x11000u,other=source[idx+2]&15;
                if(other!=rd && other!=15 && source[idx+1]==neg &&
                   source[idx+2]==(0xe0000090u|rd*0x10100u|other) && source[idx+3]==neg){
                    q->arg=neg;q->n=other;q->handler=&&signed_product;
                }
            }
            if(region<HIGH && op==0xe15c0004)q->handler=&&copy_bytes;
            if(region<HIGH && op==0xe08b2004)q->handler=&&scan_bytes;
            if(region<HIGH && op==0xe0844002)q->handler=&&sample_bytes;
            if(region<HIGH && (op==0xe0868540 || op==0xe0868541) && q->handler==&&add_asr)
                q->handler=&&raster;
            if(rn!=15 && rd!=15 && rs!=15 && rm!=15 && key==0x1a && (op&0x90)==0x10 && (op&96)!=96){
                q->arg=op;q->handler=&&mov_shift_reg;
            }
            if((op&0x0fff0fff)==0x01a0000f && rd!=15){
                q->arg=(region+idx*4+8)&PCMASK;q->handler=&&link_pc;
            }
            if(key==0x18 && (op&0xd0)==0x10 && rn!=15 && rd!=15 && rm!=15 && rs!=15){
                q->arg=op;q->handler=&&orr_shift;
            }
            if(q->handler==&&slow && rn!=15 && rd!=15 && rm!=15 && !(op&16) && ((op>>7)&31)){
                if(key==0x18 && !(op&64)){q->arg=op;q->handler=&&orr_imm_shift;}
                if(key==0x1c && !(op&96))q->handler=&&bic_lsl;
                if(key==0x15 && (op&96)==64)q->handler=&&cmp_asr;
            }
            if(region<HIGH && op==0xe053a001 && q->handler==&&subs)
                q->handler=&&edge;
            break;
        case 1:
            if((rd==15 && key==0x33) || (rd==15 && rn!=15 && (key==0x3d || key==0x39)) ||
               (rn==15 && rd!=15 && key==0x35)){
                q->arg=ror(op&255,2*((op>>8)&15));
                q->s=key;
                q->handler=key==0x33?&&teqp_i:key==0x35?&&cmp_pc:&&flags_return;
            }
            if(rd==15 && rn!=15 && key==0x28){
                q->arg=ror(op&255,2*((op>>8)&15));q->handler=&&add_pc;
            }
            if(rd!=15&&rn==15&&(key==0x28||key==0x24)){
                u32 delta=ror(op&255,2*((op>>8)&15));
                q->arg=((region+idx*4+8)&PCMASK)+(key==0x28?delta:-delta);q->handler=&&adr;
            }
            if(region>=HIGH && (op&0xfff00fff)==0xe2500001 && rn==rd && rd!=15 &&
               idx+1<WORDS && source[idx+1]==0x1afffffd)q->handler=&&countdown;
            if(key==0x31 && rn!=15 && rd!=15)q->handler=&&tst_rotated;
            if(key==0x25 && rn!=15 && rd!=15 && q->handler!=&&countdown)
                q->handler=(region<HIGH && (op==0xe25aa001 || op==0xe2522001))?&&graphics_block:&&sub_flags;
            break;
        case 2: case 3:
            q->handler=&&slow;
            if((key==0x51||key==0x59)&&rn==15&&rd!=15){
                u32 addr=((region+4*idx+8)&PCMASK)+(key==0x59?(op&4095):0u-(op&4095));
                if(addr<0x02000000||(addr>=HIGH&&addr<0x04000000)){q->arg=addr;q->handler=(region<HIGH && op==0xe51f3058)?&&head_select:&&literal;}
            }
            if(key==0x79 && (op&0x70)==0x40 && q->amount && rm!=15 && rn!=15 && rd!=15){
                q->arg=op;q->handler=&&load_word_asr;
            }
            if(key==0x7d && (op&0x70)==0x20 && q->amount && rm!=15 && rn!=15 && rd!=15){
                q->arg=op;q->handler=&&load_byte_lsr;
            }
            // Re-enter the keyboard scan after its indexed LDR at a slice edge.
            if(op==0xe7103101 && region+idx*4==0x03824ae8 && bus->key_ok){
                q->arg=op;q->handler=&&key_load;
            }
            if((key==0x68||key==0x6c)&&!(op&0x70)&&rm!=15&&rn!=15&&rd!=15)q->handler=&&direct;
            // LDR[B] Rd,[Rn, +/-imm]! commits writeback only after a successful load.
            if(((key&0xf3)==0x53) && rn!=15 && rd!=15 && rn!=rd)q->handler=&&direct;
            if((key&0xf0)==0x50 && rn!=15 && rd!=15 && !(op&(1<<21)))q->handler=&&direct;
            if((key&0xfa)==0x78 && rn!=15 && rd!=15 && rm!=15 && !(op&0x70))q->handler=&&direct;
            if((key==0x49||key==0x4d||key==0x4c||key==0x48) && rn!=15 && rd!=15)q->handler=&&direct;
            if(region<HIGH && op==0xe4d5a001){q->arg=op;q->handler=&&column;}
            if(region<HIGH && ((op==0xe5903004 && ((region+4*idx)&4095)<=4096-20) ||
                                (op&0xffffe000)==0xe4c20000)){
                q->arg=op;q->handler=&&memory_run_entry;
            }
            if(region<HIGH && rd==15 && rn!=15 && (key==0x59 || (key==0x79 && rm!=15 && !(op&0x70)))){
                q->arg=op;q->handler=&&jump_table;
            }
            if(region<HIGH && (op&0xfff0000u)==0x50f0000u && rd!=15){
                q->arg=op;q->handler=&&store_local;
            }
            if(region<HIGH && (op&0xffff0000u)==0xe58f0000u && rd!=15){
                q->arg=op;q->handler=&&store_countdown;
            }
            if(region<HIGH && (op&0xfff00fff)==0xe5900000 && rn!=rd && rn!=15 && rd!=15 &&
               ((region+4*idx)&4095)<=4096-12 && source[idx+1]==(0xe3500000u|(rd<<16)) &&
               source[idx+2]==0x1afffffc){
                q->arg=op;q->handler=&&poll_word;
            }
            if(op==0xe5d2e040 || op==0xe5d21040 || op==0xe5c20000 || op==0xe5c2004c){
                q->arg=op;q->handler=&&ioc_byte;
            }
            if(region>=HIGH && op==0xe5c2004c && idx+6<WORDS && source[idx+1]==0xe5d2e040 &&
               source[idx+2]==0xe13e0001 && source[idx+5]==0xe2500001 && source[idx+6]==0x1afffff8){
                u32 x=source[idx+3],y=source[idx+4];
                if(x==0x0afffffb && y==0xe1a0100e){q->amount=4;q->handler=&&timer_poll;}
                if(x==0x11a0100e && y==0x0afffffa){q->amount=5;q->handler=&&timer_poll;}
            }
            break;
        case 4:
            q->handler=&&slow;
            // LDMDB with writeback and LDMIB without writeback. Keep the
            // base out of the list and leave PC loads to the interpreter.
            if((key==0x93||key==0x99) && rn!=15 && (op&32767) && !(op&(32768|(1u<<rn)))){
                q->handler=&&logical_block;q->arg=op;
                q->amount=4*__builtin_popcount(op&65535);
                q->s=key==0x93?-q->amount:4;
                q->writeback=key==0x93?-q->amount:0;
            }else if((key==0x82||key==0x88||key==0x92||key==0x8a||key==0x89||key==0x8b||key==0x8f) && rn!=15 &&
               (op&65535) && (key==0x89 || !(op&(1u<<rn))) && ((key!=0x82&&key!=0x88&&key!=0x92&&key!=0x8a)||!(op&32768)) &&
               (key!=0x8f||(op&32768))){
                q->handler=&&logical_block;q->arg=op;
                q->amount=4*__builtin_popcount(op&65535);
                // Signed byte deltas fit even the largest register list.
                q->s=key==0x82?4-q->amount:key==0x92?-q->amount:0;
                q->writeback=(key&2)?(key==0x82||key==0x92?-q->amount:q->amount):0;
            }
            if(region>=HIGH && ((op&0x0fffffff)==0x092d4000 ||
               (op&0x0fffffff)==0x08bd4000 || (op&0x0fffffff)==0x08bd8000))
                q->handler=&&stack_word;
            if(region<HIGH && q->handler==&&logical_block && (op&0x0fffffff)==0x08bd8000)
                q->handler=&&pop_pc;
            if((op==0xe8a01ffc || op==0xe8bb0081) && region<HIGH &&
               bus->elite_media && q->handler==&&logical_block){
                unsigned here=region+idx*4;
                if(op==0xe8a01ffc && here==0x245e0)q->handler=&&strip_clear;
                if(op==0xe8bb0081 && (here&4095)<=4096-112)q->handler=&&span_start;
            }
            if(region<HIGH && op==0xe8be1800 && q->handler==&&logical_block)q->handler=&&span_row;
            if(region<HIGH && op==0xe8231fe0)q->handler=&&fill_blocks;
            if(region<HIGH && q->handler==&&logical_block && (op==0xe8ac0e00 || op==0xe89b0060 || op==0xe8bc0215 || op==0xe899003d || op==0xe8bc01ff || op==0xe89c0003 || op==0xe8935f00 || op==0xe89e003f || op==0xe891000e || op==0xe89601c0 || op==0xe89c0018 || op==0xe8ba0027))
                q->handler=&&graphics_block;
            if(region<HIGH && op==0xe89d000f && q->handler==&&logical_block)
                q->handler=&&vertex;
            if(region<HIGH && op==0xe8990050 && q->handler==&&logical_block)
                q->handler=&&bounds_pair;
            if(region<HIGH && op==0xe8ba4080 && q->handler==&&logical_block)
                q->handler=&&masked_words;
            break;
        }
        if((op&0x0f000000)==0x0f000000){
            q->arg=(region+idx*4+4)&PCMASK;q->handler=&&swi_trap;
        }
        // Preserve ARM2 single-store prefetch semantics on writable code.
        if(q->handler==&&slow || q->handler==&&direct || q->handler==&&timer_poll || q->handler==&&tst_rotated)q->arg=op;
        if((key==0x49 || key==0x4d || key==0x5d) && q->handler==&&direct){
            q->handler=&&load_mapped_imm;
            if(op==0xe4949004 && region==0x0381ce00 && idx==16 && bus->elite_media)
                q->handler=&&memory_run_entry;
            if(op==0xe4d86001 && bus->elite_media &&
               (region+idx*4==0x37d84 || region+idx*4==0x37d08))q->handler=&&elite_runs;
        }
        if(key==0x59 && q->handler==&&direct)q->handler=&&load_imm;
        if(key==0x58 && q->handler==&&direct)q->handler=&&store_imm;
    }
overrides:
    // The firmware recognisers below live in ROM except for the three
    // RISC OS transfer veneers. Bypass them for ordinary guest RAM.
    if(region<HIGH){
        if(bus && op==0xe3a0c001)q->handler=&&unpack;
        if(region<0x01f03380)goto decoded;
    }
    // Only immutable ROM, with all opcodes verified inside one cache line.
    if(bus && region-HIGH<ROM_SIZE && bus->size==ROM_SIZE){
        // LDR Rd,[PC,Rm,LSL #2] and ADD PC,PC,Rm (no flag restore).
        if((op&0x0fff0ff0)==0x079f0100 && rm!=15 && rd!=15){
            q->arg=op;q->handler=&&table_load;
        }else if((op&0x0ff0f070)==0x0080f000 && rm!=15){
            q->arg=region+idx*4+8;
            q->handler=rn==15?&&table_branch:&&offset_branch;
        }else if(key==0x23 && rd!=15 && rn!=15){
            q->amount=(op>>8)&15;q->arg=ror(op&255,2*q->amount);
            q->handler=&&eors_const;
        }else if(key==0x3b && rd!=15){
            q->amount=(op>>8)&15;q->arg=ror(op&255,2*q->amount);
            q->handler=&&movs_const;
        }
        if(key==0x13 && (op&0x70)==32 && rn!=15 && rd!=15 && rm!=15 && ((op>>7)&31)){
            q->amount=(op>>7)&31;q->handler=&&teq_lsr;
        }
        if(idx<=15 && op==0xe3590080u &&
           source[idx+1]==0x2a00001eu &&
           source[idx+2]==0xe3c03003u &&
           source[idx+3]==0xe1b02f80u &&
           source[idx+4]==0xe8930003u &&
           source[idx+5]==0x21a00820u &&
           source[idx+6]==0x21800801u &&
           source[idx+7]==0x21a01821u &&
           source[idx+8]==0x41a00420u &&
           source[idx+9]==0x41800c01u &&
           source[idx+10]==0x41a01421u &&
           source[idx+11]==0xe2003102u &&
           source[idx+12]==0xe21110ffu &&
           source[idx+13]==0x03300000u &&
           source[idx+14]==0x13800102u &&
           source[idx+15]==0xe3b09102u &&
           source[idx+16]==0xe1a0f00eu){
            q->arg=128;q->handler=&&unpack_real;
        }
        if(idx<=28 && op==0xe20b10feu &&
           source[idx+1]==0xe0881181u &&
           source[idx+2]==0xe8910213u &&
           source[idx+3]==0xe154000bu){
            q->arg=254;q->handler=&&lookup_value;
        }
        if(idx<=26 && op==0xe4dba001u && source[idx+1]==0xe35a0020u &&
           source[idx+2]==0x0afffffcu && source[idx+3]==0xe28f4fd6u &&
           source[idx+4]==0xe794a10au && source[idx+5]==0xe35a0c01u){
            q->arg=op;q->handler=&&classify_byte;
        }
        if(idx<=29 && (op==0xe4dba001u || op==0xe4dca001u) &&
           source[idx+1]==0xe79f410au && source[idx+2]==0xe08ff004u){
            q->arg=op;q->handler=&&token_byte;
        }
    }
    if((region&~0x7ffu)==0x03819800 && bus && bus->line_ok){
        switch(region+idx*4){
        case 0x03819bc0:case 0x03819be4:case 0x03819bec:case 0x03819bf4:
        case 0x03819b94:q->handler=&&dotted_line;break;
        case 0x03819bb0:q->handler=&&dotted_shift;break;
        case 0x03819bc8:q->arg=op;q->handler=&&dotted_masks;break;
        case 0x03819c10:q->handler=&&dotted_test;break;
        case 0x03819c18:q->handler=&&dotted_rotate;break;
        }
    }
    if((region==0x039a3e00 || region==0x039a3d00) && bus &&
       bus->size==ROM_SIZE && q->handler==&&logical_block){
        const volatile u32 *v=bus->rom+((region-HIGH)>>2)+idx;
        if((region==0x039a3e00 && idx==26 && op==0xe8b0100e &&
            v[1]==0xe8a5100e && v[2]==0xe1500006 && v[3]==0xbafffffb) ||
           (region==0x039a3d00 && idx==31 && op==0xe931001d &&
            v[1]==0xe928001d && v[2]==0xe1510007 && v[3]==0xcafffffb))
            q->handler=&&desktop_relocate;
    }
    if(region==0x03972180 && idx==17 && bus && bus->draw_ok && bus->desktop_idle){
        q->arg=op;q->handler=&&search_loop;
    }
    if(region>=HIGH && bus && bus->search_ok && bus->desktop_idle){
        switch(region+idx*4){
        case 0x03830be8:
            if(op==0xe92d4000 && source[27]==0xe28ce050 && source[28]==0xe79e9101 &&
               source[29]==0xe24fe0e8 && source[30]==0xe159000e && source[31]==0xe8bd8000)
                q->handler=&&search_loop;
            break;
        case 0x03871b10:
            if(op==0xe1310002 && source[5]==0x08bd801e && source[6]==0xe491e004 &&
               source[7]==0xe79e300c && source[8]==0xe593300c && source[9]==0xe1130000 &&
               source[10]==0x13c33102 && source[11]==0x14934000 && source[12]==0x13340000 &&
               source[13]==0x0afffff5)q->handler=&&search_loop;
            break;
        case 0x0380e5a4:
            if(op==0xe4900000 && source[10]==0xe4911000 && source[11]==0xe1500001 &&
               source[12]==0xe1a0f00e)q->handler=&&search_loop;
            break;
        case 0x038c2620:
            if(op==0xe25aa02c && source[9]==0x249be02c &&
               source[10]==0x2131000e && source[11]==0x8afffffb)
                q->handler=&&search_loop;
            break;
        case 0x03808018:
            if(op==0xe15c0002 && source[7]==0x0a000008 && source[8]==0xe79c4001 &&
               source[9]==0xe08cc004 && source[10]==0xe15c000a && source[11]==0xbafffff9)
                q->handler=&&search_loop;
            break;
        case 0x03829aac:
            if(op==0xe4d10001 && source[12]==0xe350007f && source[13]==0x1150000e &&
               source[14]==0x82833001 && source[15]==0x8afffffa)
                q->handler=&&search_loop;
            break;
        case 0x03807c78:case 0x03829ae0:
            q->arg=op;q->handler=&&search_loop;break;
        case 0x03807fd4:
            // All eight words are in the same immutable decode region.
            if(op==0xe791a00b && source[22]==0xe35a0000 && source[23]==0x0a000004 &&
               source[24]==0xe08aa00b && source[25]==0xe15a0002 && source[26]==0x91a0400b &&
               source[27]==0x91a0b00a && source[28]==0x9afffff7){
                q->arg=op;q->handler=&&search_loop;
            }
            break;
        case 0x0380b1b4:case 0x03834018:case 0x03834300:case 0x03867e34:
        case 0x03867e60:case 0x03829a84:
            q->arg=op;q->handler=&&search_loop;break;
        }
    }
    if(region==0x0386d880 && idx==1 && bus && bus->wimp &&
       op==0xe92d403c && source[2]==0xe59ce8a8 && source[3]==0xe35e0001 &&
       source[4]==0x98bd803c && source[5]==0xe28ce02c && source[6]==0xe89e003c &&
       source[7]==0xe1560002 && source[8]==0xb1a06002 && source[9]==0xe1570003 &&
       source[10]==0xb1a07003 && source[11]==0xe1580004 && source[12]==0xc1a08004 &&
       source[13]==0xe1590005 && source[14]==0xc1a09005 && source[15]==0xe1560008 &&
       source[16]==0xb1570009 && source[17]==0xa8bd803c)
        q->handler=&&clip_entry;
    if(region==0x0386d880 && idx==7 && bus && bus->wimp &&
       op==0xe1560002 && source[8]==0xb1a06002 && source[9]==0xe1570003 &&
       source[10]==0xb1a07003 && source[11]==0xe1580004 && source[12]==0xc1a08004 &&
       source[13]==0xe1590005 && source[14]==0xc1a09005 && source[15]==0xe1560008 &&
       source[16]==0xb1570009)q->handler=&&desktop_clip;
    if(bus && bus->bget_ok){
        u32 here=region+idx*4;
        if(here==0x01f033e0 && op==0xe33af000 && (bus->desktop_idle || bus->elite_media)){
            q->arg=0;q->handler=&&swi_dispatch;
        }
        if(here==0x03803290){q->arg=op;q->handler=&&bget;}
        if(here==0x01f033c0 && op==0xe92d1c00 && q->handler==&&logical_block){q->arg=op;q->handler=&&get_entry;}
        if(here==0x01f03390 && op==0xe8bd0800 && q->handler==&&logical_block){q->arg=op;q->handler=&&get_exit;}
    }
#ifdef DISKS
    if(bus&&bus->wimp&&((region+idx*4)==0x038e673c||(region+idx*4)==0x038e628c||(region+idx*4)==0x038e62b4)){
        q->arg=op;q->handler=&&media;
    }
#endif
decoded:
#if defined(__ARM_ARCH_8M_MAIN__) && defined(__thumb__)
    if((op>>28)!=14)q->handler=(void*)((uintptr_t)q->handler|0x80000000u);
#endif
    goto dispatch;
}
}

// Untimed replay on the independent v3 engine, with the same starting state.
// Counts executed classes, including PC writes in the branch group.
Profile sample_mix(Arm *c,unsigned slots){
    Profile out={0};
    while(slots--){
        volatile u32 *ptr=word(c,c->r[15],false);
        if(!ptr)break;
        u32 op=*ptr;
        if(!condition(op>>28,c->psr))out.skip++;
        else if((op&0x0e000000)==0x0a000000 || (op&0x0ffffff0)==0x01a0f000)out.branch++;
        else if((op&0x0fc000f0)==0x90)out.mul++;
        else if((op&0x0c000000)==0x04000000)out.single++;
        else if((op&0x0e000000)==0x08000000)out.multi++;
        else out.alu++;
        execute_v3(c,1);
        if(c->exceptions)break;
    }
    return out;
}

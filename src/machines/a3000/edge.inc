// SPDX-License-Identifier: GPL-3.0-only
// The live scheduler charges slots. Keep optional cycle accounting out
// of the M33 register allocation in the interpreter's dispatch loop.
#if defined(__ARM_ARCH_8M_MAIN__) && !defined(ARM2_REPORT_CYCLES)
#define RASTER_CYCLES NULL
#else
#define RASTER_CYCLES (&cycles)
#endif
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
#define RASTER_RUN __attribute__((noinline,optimize("Os")))
#define EDGE_RUN __attribute__((noinline,optimize("O2")))
#else
#define RASTER_RUN __attribute__((noinline))
#define EDGE_RUN __attribute__((noinline))
#endif
// Four unrolled integer edge walkers. An iteration advances along X or Y,
// occasionally stepping the minor axis. Each row emits an edge, not a
// framebuffer store. Only extend beyond this slice when the device window permits.
enum { X_MAJOR, Y_MAJOR, CLIP_X_MAJOR, CLIP_Y_MAJOR };

#if defined(__ARM_ARCH_8M_MAIN__)
__attribute__((section(".flashdata.edge_pattern")))
#endif
static const u32 edge_pattern[4][16]={
    {0xe1510003,0xaa0002bd,0xe086600b,0xe3550000,0xb0855009,0xbafffff9,
     0xe085500a,0xe2811001,0xe2866d05,0xe4876008},
    {0xe1510003,0xaa00028d,0xe2811001,0xe2866d05,0xe4876008,0xe3550000,
     0xb0855009,0xbafffff7,0xe085500a,0xe086600b},
    {0xe1510003,0xaa000086,0xe35100cc,0xaa000084,0xe090000b,0xda000002,
     0xe3500d05,0xaa000000,0xe086600b,0xe3550000,0xb0855009,0xbafffff3,
     0xe085500a,0xe2911001,0xe2866d05,0xa4876008},
    {0xe1510003,0xaa00003e,0xe35100cc,0xaa00003c,0xe2911001,0xe2866d05,
     0xa4876008,0xe3550000,0xb0855009,0xbafffff5,0xe085500a,0xe090000b,
     0xdafffff2,0xe3500d05,0xaafffff0,0xe086600b}
};

// All four signatures fit in one 4 KiB translation page. The cache key
// includes its physical address. Any write to that page retires all four.
#if defined(__ARM_ARCH_8M_MAIN__)
__attribute__((noinline,section(".flashdata.verify_edges")))
#else
__attribute__((noinline))
#endif
static bool verify_edges(Bus *b,volatile u32 *v,unsigned kind,unsigned end){
    unsigned width=kind>=CLIP_X_MAJOR?16:10;
    for(unsigned row=0;row<4;row++){
        for(unsigned i=0;i<width;i++){
            u32 op=edge_pattern[kind][i];
            // Only branches to the common exit or loop head move.
            if(i==1 || (kind>=CLIP_X_MAJOR && i==3) || (op&0x0f800000)==0x0a800000)
                op-=row*width;
            if(*v++!=op)return false;
        }
    }
    if(*v!=0xeafffffeu-width*4)return false;
    b->code_pages[(end-1)>>12]|=2;
    if(edge_end!=end)edge_kinds=0;
    edge_end=end;edge_kinds|=1u<<kind;
    return true;
}

static EDGE_RUN unsigned polygon_run(Arm *c,volatile u32 *v,
        unsigned kind,u32 *pc,u32 *flags,unsigned slots,u32 *cycles){
    Bus *b=active;
    unsigned page=(unsigned)(v-b->ram)*4&~4095u;
    if(!b->elite_media || c->pending || b->learning || b->overlay || !b->live)return 0;
    if((edge_end!=page+4096 || !(edge_kinds&(1u<<kind))) &&
       !verify_edges(b,v,kind,page+4096))return 0;
    u32 *r=c->r;
    bool clip=kind>=CLIP_X_MAJOR,vertical=kind&1;
    unsigned width=clip?16:10,used=0,row=0;
    // Service still runs on the original schedule. Stores made in
    // advance must not be visible to intervening audio DMA reads.
    unsigned boundary=slots;
    slots+=geometry_window(c,b);
    u32 p=*flags;
    while(slots-used>=6 && (int32_t)r[1]<(int32_t)r[3] &&
          (!clip || (int32_t)r[1]<204)){
        u32 x=r[0],y=r[1],addr=r[6],err=r[5];
        bool minor=!(err&NBIT);
        bool step_x=!vertical || minor,step_y=vertical || minor;
        // The conditional back-edge tests CMP r5,#0 before the error
        // update. Skipped ARM conditionals consume a slot too.
        // The negative-error branch ends at word 10 of a clipped
        // vertical group. The horizontal group can skip its X update
        // without taking the edge back to the loop head.
        unsigned n=minor?width:(vertical?(clip?10:8):width-4);
        bool back=!minor;
        u32 next_psr=sub_psr(p,err,0);
        unsigned taken=back;
        if(step_x){
            if(clip){
                u32 nx=x+r[11];
                // Leave signed overflow to ADDS and BLE in the decoder.
                if((~(x^r[11])&(x^nx))&NBIT)break;
                if((int32_t)nx<=0){n-=3;taken++;back|=vertical;}
                else if(nx>=320){n--;taken++;back|=vertical;}
                else addr+=r[11];
                if(vertical)next_psr=(int32_t)nx<=0?add_psr(p,x,r[11]):sub_psr(p,nx,320);
                x=nx;
            }else addr+=r[11];
        }
        if(n>slots-used)break;
        if(step_y){
            // In vertical loops the row is written *before* the minor step.
            u32 value=(vertical?r[6]:addr)+320;
            addr+=320;
            if(clip && !vertical)next_psr=add_psr(p,y,1);
            ++y;
            if(!clip || !(y&NBIT)){
                volatile u32 *dst=write_span(b,r[7],4);
                if(!dst || ((unsigned)(dst-b->ram)*4&~4095u)==page ||
                   (used+n>boundary && dma_overlap(b,dst,4)))break;
                b->logical++;b->ramwrites++;
                bus_put(c,r[7],value,dst,false);
                r[7]+=8;
            }
        }
        p=next_psr;r[0]=x;r[1]=y;r[5]=err+r[minor?10:9];r[6]=addr;
        used+=n;
        if(cycles)*cycles+=2*taken;
        if(back)row=0;
        else if(++row==4){
            if(used==slots)break; // unconditional branch still pending
            used++;
            if(cycles)*cycles+=2;
            row=0;
        }
    }
    *flags=p;*pc+=4*row*width;
    return used;
}

// Raster fill setup. The per-width jump table remains guest data. Read it
// after the pixel writes, even when an alias overlaps the selected entry.
#if defined(__ARM_ARCH_8M_MAIN__)
__attribute__((noinline,section(".flashdata.verify_span")))
#else
__attribute__((noinline))
#endif
static bool verify_span(Bus *b,volatile u32 *v,unsigned end){
#if defined(__ARM_ARCH_8M_MAIN__)
    __attribute__((section(".flashdata.span_pattern")))
#endif
    static const u32 pattern[]={
        0xe8bb0081,0xe3500407,0xaa000018,0xe1500007,0xc1a01007,0xc1a07000,0xc1a00001,
        0xe0478000,0xe3580003,0xda00000f,0xe2101003,0x0a00000d,0xe3510002,0x0a000005,
        0x2a000008,0xe4c06001,0xe4c06001,0xe4c06001,0xe2588003,0xea000005,0xe4c06001,
        0xe4c06001,0xe2588002,0xea000001,0xe4c06001,0xe2588001,0xe28f7f8f,0xe797f108
    };
    for(unsigned i=0;i<sizeof pattern/sizeof *pattern;i++)
        if(v[i]!=pattern[i])return false;
    b->code_pages[(end-1)>>12]|=2;span_end=end;return true;
}

// The indirect fill routine emits groups of six words, an optional
// shorter register list, then 0..3 bytes and a branch back to the head.
// Read the actual target and every opcode before touching the destination.
// A mismatch leaves the already-completed span setup intact.
static RASTER_RUN unsigned span_tail(Bus *b,u32 *r,u32 *pc,unsigned room,unsigned boundary,u32 *cycles){
    static const uint16_t masks[]={0,0x400,0x1400,0x1410,0x1430,0x1630};
    unsigned w=r[8];
    if(!w){
        if(*pc!=0x4e580)return 0;
        volatile u32 *branch=indexed_read(b,*pc);
        if(!branch || *branch!=0xeafffd19)return 0;
        *pc=0x4d9ec;
        if(cycles)*cycles+=2;
        return 1;
    }
    unsigned words=w>>2,groups=words/6,rest=words%6,bytes=w&3;
    unsigned n=groups+(rest!=0)+bytes+1;
    u32 target=*pc;
    if(n>room || target<0x4e000 || target>0x4f000-4*n)return 0;
    volatile u32 *ins=indexed_read(b,target);
    if(!ins)return 0;
    unsigned i=0;
    for(;i<groups;i++)if(ins[i]!=0xe8a01634)return 0;
    if(rest && ins[i++]!=(0xe8a00000u|masks[rest]))return 0;
    for(;i<n-1;i++)if(ins[i]!=0xe4c06001)return 0;
    unsigned back=(0x4d9ecu-target-4*i-8)>>2;
    if(ins[i]!=(0xea000000u|(back&0xffffff)))return 0;
    unsigned addr=r[0],off=addr&3,span=(off+w+3)&~3u;
    volatile u32 *dst=write_span(b,addr&~3u,span);
    if(!dst || (dst<ins+n && dst+span/4>ins) ||
       (n>boundary && dma_overlap(b,dst,span)) || !prepare_words(b,dst,span))return 0;
    for(i=0;i<groups;i++){
        dst[0]=r[2];dst[1]=r[4];dst[2]=r[5];dst[3]=r[9];dst[4]=r[10];dst[5]=r[12];
        dst+=6;
    }
    for(unsigned mask=masks[rest];mask;mask&=mask-1)*dst++=r[__builtin_ctz(mask)];
    volatile uint8_t *out=(volatile uint8_t *)dst+off;
    for(i=0;i<bytes;i++)out[i]=r[6];
    b->ramwrites+=words+bytes;b->logical+=words+bytes;
    r[0]+=w;
    if(cycles)*cycles+=2;
    *pc=0x4d9ec;
    return n;
}

static RASTER_RUN unsigned span_head(Arm *c,volatile u32 *v,u32 *pc,
        u32 *psr,unsigned slots,u32 *cycles){
    Bus *b=active;
    u32 *r=c->r,src=r[11],here=*pc;
    if(!b->elite_media || (*psr&3) || b->overlay || !b->live ||
       c->pending || b->learning || (src&3) || (src&4095)>4088)return 0;
    unsigned end=(unsigned)(v-b->ram)*4+112;
    if(span_end!=end && !verify_span(b,v,end))return 0;
    // One event horizon for all rows. Re-read endpoints and the writable
    // table for every row, and stop if a store retired the setup code.
    unsigned used=0,room=slots+geometry_window(c,b);
    for(;;){
        volatile u32 *pair=indexed_read(b,src);
        if(!pair)break;
        u32 left=pair[0],right=pair[1];
        if((left|right)>=0x02000000)break; // includes end marker
        bool swap=left>right;
        u32 x=swap?right:left,w=(swap?left:right)-x;
        if(w>320)break;
        unsigned align=x&3,pad=w<=3?0:(-x)&3;
        // Count conditional instructions too, including the not-taken branches.
        unsigned n=w<=3?12:!align?14:align==1?22:align==2?20:19;
        if(n>room-used)break;
        u32 table=here+0x2ac; // ADR at +0x68, pipelined PC +8, immediate 0x23c
        volatile u32 *entry=indexed_read(b,table+4*(w-pad));
        if(!entry)break;
        if(pad){
            volatile u32 *dst=write_span(b,x&~3u,4);
            if(!dst || (dst>=v && dst<v+28) ||
               (used+n>slots && dma_overlap(b,dst,4)))break;
            // At most three prefix bytes, all in the same aligned word.
            for(unsigned i=0;i<pad;i++)bus_put(c,x+i,r[6],dst,true);
            b->ramwrites+=pad;b->logical+=pad;
        }
        if(w<=3){
            if(swap)r[1]=x;
            *psr=sub_psr(*psr,w,3);
        }else{
            r[1]=align;
            *psr=pad?sub_psr(*psr,w,pad):((*psr&0x0fffffffu)|ZBIT|CBIT);
        }
        r[0]=x+pad;r[7]=table;r[8]=w-pad;r[11]=src+8;
        b->ramreads+=3;b->logical+=3;
        if(cycles)*cycles+=pad==2?4:2;
        *pc=*entry&PCMASK;
        used+=n;
        if(here!=0x4d9ec || used==room || b->poll_phase || c->prefetched_pc)break;
        unsigned tail=span_tail(b,r,pc,room-used,slots>used?slots-used:0,cycles);
        if(!tail)break;
        used+=tail;
        src=r[11];
        if(room-used<12 || span_end!=end || (src&4095)>4088)break;
    }
    return used;
}

// Elite's unsigned edge-gradient division. With r11 initially one, the
// first loop doubles divisor and bit mask k times. The second loop performs
// k+1 trials, returning the divisor to its original value. No guest stores.
static RASTER_RUN unsigned gradient_divide(Arm *c,volatile u32 *v,
        u32 *psr,unsigned slots,u32 *cycles){
    Bus *b=active;
    u32 *r=c->r,d=r[7],a=r[10];
    if(!b->elite_media || !b->live || b->overlay || b->learning || c->pending ||
       r[11]!=1 || !d || ((a|d)&NBIT))return 0;
    unsigned k=0;
    if(a>d){
        k=__builtin_clz(d)-__builtin_clz(a);
        k+=(d<<k)<a;
    }
    unsigned n=11+10*k;
    if(n>slots && n-slots>geometry_window(c,b))return 0;
    // Fixed virtual address. All eleven instructions share one page.
    // Check live code on every entry, including any writable aliases.
    static const u32 pattern[]={0xe157000a,0x31a07087,0x31a0b08b,0x3afffffb,
        0xe3a0c000,0xe15a0007,0x204aa007,0x208cc00b,0xe1b0b0ab,0x11a070a7,0x1afffff9};
    for(unsigned i=0;i<11;i++)if(v[i]!=pattern[i])return 0;
    r[12]=a/d;r[10]=a%d;r[11]=0;
    // Final CMP uses two non-negative operands (V clear). MOVS shifts
    // out the last one, setting C and Z. ADD/SUB/LSR do not set flags.
    *psr=(*psr&0x0fffffffu)|CBIT|ZBIT;
    if(cycles)*cycles+=4*k;
    return n;
}

// Seven STMIA writes clear a 312-byte strip with 8 bytes between rows.
// Match the entire loop and uniform fill value. Never skip the 8-byte
// border by widening the store. Edges, faults and aliases use ARM fallback.
static RASTER_RUN unsigned clear_strips(Arm *c,volatile u32 *v,
        u32 *pc,u32 *psr,unsigned slots,u32 *cycles){
    Bus *b=active;
    u32 *r=c->r,value=r[1];
    if(!b->elite_media || !b->live || b->overlay || b->learning || c->pending ||
       (*psr&3) || (r[0]&3))return 0;
    static const u32 pattern[]={0xe8a01ffc,0xe8a01ffe,0xe8a01ffe,0xe8a01ffe,
        0xe8a01ffe,0xe8a01ffe,0xe8a000fe,0xe2800008,0xe150000e,0xbafffff5};
    for(unsigned i=0;i<10;i++)if(v[i]!=pattern[i])return 0;
    for(unsigned i=2;i<=12;i++)if(value!=r[i])return 0;
    unsigned used=0,limit=slots+geometry_window(c,b);
    while(used+10<=limit){
        volatile u32 *dst=write_span(b,r[0],312);
        if(!dst || (dst<v+10 && dst+78>v) ||
           (used+10>slots && dma_overlap(b,dst,312)) || !prepare_words(b,dst,312))break;
        for(unsigned i=0;i<78;i+=6){
            dst[i]=value;dst[i+1]=value;dst[i+2]=value;
            dst[i+3]=value;dst[i+4]=value;dst[i+5]=value;
        }
        b->logical+=78;b->ramwrites+=78;
        r[0]+=320;used+=10;
        *psr=sub_psr(*psr,r[0],r[14]);
        if((int32_t)r[0]>=(int32_t)r[14]){*pc+=40;break;}
        if(cycles)*cycles+=2;
    }
    return used;
}

#undef RASTER_RUN
#undef EDGE_RUN

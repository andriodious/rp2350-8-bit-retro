// SPDX-License-Identifier: GPL-3.0-only
// Elite final-approach sprites. Each encoded byte names a palette entry
// and a run length minus one. The 37d08 variant skips transparent runs.
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
__attribute__((noinline,optimize("Os")))
#else
__attribute__((noinline))
#endif
static unsigned elite_rle(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots,u32 *cycles){
    static const u32 common[]={0xe4d86001,0xe1a0b556,0xe7d7b00b,0xe0066003};
    static const u32 solid[]={0xe4c2b001,0xe2899001,0xe2566001,0xaafffffb,0xe1590000,0xbafffff5};
    static const u32 skip[]={0xe35b0000,0x1a00000a,0xe2866001,0xe0822006,0xe0899006,0xe1590000,0xbafffff4};
    Bus *b=active;
    u32 *r=c->r;
    if(!b->elite_media || !b->live || b->overlay || b->learning || (*p&3) ||
       c->pending || c->prefetched_pc)return 0;
    bool trans=*pc==0x37d08;
    // The fixed entry points and both legs of the split loop share a page.
    // Check every instruction executed by the helper, including both BLTs.
    for(unsigned i=0;i<4;i++)if(v[i]!=common[i])return 0;
    if(trans)for(unsigned i=0;i<7;i++)if(v[4+i]!=skip[i])return 0;
    volatile u32 *body=v+(trans?17:4);
    for(unsigned i=0;i<5;i++)if(body[i]!=solid[i])return 0;
    if(body[5]!=(trans?0xbaffffe8u:solid[5]))return 0;
    unsigned used=0,limit=slots+geometry_window(c,b),shift=r[5]&255;
    if(shift>8)shift=8; // ASR of a zero-extended byte.
    while(limit-used>=10){
        volatile u32 *src=indexed_read(b,r[8]);
        if(!src)break;
        unsigned value=((volatile uint8_t *)src)[r[8]&3];
        unsigned index=r[7]+(value>>shift);
        volatile u32 *entry=indexed_read(b,index);
        if(!entry)break;
        unsigned colour=((volatile uint8_t *)entry)[index&3],n=(value&r[3])+1;
        bool write=!trans || colour;
        unsigned cost=write?6+2*trans+4*n:11;
        if(cost>limit-used)break;
        if(write){
            unsigned offset=r[2]&3,bytes=(n+offset+3)&~3u;
            volatile u32 *dst=write_span(b,r[2]&~3u,bytes);
            if(!dst || (dst<body+6 && dst+bytes/4>v) ||
               (used+cost>slots && dma_overlap(b,dst,bytes)) ||
               !prepare_words(b,dst,bytes))break;
            // Re-read source and palette after each run, including aliases.
            volatile uint8_t *out=(volatile uint8_t *)dst+offset;
            for(unsigned i=0;i<n;i++)out[i]=colour;
            b->logical+=n;b->ramwrites+=n;
        }
        r[8]++;r[11]=colour;r[6]=write?~0u:n;r[2]+=n;r[9]+=n;
        b->logical+=2;b->ramreads+=2;
        *p=sub_psr(*p,r[9],r[0]);
        used+=cost;
        bool repeat=(int32_t)r[9]<(int32_t)r[0];
        if(cycles)*cycles+=1+2*(repeat+(write?n-1+trans:0));
        if(!repeat){*pc+=trans?(write?0x5c:0x2c):0x28;break;}
    }
    return used;
}

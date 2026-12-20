// SPDX-License-Identifier: GPL-3.0-only
// RISC OS 3.11 dotted lines (including Wimp drag outlines). Only map
// aligned supervisor RAM within one MEMC page. Never speculate on I/O.
static inline volatile u32 *line_ram(Bus *b,u32 a,unsigned size){
    if(a>=0x02000000 || (a&3) || (a&32767)+size>32768)return NULL;
    int pp=b->map[a>>15];
    if(pp<0)return NULL;
    return b->ram+(((pp&63)<<13)|((a&32767)>>2));
}
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((section(".flashdata.desktop_line")))
#endif
static __attribute__((noinline))
unsigned desktop_line(Arm *c,Bus *b,u32 *r,u32 *psr,u32 *pc,unsigned slots){
    if(!b->desktop_idle || b->vid[56]!=0xe000007a || b->shift!=15 ||
       !(*psr&3) || b->overlay || b->learning || b->poll_phase || b->reference ||
       r[12]>=0x02000000 || (r[12]&3))return 0;
    volatile u32 *pat=line_ram(b,r[1],12);
    if(!pat)return 0;
    unsigned offset=(unsigned)(pat-b->ram)*4;
    if(offset-b->reg[0]<81920 || offset+8-b->reg[0]<81920 ||
       offset-b->reg[3]<256 || offset+8-b->reg[3]<256 ||
       b->code_pages[offset>>12] || b->code_pages[(offset+8)>>12])return 0;
    unsigned left=slots;
    u32 p=*psr;
    // Resume only at a complete group boundary. Never replay the
    // pattern update or pixel store from the preceding service slice.
    if(*pc==0x03819bc0)goto paint;
    if(*pc==0x03819be4)goto decrement;
    if(*pc==0x03819bec)goto test_error;
    if(*pc==0x03819bf4)goto step_row;
    if(*pc==0x03819c10 && left>=7)goto rotate_tail;
    while(left>=11){
        // 19b94..19bbc. Refill the dash pattern only on counter wrap.
        u32 n=pat[0],lo=pat[1],hi=pat[2];
        if(!n){
            volatile u32 *pair=line_ram(b,r[12]+456,8),*length=line_ram(b,r[12]+1356,4);
            if(!pair || !length)break;
            lo=pair[0];hi=pair[1];n=*length;
            b->ramreads+=3;b->logical+=3;
        }
        r[10]=n-1;r[11]=lo<<1;r[14]=(hi<<1)|(lo>>31);
        pat[0]=r[10];pat[1]=r[11];pat[2]=r[14];
        b->ramreads+=3;b->ramwrites+=3;b->logical+=6;
        p=(p&0x0fffffff)|nz(hi<<1)|((hi>>31)*CBIT);
        left-=11;
        if(hi&NBIT){
            *pc=0x03819bc0;
paint:
            if(left<3)break;
            volatile u32 *table=line_ram(b,r[12]+188,4),*pixel=line_ram(b,r[7],4);
            if(!table || !pixel)break;
            u32 a=*table+(r[9]<<3);
            // The standard colour masks are in ROM. Keep the drive
            // interception and any unaligned reads on the regular bus.
            bool rom=a-HIGH<=ROM_SIZE-8 && !(a&3) &&
                     a!=0x038e663c && a!=0x038e6640;
            volatile u32 *pair=rom?b->rom+((a-HIGH)>>2):line_ram(b,a,8);
            if(!pair)break;
            if(left<9){
                // Only the final instruction writes a pixel.
                r[10]=pair[0];r[11]=pair[1];
                if(left>=4)r[10]&=r[8];
                if(left>=5)r[11]&=r[8];
                if(left>=6)r[14]=*pixel;
                if(left>=7)r[14]|=r[10];
                if(left>=8)r[14]^=r[11];
                unsigned reads=1+(left>=6);
                b->logical+=reads+(rom?0:2);b->ramreads+=reads+(rom?0:2);
                if(rom)b->romreads+=2;
                *pc+=left*4;left=0;break;
            }
            r[10]=pair[0]&r[8];r[11]=pair[1]&r[8];
            r[14]=(*pixel|r[10])^r[11];
            b->ramreads+=rom?2:4;b->ramwrites++;b->logical+=rom?3:5;
            if(rom)b->romreads+=2;
            // Only plain display RAM can bypass normal store tracking.
            unsigned off=(unsigned)(pixel-b->ram)*4,delta=off-b->reg[0];
            if(delta<81920 && off-b->reg[3]>=256 && !b->code_pages[off>>12] && b->live){
                unsigned y=delta/320;
                b->dirty[y>>5]|=1u<<(y&31);
                *pixel=r[14];
            }else bus_put(c,r[7],r[14],pixel,false);
            left-=9;
        }
decrement:
        *pc=0x03819be4;
        if(left<2)break;
        p=sub_psr(p,r[0],1);left-=2;
        if(!--r[0]){*pc=0x03819c2c;break;}
test_error:
        *pc=0x03819bec;
        if(left<2)break;
        p=sub_psr(p,r[2],0);left-=2;
        if(r[2]&NBIT){
step_row:
            *pc=0x03819bf4;
            if(left<7)break;
            r[9]=(r[9]+((r[6]&NBIT)?-1u:1u))&7;
            r[7]+=r[6];p=add_psr(p,r[2],r[3]);r[2]+=r[3];left-=7;
            if(r[2]&NBIT){*pc=0x03819b94;continue;}
        }
        *pc=0x03819c10;
        if(left<7){
            // TST preserves C and V. RORS replaces C for nonzero shifts.
            if(left)p=(p&0x3fffffff)|nz(r[8]&r[5]);
            if(left>=2 && (p&NBIT))r[7]+=4;
            if(left>=3){
                unsigned n=r[5]&255;
                r[8]=ror(r[8],n);
                p=(p&(0x0fffffff|VBIT))|nz(r[8])|(n?(r[8]>>31)*CBIT:p&CBIT);
            }
            if(left>=4 && (p&NBIT)){
                p=sub_psr(p,0,r[5]);r[11]=0-r[5];
                if(left>=5 && (p&NBIT))r[7]-=4;
            }
            if(left>=6)r[2]-=r[4];
            *pc+=left*4;left=0;break;
        }
rotate_tail:
        if(r[8]&r[5]&NBIT)r[7]+=4;
        u32 amount=r[5]&255;
        r[8]=ror(r[8],amount);
        p=(p&(0x0fffffff|VBIT))|nz(r[8])|(amount?(r[8]>>31)*CBIT:p&CBIT);
        if(r[8]&NBIT){
            p=sub_psr(p,0,r[5]);r[11]=0-r[5];
            if(p&NBIT)r[7]-=4;
        }
        r[2]-=r[4];left-=7;
        *pc=0x03819b94;
    }
    // Finish a short prefix at the exact service boundary. Check only
    // mappings needed by executed loads, before committing any state.
    if(left && left<11 && *pc==0x03819b94){
        *psr=p;
        u32 n=pat[0],lo=pat[1],hi=pat[2];
        unsigned reads=3;
        if(left>=2)p=sub_psr(p,n,0);
        if(!n && left>=3){
            n=r[12]+456;
            if(left>=4){
                volatile u32 *pair=line_ram(b,n,8);
                if(!pair)return slots-left;
                lo=pair[0];hi=pair[1];reads+=2;
            }
            if(left>=5){
                volatile u32 *length=line_ram(b,r[12]+1356,4);
                if(!length)return slots-left;
                n=*length;reads++;
            }
        }
        if(left>=6)n--;
        if(left>=7){
            p=(p&0x0fffffff)|nz(hi<<1)|((hi>>31)*CBIT);
            hi<<=1;
        }
        if(left>=8)hi|=lo>>31;
        if(left>=9)lo<<=1;
        if(left==10){
            pat[0]=n;pat[1]=lo;pat[2]=hi;
            b->ramwrites+=3;b->logical+=3;
        }
        r[10]=n;r[11]=lo;r[14]=hi;
        b->ramreads+=reads;b->logical+=reads;
        *pc+=left*4;left=0;
    }
    *psr=p;
    return slots-left;
}

// Walk contiguous inactive Wimp slots with one translation per page.
// Blocked and timed tasks still observe the guest's own clock. Fall back
// before selecting a runnable task or crossing a device service boundary.
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((section(".flashdata.wimp_scan")))
#endif
static __attribute__((noinline))
unsigned wimp_scan(Bus *b,u32 *r,u32 *psr,u32 *pc,unsigned slots){
    if(!(*psr&3) || b->overlay || b->shift!=15)return 0;
    unsigned left=slots,reads=0;
    while(left>=10){
        u32 addr=r[5]<r[7]?r[5]:r[12]+0x1480;
        volatile u32 *v=line_ram(b,addr,4);
        if(!v)break;
        do{
            u32 task=*v++;
            unsigned cost=10;
            if(!(task&NBIT)){
                volatile u32 *header=line_ram(b,task,4);
                if(!header)goto stop;
                u32 flags=*header;
                if(!(flags&1)){
                    if(!(flags&0x100000) || left<15)goto stop;
                    volatile u32 *until=line_ram(b,task+252,4);
                    if(!until)goto stop;
                    u32 t=*until;
                    if(!((r[0]-t)&NBIT))goto stop;
                    r[2]=t;reads++;cost=15;
                }
                r[14]=flags;reads++;
            }
            r[5]=addr+=4;r[4]=task;
            reads++;left-=cost;
            if(!--r[6]){*pc=0x03871aa0;goto stop;}
        }while(left>=10 && addr<r[7] && (addr&32767));
    }
stop:
    if(reads)*psr=sub_psr(*psr,r[6]+1,1);
    b->logical+=reads;b->ramreads+=reads;
    // Stop exactly after CMP or either conditional ADD. In particular
    // a two-slot budget can leave the wrap address half constructed.
    if(left && left<4 && *pc==0x03871a64){
        *psr=sub_psr(*psr,r[5],r[7]);
        if(left>=2 && r[5]>=r[7])r[5]=r[12]+(left==2?0x80u:0x1480u);
        *pc+=4*left;
        left=0;
    }
    // Finish a partial inactive slot up to the exact IOC boundary.
    // The rotated TST immediate sets carry and preserves CMP overflow.
    if(left>=4 && left<10 && *pc==0x03871a64){
        u32 addr=r[5]<r[7]?r[5]:r[12]+0x1480;
        volatile u32 *v=line_ram(b,addr,4);
        if(v && (*v&NBIT)){
            u32 flags=sub_psr(*psr,r[5],r[7]);
            r[4]=*v;r[5]=addr+4;b->logical++;b->ramreads++;
            if(left>=5)flags=(flags&(VBIT|0x0fffffff))|NBIT|CBIT;
            if(left==9){flags=sub_psr(flags,r[6],1);r[6]--;}
            *psr=flags;
            *pc=left<8?0x03871a64+4*left:0x03871a98+4*(left-8);
            left=0;
        }
    }
    b->scansteps+=slots-left;
    return slots-left;
}

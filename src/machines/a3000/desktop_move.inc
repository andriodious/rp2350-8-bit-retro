// SPDX-License-Identifier: GPL-3.0-only
// RISC OS application relocation. Each LDM reads all four words before
// its STM, including when source and destination alias in physical RAM.
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((section(".flashdata.desktop_move")))
#endif
static __attribute__((noinline)) unsigned desktop_move(Bus *b,u32 *r,u32 *psr,u32 *pc,unsigned budget){
    if(!b->desktop_idle || b->vid[56]!=0xe000007a || b->shift!=15 ||
       b->overlay || b->learning || b->poll_phase || b->reference)return 0;
    bool back=*pc==0x039a3d7c;
    u32 src=r[back?1:0],dst=r[back?8:5],limit=r[back?7:6];
    if((src|dst)&3)return 0;
    unsigned count=0;
    while(budget>=4){
        u32 a=src-(back?16:0),d=dst-(back?16:0);
        if(a>=0x02000000 || d>=0x02000000 || (a&4095)>4080 || (d&4095)>4080)break;
        volatile u32 *s=b->direct_page[a>>15],*t=b->direct_page[d>>15];
        if(!s && !(s=refill_direct(b,a)))break;
        if(!t && !(t=refill_direct(b,d)))break;
        s+=(a&32767)>>2;t+=(d&32767)>>2;
        unsigned off=(unsigned)(t-b->ram)*4;
        if(off+12-b->reg[0]<81932 || off+12-b->reg[3]<268)break;
        u32 x=s[0],y=s[1],z=s[2],w=s[3];
        code_write(b,off,16);
        t[0]=x;t[1]=y;t[2]=z;t[3]=w;
        if(back){r[0]=x;r[2]=y;r[3]=z;r[4]=w;src-=16;dst-=16;}
        else{r[1]=x;r[2]=y;r[3]=z;r[12]=w;src+=16;dst+=16;}
        count+=4;budget-=4;
        if(back?(int32_t)src<=(int32_t)limit:(int32_t)src>=(int32_t)limit){
            *pc+=16;break;
        }
    }
    if(count){
        r[back?1:0]=src;r[back?8:5]=dst;*psr=sub_psr(*psr,src,limit);
        b->logical+=2*count;b->ramreads+=count;b->ramwrites+=count;
    }
    return count;
}

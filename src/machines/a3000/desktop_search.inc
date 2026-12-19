// SPDX-License-Identifier: GPL-3.0-only
// ROM searches used by RISC OS Draw. Only ordinary RAM and ROM may be
// read speculatively. Account for loads only when a full iteration fits.
static inline volatile u32 *search_ptr(Bus *b,u32 addr,unsigned *rom){
    u32 a=addr&~3u;
    if(a-HIGH<ROM_SIZE && a!=0x038e6640){
        (*rom)++;
        return b->rom+((a-HIGH)>>2);
    }
    return line_ram(b,a,4);
}
static inline bool search_byte(Bus *b,u32 a,unsigned *rom,u32 *out){
    volatile u32 *p=search_ptr(b,a,rom);
    if(!p)return false;
    *out=((volatile unsigned char*)p)[a&3];
    return true;
}
#ifdef __ARM_ARCH_8M_MAIN__
__attribute__((section(".flashdata.desktop_search")))
#endif
static __attribute__((noinline))
unsigned desktop_search(Bus *b,u32 *r,u32 *psr,u32 *pc,unsigned slots){
    if(!(*psr&3) || b->shift!=15 || b->overlay || b->reference ||
       b->vid[56]!=0xe000007a)return 0;
    unsigned left=slots,loads=0,rom=0;
    u32 p=*psr;
    switch(*pc){
    case 0x039721c4:{ // Draw's packed coverage filter, one nibble per iteration.
        // All five lookups must stay in the immutable ROM table. The
        // dispatcher's 64-step service boundary limits this to two pixels.
        if(!b->draw_ok || r[1]!=0xf0000000u || r[3]!=511 || r[4]!=0x03972553)break;
        volatile uint8_t *table=(volatile uint8_t*)b->rom+(0x03972553-HIGH);
        while(left>=28 && r[2]<=28){
            unsigned n=r[2],sum=(r[6]>>n>>4)&1;
            unsigned a=(r[7]>>n)&511,h=(r[8]>>n)&511,k=(r[9]>>n)&511;
            unsigned d=(r[10]>>n)&511,e=(r[11]>>n)&511,f=(r[12]>>n)&511;
            if(a){sum+=table[-(int)a];rom++;}
            if(h){sum+=table[h];rom++;}
            if(k){sum+=table[k]+((k>>4)&1);rom++;}
            if(d){sum+=table[d];rom++;}
            if(e){sum+=table[-(int)e];rom++;}
            r[14]=f>>5;
            sum+=14+((f>>4)&1);
            // ANDS LSL #24 takes carry from bit 8. ORRS LSR #4 then
            // replaces NZC, preserving the overflow from the intervening CMP.
            u32 v=(sum&256)?r[1]:((sum<<24)&r[1]);
            p=sub_psr(p,v,0x10000000);
            r[0]=v<=0x10000000?0:v;
            bool done=(r[5]&8)!=0;
            r[5]=r[0]|(r[5]>>4);
            p=(p&(VBIT|0x0fffffff))|nz(r[5])|(done?CBIT:0);
            left-=28;
            if(done){*pc=0x03972234;break;}
            r[2]+=4;
        }
        loads=rom;
        break;
    }
    case 0x0380b1b4: // Compare the low 28 bits of successive table entries.
        while(left>=4){
            u32 a=r[10],end=r[9];
            if(a==end){p=sub_psr(p,a,end);left-=4;*pc+=16;break;}
            unsigned nr=0;
            volatile u32 *v=search_ptr(b,a+4,&nr);
            if(!v || (a&3))break;
            r[10]=a+4;r[12]=*v;loads++;rom+=nr;
            u32 diff=r[11]^(r[12]<<4);
            p=(sub_psr(p,a,end)&(VBIT|0x0fffffff))|nz(diff)|((r[12]<<1)&CBIT);
            left-=4;
            if(!diff){*pc+=16;break;}
        }
        break;
    case 0x03834300:{ // Copy short translated strings from ROM to RAM.
        unsigned n=slots/4;
        if(n>r[3])n=r[3];
        if(!n || (p&ZBIT) || b->learning || b->poll_phase ||
           r[1]-HIGH>ROM_SIZE-n || (r[1]<0x038e6644 && r[1]+n>0x038e6640))break;
        volatile u32 *dest=line_ram(b,r[2]&~3u,n+(r[2]&3));
        if(!dest)break;
        unsigned off=(unsigned)(dest-b->ram)*4+(r[2]&3);
        if((off&4095)+n>4096 || b->code_pages[off>>12] ||
           off+n-1-b->reg[0]<81920+n-1 || off+n-1-b->reg[3]<256+n-1)break;
        volatile uint8_t *to=(volatile uint8_t*)b->ram+off;
        volatile uint8_t *from=(volatile uint8_t*)b->rom+(r[1]-HIGH);
        u32 last=0;
        for(unsigned j=0;j<n;j++){last=from[j];to[j]=last;}
        r[0]=last;r[1]+=n;r[2]+=n;r[3]-=n;
        p=sub_psr(p,r[3]+1,1);left-=4*n;
        if(!r[3])*pc+=16;
        b->logical+=n;b->ramwrites+=n;loads+=n;rom+=n;
        break;
    }
    case 0x03834018: // String comparison with optional translation table.
        while(left>=10){
            unsigned nr=0;
            u32 a,bv;
            if(!search_byte(b,r[0],&nr,&a) || !search_byte(b,r[2],&nr,&bv))break;
            if(r[14] && (!search_byte(b,r[14]+a,&nr,&a) ||
                         !search_byte(b,r[14]+bv,&nr,&bv)))break;
            r[0]++;r[2]++;r[3]=a;r[4]=bv;loads+=r[14]?4:2;rom+=nr;
            if(a!=bv){p=sub_psr(p,a,bv);left-=8;*pc=0x03834040;break;}
            p=sub_psr(p,a,0);left-=10;
            if(!a){*pc=0x03834040;break;}
        }
        break;
    case 0x03867e34: // Message token, ending at a slash, control or colon.
        while(left>=6){
            u32 a=r[8],v;unsigned nr=0;
            if(a==47 || a<=31){
                p=sub_psr(p,a,a==47?47:31);left-=3;*pc=0x03867e94;break;
            }
            if(!search_byte(b,r[3],&nr,&v))break;
            p=sub_psr(p,a,58);r[8]=v;r[3]++;loads++;rom+=nr;left-=6;
            if(a==58){*pc=0x03867e4c;break;}
        }
        break;
    case 0x03867e60: // Scan a word, retaining the first failing CMP flags.
        while(left>=9 && !(r[3]&3)){
            unsigned nr=0;volatile u32 *v=search_ptr(b,r[3],&nr);
            if(!v)break;
            u32 a=*v;
            r[3]+=4;r[8]=a&255;loads++;rom+=nr;left-=9;
            p=sub_psr(p,a,0x20000000);
            if(p&CBIT)p=sub_psr(p,a&0xffffff,0x200000);
            if(p&CBIT)p=sub_psr(p,a&0xffff,0x2000);
            if(p&CBIT)p=sub_psr(p,a&255,32);
            if(!(p&CBIT)){*pc=0x03867e84;break;}
        }
        break;
    case 0x03829a84: // OS string length with DEL and control terminators.
        while(left>=5){
            unsigned nr=0;u32 a;
            if(!search_byte(b,r[1]+r[3],&nr,&a))break;
            loads++;rom+=nr;left-=5;r[0]=a;
            p=sub_psr(p,a,a==127?127:r[4]);
            if(a==127 || a<=r[4]){*pc=0x03829a98;break;}
            r[3]++;
        }
        break;
    }
    b->romreads+=rom;b->ramreads+=loads-rom;b->logical+=loads-rom;
    *psr=p;
    return slots-left;
}

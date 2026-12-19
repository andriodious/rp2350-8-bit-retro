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
    case 0x03830be8:{ // Save LR, compare a vector against the ROM default and return.
        if(left<6 || b->learning || b->poll_phase)break;
        volatile u32 *sp=line_ram(b,r[13]-4,4);
        volatile u32 *entry=line_ram(b,r[12]+80+(r[1]<<2),4);
        if(!sp || !entry)break;
        unsigned off=(unsigned)(sp-b->ram)*4;
        if(b->code_pages[off>>12] || off-b->reg[0]<81920 || off-b->reg[3]<256)break;
        *sp=r[14];r[9]=*entry;r[14]=0x03830b14;
        p=sub_psr(p,r[9],r[14]);*pc=*sp&PCMASK;
        b->logical++;b->ramwrites++;loads+=2;left-=6;
        break;
    }
    case 0x03871b10: // Walk event masks until a match or the return.
        while(left>=10 && r[1]!=r[2]){
            volatile u32 *a=line_ram(b,r[1],4);
            if(!a)break;
            u32 offset=*a;
            volatile u32 *ptr=line_ram(b,offset+r[12],4);
            if(!ptr)break;
            volatile u32 *field=line_ram(b,*ptr+12,4);
            if(!field)break;
            u32 mask=*field,value=mask&r[0];
            if(value){
                mask&=~NBIT;
                volatile u32 *event=line_ram(b,mask,4);
                if(!event)break;
                r[4]=value=*event;loads++;
            }
            r[14]=offset;r[1]+=4;r[3]=mask;
            p=(p&0x3fffffff)|nz(value);loads+=3;left-=10;
            if(value){*pc+=40;break;}
        }
        break;
    case 0x0380e5a4: // Compare two indirect words and return.
        if(left>=4){
            volatile u32 *a=line_ram(b,r[0],4),*d=line_ram(b,r[1],4);
            if(!a || !d)break;
            r[0]=*a;r[1]=*d;p=sub_psr(p,r[0],r[1]);
            loads+=2;left-=4;*pc=r[14]&PCMASK;
        }
        break;
    case 0x038c2620: // SUBS, LDRCS, TEQCS, BHI over 44-byte records.
        while(left>=4){
            u32 count=r[10],flags=sub_psr(p,count,44);
            if(count>=44){
                unsigned nr=0;
                volatile u32 *v=search_ptr(b,r[11],&nr);
                if(!v)break;
                r[14]=ror(*v,8*(r[11]&3));r[11]+=44;loads++;rom+=nr;
                flags=(flags&0x3fffffffu)|nz(r[1]^r[14]);
            }
            r[10]=count-44;p=flags;left-=4;
            if(count<44 || (p&ZBIT)){*pc+=16;break;}
        }
        break;
    case 0x03808018: // Compare the cursor, read a relative link, compare the limit.
        while(left>=6){
            if(r[12]==r[2]){
                p=sub_psr(p,r[12],r[2]);left-=2;*pc+=44;break;
            }
            unsigned nr=0;u32 a=r[12]+r[1];
            volatile u32 *v=search_ptr(b,a,&nr);
            if(!v)break;
            r[4]=ror(*v,8*(a&3));loads++;rom+=nr;
            r[12]+=r[4];p=sub_psr(p,r[12],r[10]);left-=6;
            if((int32_t)r[12]>=(int32_t)r[10]){*pc+=24;break;}
        }
        break;
    case 0x03829aac: // Post-indexed byte walk with DEL or R14 terminator.
        while(left>=5){
            unsigned nr=0;u32 a;
            if(!search_byte(b,r[1],&nr,&a))break;
            r[1]++;r[0]=a;loads++;rom+=nr;left-=5;
            p=sub_psr(p,a,a==127?127:r[14]);
            if(a==127 || a<=r[14]){*pc+=20;break;}
            r[3]++;
        }
        break;
    case 0x03807c78: // Relative record scan across a decode-line boundary.
        while(left>=7){
            volatile u32 *v=line_ram(b,r[2],4);
            if(!v)break;
            u32 step=*v;
            if(!step){
                r[11]=0;p=sub_psr(p,0,0);loads++;left-=3;*pc=0x03807cc8;break;
            }
            u32 next=r[2]+step;
            v=line_ram(b,next+4,4);
            if(!v)break;
            u32 key=*v;
            r[11]=step;r[2]=next;r[10]=key-r[3];p=sub_psr(p,key,r[3]);
            loads+=2;left-=7;
            if(key>=r[3]){*pc=0x03807c94;break;}
        }
        break;
    case 0x03829ae0:{ // Copy through terminator, with ordered overlapping accesses.
        unsigned n=left/6;
        if(!n || b->learning || b->poll_phase)break;
        volatile u32 *dest=line_ram(b,r[1]&~3u,n+(r[1]&3));
        if(!dest)break;
        unsigned off=(unsigned)(dest-b->ram)*4+(r[1]&3);
        if((off&4095)+n>4096 || b->code_pages[off>>12] ||
           off+n-1-b->reg[0]<81920+n-1 || off+n-1-b->reg[3]<256+n-1)break;
        volatile uint8_t *to=(volatile uint8_t*)b->ram+off;
        for(unsigned j=0;j<n;j++){
            u32 ch;
            if(!search_byte(b,r[2],&rom,&ch))break;
            u32 limit=ch==127?127:r[4];
            p=sub_psr(p,ch,limit);
            r[14]=ch>limit?ch:0;
            to[j]=r[14];r[1]++;r[2]++;loads++;b->logical++;b->ramwrites++;left-=6;
            if(!r[14]){*pc=0x03829af8;break;}
        }
        break;
    }
    case 0x03807fd4: // Walk relative links until null or above the unsigned bound.
        while(left>=8){
            volatile u32 *v=line_ram(b,r[1]+r[11],4);
            if(!v)break;
            u32 link=*v;
            loads++;
            if(!link){
                r[10]=0;p=sub_psr(p,0,0);left-=3;*pc=0x03807ff4;break;
            }
            u32 next=r[11]+link;
            r[10]=next;p=sub_psr(p,next,r[2]);left-=8;
            if(next>r[2]){*pc=0x03807ff4;break;}
            r[4]=r[11];r[11]=next;
        }
        break;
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

// Keep less frequent paths compact in executable SRAM.
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
#define SMALL_RUN __attribute__((noinline,optimize("Os")))
#else
#define SMALL_RUN __attribute__((noinline))
#endif
// A byte-indexed column of five masked words. Verify the entire sequence
// in a single translation page and watch the physical bytes for alias writes.
// The caller always has a normal instruction fallback at the next PC.
static bool column_decode(Bus *b,volatile u32 *v,unsigned off){
    static const u32 head[]={0xe4d5a001,0xe35a00fa,0xaa000046,0xe35e0000,0x0a000025,
        0xe0844106,0xe08c828a,0xe088a18a,0xe92d00c0,0xe5936030};
    static const u32 tail[]={0xe3a0e001,0xe8bd00c0,0xe0444106,0xe2866001,0xe155000b,0xdaffffd1};
    if((off&4095)>4096-COLUMN_BYTES)return false;
    for(unsigned i=0;i<10;i++)if(v[i]!=head[i])return false;
    for(unsigned i=0;i<5;i++){
        volatile u32 *g=v+10+6*i;
        if(g[0]!=0xe8ba4080 || g[1]!=0xe5948000+320*i || g[2]!=0xe008800e ||
           g[3]!=0xe0077006 || g[4]!=0xe1877008 || g[5]!=0xe5847000+320*i)return false;
    }
    for(unsigned i=0;i<6;i++)if(v[40+i]!=tail[i])return false;
    b->code_pages[off>>12]|=2;
    b->column_end=off+COLUMN_BYTES;
    return true;
}

static __attribute__((noinline)) volatile u32 *checked_write_span(Bus *b,u32 addr,unsigned bytes){
    if(addr>=0x02000000 || (addr&3) || ((addr^(addr+bytes-1))>>b->shift))return NULL;
    unsigned sh=b->shift;
    int pp=b->map[addr>>sh];
    if(pp<0 || (b->perms[pp] && (b->perms[pp]>=2 || !(b->control&4096))))return NULL;
    unsigned off=(((unsigned)pp<<sh)|(addr&((1u<<sh)-1)))&(RAM_SIZE-1);
    if(off<b->column_end && off+bytes>b->column_end-COLUMN_BYTES)return NULL;
    return b->ram+(off>>2);
}

// An unrestricted translation is valid for one 32 KiB MEMC page.
static inline volatile u32 *write_span(Bus *b,u32 addr,unsigned bytes){
    if(addr>=0x02000000 || (addr&3))return NULL;
    volatile u32 *page=b->direct_page[addr>>15];
    if(!page)return checked_write_span(b,addr,bytes);
    unsigned offset=addr&32767;
    if(bytes>32768-offset)return NULL;
    volatile u32 *dst=page+(offset>>2);
    unsigned off=(unsigned)(dst-b->ram)*4;
    if(off<b->column_end && off+bytes>b->column_end-COLUMN_BYTES)return NULL;
    return dst;
}

// Only for contiguous, word-aligned stores already checked by
// write_span. Preserve per-word writes while learning a polling trace.
// Cursor and screen edges use bus_put, including partial row overlaps.
static inline bool prepare_words(Bus *b,volatile u32 *dst,unsigned bytes){
    unsigned off=(unsigned)(dst-b->ram)*4;
    if(b->learning || !b->live || (off<b->reg[3]+256 && off+bytes>b->reg[3]))return false;
    if(off<b->reg[0]+81920 && off+bytes>b->reg[0]){
        unsigned delta=off-b->reg[0];
        if(delta>81920-bytes || delta%320>320-bytes)return false;
        unsigned y=delta/320;
        b->dirty[y/32]|=1u<<(y&31);
    }
    b->poll_phase=0;
    code_write(b,off,bytes);
    return true;
}

static unsigned geometry_window(Arm *,Bus *);
static inline bool dma_overlap(Bus *,volatile u32 *,unsigned);
// Cross only event-free service boundaries. Stop before any store
// touching audio DMA, unsupported alignment or a protection change.
// Preserve the actual push/pop and ordered loads even when data aliases.
static __attribute__((noinline)) unsigned column_run(Arm *c,u32 *status,u32 *pc,unsigned phase,unsigned slots){
    Bus *b=active;u32 *r=c->r,p=*status;
    u32 start=*pc-4*phase;
    unsigned extra=geometry_window(c,b);
    slots+=extra;
    unsigned left=slots;
    while(left){
        if(!phase && left>=3){
            u32 a=r[5];
            volatile u32 *src=indexed_read(b,a);
            if(!src)break;
            u32 index=((volatile uint8_t*)src)[a&3];
            r[10]=index;r[5]=a+1;b->logical++;b->ramreads++;
            p=arithmetic_flags(p,index,~250u,index-250,index>=250);
            left-=3;phase=3;
            if(index>=250){phase=74;break;}
        }
        if(phase==3 && left>=2){
            p=(p&0x0fffffffu)|nz(r[14])|CBIT;
            left-=2;phase=r[14]?5:43;
        }
        if(phase==5 && left>=5){
            u32 sp=r[13]-8,a=r[3]+48;
            volatile u32 *stack=write_span(b,sp,8),*mask=indexed_read(b,a);
            if(!stack || !mask || (a&3) || (extra && dma_overlap(b,stack,8)))break;
            r[4]+=r[6]<<2;r[8]=r[12]+(r[10]<<5);r[10]=r[8]+(r[10]<<3);
            if(prepare_words(b,stack,8)){stack[0]=r[6];stack[1]=r[7];}
            else{bus_put(c,sp,r[6],stack,false);bus_put(c,sp+4,r[7],stack+1,false);}
            r[13]=sp;r[6]=*mask;
            b->logical+=3;b->ramwrites+=2;b->ramreads++;
            phase=10;left-=5;
        }
        if(phase>=10 && phase<40 && (phase-10)%6==0 && left>=6){
            unsigned n=(40-phase)/6;
            if(n>left/6)n=left/6;
            u32 from=r[10],to=r[4]+320*((phase-10)/6);
            volatile u32 *src=indexed_read(b,from),*dst=write_span(b,to,320*(n-1)+4);
            if(!src || !dst || (from&3) || (extra && dma_overlap(b,dst,320*(n-1)+4)) || ((from^(from+n*8-1))>>b->shift))break;
            // Consecutive masked scan lines in either display buffer. The
            // checked page cannot contain code, cursor or learning data.
            unsigned off=(unsigned)(dst-b->ram)*4,delta=off-b->reg[0];
            unsigned end=off+320*(n-1)+4;
            bool visible=delta<=81920-320*(n-1)-4;
            bool safe=b->live && !b->learning &&
                (visible || end<=b->reg[0] || off>=b->reg[0]+81920) &&
                ((off^(end-1))<4096) && !b->code_pages[off>>12] &&
                (off>=b->reg[3]+256 || end<=b->reg[3]);
            if(safe){
                unsigned y=delta/320;
                b->poll_phase=0;
                for(unsigned j=0;j<n;j++,y++){
                    r[7]=src[2*j];r[14]=src[2*j+1];
                    r[8]=dst[80*j]&r[14];r[7]=(r[7]&r[6])|r[8];
                    dst[80*j]=r[7];
                    if(visible)b->dirty[y>>5]|=1u<<(y&31);
                }
                r[10]+=8*n;b->logical+=4*n;b->ramreads+=3*n;b->ramwrites+=n;
                phase+=6*n;left-=6*n;
            }else for(unsigned j=0;j<n;j++){
                if(to+320*j==start+4*(phase+6))goto finish;
                r[7]=src[2*j];r[14]=src[2*j+1];r[10]+=8;
                r[8]=dst[80*j]&r[14];r[7]=(r[7]&r[6])|r[8];
                bus_put(c,to+320*j,r[7],dst+80*j,false);
                b->logical+=4;b->ramreads+=3;b->ramwrites++;
                phase+=6;left-=6;
            }
        }
        if(phase==40 && left>=3){
            u32 sp=r[13];
            volatile u32 *stack=indexed_read(b,sp);
            if(!stack || (sp&3) || (sp&4095)>4088)break;
            r[14]=1;r[6]=stack[0];r[7]=stack[1];r[13]=sp+8;
            r[4]-=r[6]<<2;b->logical+=2;b->ramreads+=2;
            left-=3;phase=43;
        }
        if(phase!=43 || left<3)break;
        r[6]++;
        p=sub_psr(p,r[5],r[11]);
        left-=3;phase=46;
        if((int32_t)r[5]>(int32_t)r[11])break;
        phase=0;
    }
finish:
    *pc=start+4*phase;*status=p;
    return slots-left;
}

// Repeated STMDA r3!,{r5-r12}. Bound the burst to one page and ten
// stores (at most two display rows). Never overwrite executing code.
static unsigned fill_run(Bus *b,u32 *r,volatile u32 *ins,unsigned slots){
    // Block transfers ignore the low address bits on the bus, but
    // writeback must preserve them in the guest base register.
    u32 last=r[3]&~3u;
    if(last>=0x02000000 || b->learning)return 0;
    unsigned n=((last&4095)+4)/32;
    unsigned code=(unsigned)(ins-b->ram)*4;
    unsigned avail=(4096-(code&4095))/4;
    if(n>avail)n=avail;
    if(n>slots)n=slots;
    if(n>10)n=10;
    unsigned count=1;
    while(count<n && ins[count]==0xe8231fe0)count++;
    if(n<2 || count<2)return 0;
    unsigned size=count*32;
    volatile u32 *v=write_span(b,last+4-size,size);
    if(!v)return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(off<code+count*4 && off+size>code)return 0;
    code_write(b,off,size);
    unsigned lo=off-b->reg[0],hi=lo+size-4;
    if(lo<81920 || hi<81920){
        unsigned y=(lo<81920?lo:0)/320,z=(hi<81920?hi:81919)/320;
        b->dirty[y>>5]|=1u<<(y&31);b->dirty[z>>5]|=1u<<(z&31);
    }
    if(off<b->reg[3]+256 && off+size>b->reg[3])b->cursor_dirty=1;
    for(unsigned j=0;j<count;j++,v+=8){
        for(unsigned i=0;i<8;i++)v[i]=r[5+i];
    }
    r[3]-=size;b->logical+=size/4;b->ramwrites+=size/4;
    return count;
}

// Unsigned shift/subtract division used to set up fixed-point slopes.
// Consume only matching groups. The branch displacement comes from the
// guest and the last compare supplies V even when the shift supplies NZC.
static __attribute__((noinline)) unsigned slope_run(volatile u32 *v,u32 *r,u32 *status,u32 *pc,unsigned slots){
    unsigned used=0,here=*pc,avail=(4096-(here&4095))/4;
    if(slots>avail)slots=avail;
    u32 p=*status,x=r[6],y=r[7],bit=r[8],sum=r[12];
    while(slots-used>=4 && v[0]==0xe1570006 && v[1]==0x31a07087 &&
          v[2]==0x31a08088 && (v[3]>>24)==0x2a){
        p=sub_psr(p,y,x);used+=4;
        if(y>=x){here=(here+20+(v[3]<<2))&PCMASK;goto done;}
        y<<=1;bit<<=1;here+=16;v+=4;
    }
    while(slots-used>=6 && v[0]==0xe1560007 && v[1]==0x20466007 &&
          v[2]==0x208cc008 && v[3]==0xe1b080a8 && v[4]==0x11a070a7 &&
          (v[5]>>24)==0x0a){
        p=sub_psr(p,x,y);
        if(x>=y){x-=y;sum+=bit;}
        p=(p&0x1fffffff)|nz(bit>>1)|((bit&1)<<29);
        bit>>=1;used+=6;
        if(!bit){here=(here+28+(v[5]<<2))&PCMASK;goto done;}
        y>>=1;here+=24;v+=6;
    }
done:
    *pc=here;*status=p;r[6]=x;r[7]=y;r[8]=bit;r[12]=sum;
    return used;
}

static __attribute__((noinline)) unsigned copy_run(Arm *c,u32 *status,u32 *pc,volatile u32 *v,unsigned slots){
    // CMP, MOVMI, LDRBPL, STRB, ADD, ADD, CMP, BNE. Preserve forward
    // overlapping copies and stop before any store into the loop itself.
    unsigned here=*pc,used=0;u32 *r=c->r;
    if(slots>=8 && (here&4095)<=4096-32 &&
       v[1]==0x43a0e000 && v[2]==0x55dce000 && v[3]==0xe7cbe000 &&
       v[4]==0xe28cc001 && v[5]==0xe2800001 && v[6]==0xe1500009 && v[7]==0x1afffff7){
        Bus *b=active;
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
            *status=sub_psr(*status,r[0],r[9]);
            *pc=here+(r[0]==r[9]?32:0);
        }
    }
    return used;
}

// Native block for a signed fixed-point edge. Verify writable instructions
// before use and translate the two PC-relative loads as user reads. The
// compare at the end supersedes all flags from the intervening shift.
static inline bool edge_valid(volatile u32 *v){
    return !(v[1]!=0xe3a04d05 || v[2]!=0x42644000 || v[3]!=0x426aa000 ||
       v[4]!=0x53a07008 || v[5]!=0x43e07007 ||
       (v[6]>>12)!=0x551f5 || (v[7]>>12)!=0x451f5 || v[8]!=0xe0855181 ||
       (v[9]>>12)!=0xe51f6 || v[10]!=0xe0866401 || v[11]!=0xe0866301 ||
       v[12]!=0xe3500000 || (v[13]>>24)!=0xba || v[14]!=0xe3520000 ||
       (v[15]>>24)!=0xba || v[16]!=0xe3500d05 || (v[17]>>24)!=0xaa ||
       v[18]!=0xe3520d05 || (v[19]>>24)!=0xaa || v[20]!=0xe1b00500 ||
       v[21]!=0xe35a0000 || (v[22]>>24)!=0x0a);
}
static inline unsigned edge_body(Arm *c,volatile u32 *v,u32 *status,u32 *pc){
    u32 *r=c->r,here=*pc;
    u32 dy=r[3]-r[1],neg=dy>>31,i=6+neg;
    u32 a=here+8+4*i-(v[i]&4095),b=here+44-(v[9]&4095);
    volatile u32 *table=indexed_read(active,a),*base=indexed_read(active,b);
    if(!table || !base || ((a|b)&3))return 0;
    r[4]=neg?-320u:320u;
    r[5]=*table+(r[1]<<3);
    r[6]=*base+320*r[1];
    r[7]=neg?-8u:8u;
    r[10]=neg?0u-dy:dy;
    r[0]<<=10;
    active->logical+=2;active->ramreads+=2;
    *status=sub_psr(*status,r[10],0u);
    *pc=r[10]?here+92:(here+96+(v[22]<<2))&PCMASK;
    return 23;
}

static __attribute__((noinline)) unsigned edge_run(Arm *c,volatile u32 *v,u32 *status,u32 *pc,unsigned slots){
    unsigned here=*pc,limit=(4096-(here&4095))/4;
    if(slots>limit)slots=limit;
    u32 *r=c->r;
    if(slots<23 || (*status&3) || r[0]>=320 || r[2]>=320 ||
       !edge_valid(v))return 0;
    return edge_body(c,v,status,pc);
}

// Recognise a fixed-point vertex setup and two unrolled 33-stage divider
// ladders. The physical write barrier covers aliases and bulk stores.
// All control transfers are relative, even when execution resumes mid-run.
static __attribute__((noinline)) bool vertex_decode(Bus *b,volatile u32 *v,unsigned off){
    static const u32 setup[]={
        0xe89d000f,0xe28dd008,0xe28000a0,0xe2811080,0xe28220a0,0xe2833080,
        0xe0426000,0xe3560000,0x03a0c000,0x0a000158,0xe1a06506,0xe0517003,
        0x42677000,0xe3a08001,0xe2174102,0x42677000,0xe0245006,0xe3560000,
        0x42666000,0xe3570000,0x03e0c102,0x0a00014a
    };
    for(unsigned i=0;i<22;i++)if(v[i]!=setup[i])return false;
    v+=22;
    for(unsigned i=0;i<33;i++,v+=4)
        if(v[0]!=0xe1570006 || v[1]!=0x31a07087 || v[2]!=0x31a08088 ||
           v[3]!=(0x2a000000|((127-4*i)&0xffffff)))return false;
    if(*v++!=0xe3a0c000)return false;
    for(unsigned i=0;i<33;i++,v+=6)
        if(v[0]!=0xe1560007 || v[1]!=0x20466007 || v[2]!=0x208cc008 ||
           v[3]!=0xe1b080a8 || v[4]!=0x11a070a7 ||
           v[5]!=(0x0a000000|((191-6*i)&0xffffff)))return false;
    b->code_pages[off>>12]|=2;
    b->linked=0;
    b->divide_end=off+DIVIDE_BYTES;
    return true;
}

// Bound speculative work by the caller's budget and the next device
// event. A new keyboard command needs 2048 ticks. Keep the window
// shorter and retain the separate DMA checks for every trace store.
static unsigned geometry_window(Arm *c,Bus *b){
    unsigned extra=b->lookahead;
    if(!extra || extra>1024 || c->pending)return 0;
    while(extra && !texture_window(b,extra))extra>>=1;
    return extra;
}

static __attribute__((noinline)) unsigned vertex_run(Arm *c,volatile u32 *v,u32 *status,u32 *pc,unsigned slots){
    Bus *b=active;
    if(slots<10 || (*status&3) || (*pc&4095)>4096-DIVIDE_BYTES)return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(off+DIVIDE_BYTES!=b->divide_end && !vertex_decode(b,v,off))return 0;
    u32 *r=c->r,sp=r[13];
    if((sp&3) || (sp&4095)>4080)return 0;
    volatile u32 *src=indexed_read(b,sp);
    if(!src)return 0;
    r[0]=src[0]+160;r[1]=src[1]+128;r[2]=src[2]+160;r[3]=src[3]+128;
    r[13]+=8;b->logical+=4;b->ramreads+=4;
    u32 x=r[6]=r[2]-r[0];
    *status=sub_psr(*status,x,0u);
    if(!x){r[12]=0;*pc+=DIVIDE_BYTES+8;return 10;}
    if(slots<22){*pc+=40;return 10;}
    x<<=10;
    u32 y=r[1]-r[3];
    if(y&NBIT)y=0u-y;
    r[4]=y&NBIT;r[5]=r[4]^x;r[8]=1;
    r[6]=(x&NBIT)?0u-x:x;r[7]=y;
    *status=sub_psr(*status,y,0u);
    // With positive signed magnitudes, normalisation cannot wrap. Each
    // shift stage takes four guest instructions, each quotient bit six,
    // and MOV ip,#0 separates the two ladders. Reconstruct the final
    // pre-subtraction value because MOVS preserves the overflow flag
    // from the last CMP, even when the conditional SUB did not run.
    x=r[6];
    if(y && y<NBIT){
        unsigned shifts=0;
        if(x>y){
            shifts=__builtin_clz(y)-__builtin_clz(x);
            shifts+=(y<<shifts)<x;
        }
        unsigned steps=22+1+10*(shifts+1);
        if(steps<=slots){
            u32 quotient=r[6]/y,rem=r[6]-quotient*y;
            u32 final=rem+((quotient&1)?y:0);
            *status=(sub_psr(*status,final,y)&0x1fffffff)|ZBIT|CBIT;
            r[12]=quotient;r[6]=rem;r[8]=0;
            *pc+=DIVIDE_BYTES;
            b->slope_steps+=steps-23;
            return steps;
        }
    }
    if(!y)r[12]=0x7fffffff;
    *pc+=y?88:DIVIDE_BYTES;
    return 22;
}

// Collapse whole iterations only. Reconstruct NZCV at the last comparison
// observable at this service boundary, including V across MOVS.
static __attribute__((noinline)) unsigned divide_run(volatile u32 *v,u32 *r,u32 *status,u32 *pc,unsigned slots,Arm *resume){
    Bus *b=active;
    unsigned off=(unsigned)(v-b->ram)*4,left=b->divide_end-off;
    if(!left || left>DIVIDE_BYTES-88 || (*pc&4095)+left>4096)return 0;
    if(resume)slots+=geometry_window(resume,b);
    u32 x=r[6],y=r[7],bit=r[8],sum=r[12],p=*status;
    unsigned used=0;
    if(left>792){
        if((left-796)%16 || slots<4)return 0;
        unsigned n=(left-796)/16;
        if(n>slots/4)n=slots/4;
        while(n--){
            used+=4;
            if(y>=x){
                p=arithmetic_flags(p,y,~x,y-x,true);
                *pc+=left-796;
                if(slots==used)goto finish;
                sum=0;used++;*pc+=4;left=792;
                break;
            }
            if(!n)p=arithmetic_flags(p,y,~x,y-x,false);
            y<<=1;bit<<=1;*pc+=16;left-=16;
        }
        if(left!=792)goto finish;
    }
    if(left%24)return 0;
    while(slots-used>=6 && left){
        u32 before=x;
        if(x>=y){x-=y;sum+=bit;}
        used+=6;
        if(bit<2 || slots-used<6 || left==24){
            p=sub_psr(p,before,y);
            p=(p&0x1fffffff)|nz(bit>>1)|((bit&1)<<29);
        }
        bit>>=1;
        if(!bit){*pc+=left;break;}
        y>>=1;*pc+=24;left-=24;
    }
finish:
    *status=p;r[6]=x;r[7]=y;r[8]=bit;r[12]=sum;
    return used;
}

// Emit scanline endpoints in guest order. Re-read each group after the
// previous store, since even the next instruction may have been changed.
static __attribute__((noinline)) unsigned raster_run(Arm *c,volatile u32 *v,u32 *status,u32 *pc,unsigned slots){
    if(*status&3)return 0;
    if(v[0]==0xe0868541){
        // Horizontally clipped edge. Each lane writes one pixel offset,
        // advances fixed-point X and clamps the next X to [0, r2].
        unsigned used=0;
        u32 *r=c->r;
        while(slots-used>=10 && (*pc&4095)<=4096-40 && r[2]<NBIT &&
              v[0]==0xe0868541 && v[1]==0xe6858007 && v[2]==0xe25aa001 &&
              v[3]>>24==0x4a && v[4]==0xe090000c && v[5]==0x51a01000 &&
              v[6]==0x43a01000 && v[7]==0xe1510002 && v[8]==0xc1a01002 &&
              v[9]==0xe0866004){
            volatile u32 *dst=write_span(active,r[5],4);
            if(!dst || (dst>=v && dst<v+10))break;
            r[8]=r[6]+(u32)((int32_t)r[1]>>10);
            bus_put(c,r[5],r[8],dst,false);
            active->logical++;active->ramwrites++;
            r[5]+=r[7];
            u32 n=r[10]--;
            if((n-1)&NBIT){
                *status=sub_psr(*status,n,1u);
                *pc=(*pc+20+(v[3]<<2))&PCMASK;
                return used+4;
            }
            r[0]+=r[12];
            u32 x=(r[0]&NBIT)?0:r[0];
            *status=sub_psr(*status,x,r[2]);
            r[1]=x>r[2]?r[2]:x;
            r[6]+=r[4];
            used+=10;*pc+=40;v+=10;
            if(!(*pc&4095))break;
        }
        return used;
    }
    unsigned limit=(4096-(*pc&4095))/4,used=0;
    if(slots>limit)slots=limit;
    u32 *r=c->r;
    while(slots-used>=6 && v[0]==0xe0868540 && v[1]==0xe6858007 &&
          v[2]==0xe25aa001 && v[3]>>24==0x4a &&
          v[4]==0xe080000c && v[5]==0xe0866004){
        volatile u32 *dst=write_span(active,r[5],4);
        if(!dst || (dst>=v && dst<v+6))break;
        r[8]=r[6]+(u32)((int32_t)r[0]>>10);
        bus_put(c,r[5],r[8],dst,false);
        active->logical++;active->ramwrites++;
        r[5]+=r[7];
        u32 n=r[10]--;
        *status=sub_psr(*status,n,1u);
        if((n-1)&NBIT){
            *pc=(*pc+20+(v[3]<<2))&PCMASK;
            return used+4;
        }
        r[0]+=r[12];r[6]+=r[4];
        used+=6;*pc+=24;v+=6;
    }
    return used;
}

// Four aligned loads followed by a signed 2-D cross product. The two
// conditional negations bracketing each MUL cancel modulo 2^32.
static inline volatile u32 *point_span(Bus *b,u32 a,unsigned bytes){
    if((a&3) || (a&4095)>4096-bytes)return NULL;
    return indexed_read(b,a);
}
#include "alu.inc"

// LDMIA edge pair, clamp width, select an aligned fill routine, SUBS
// and MOVPL pc. Only follow user RAM within the event window. Read
// every opcode again after each branch, including across physical aliases.
static __attribute__((noinline)) unsigned span_rows(Arm *c,u32 *r,volatile u32 *v,
                                                    u32 *p,u32 *pc,unsigned slots){
    Bus *b=active;
    if((*p&3) || b->overlay || !b->live)return 0;
    unsigned done=0,budget=slots,rows=0,writes=0;
    slots+=geometry_window(c,b);
    while(slots-done>=8 && (*pc&4095)<=4096-32 &&
          v[0]==0xe8be1800 && v[1]==0xe05cc00b && v[2]==0x43a0c000 &&
          v[3]==0xe089c10c && v[4]==0xe20ba003 && v[5]==0xe79ca58a &&
          v[6]==0xe25dd001 && v[7]==0x51a0f00a){
        volatile u32 *edge=point_span(b,r[14],8);
        if(!edge)break;
        u32 x=edge[0],width=edge[1]-x,row=r[9]+((width&NBIT)?0:width<<2);
        volatile u32 *entry=point_span(b,row+((x&3)<<11),4);
        if(!entry)break;
        r[14]+=8;r[11]=x;r[12]=row;r[10]=*entry;
        rows++;r[13]--;
        done+=8;
        if(r[13]&NBIT){*pc+=32;break;}
        *pc=r[10]&PCMASK;
        if(*pc<0x8000 || done==slots || !(v=indexed_read(b,*pc)))break;
        // Collect consecutive STRB, aligned STR and STMIA low register
        // lists. Fall back before page boundaries or possible code writes.
        unsigned n=0,bytes=0,words=0,packed=0;
        while(n<slots-done && n<8 && (*pc&4095)+4*n<4096){
            u32 op=v[n];
            unsigned list=op&65535,count;
            if(op==0xe4cb0001)count=0;
            else if((x+bytes)&3)break;
            else if(op==0xe48b0004)count=1;
            else if((op>>16)==0xe8ab && list && list<=511 && !(list&(list+1)))
                count=__builtin_ctz(list+1);
            else break;
            packed|=count<<(4*n++);
            bytes+=count?4*count:1;
            words+=count?count:1;
        }
        if(!n)continue;
        unsigned size=(bytes+(x&3)+3)&~3u;
        if(x>=0x02000000 || (x&4095)+bytes>4096)break;
        volatile u32 *page=b->direct_page[x>>15];
        volatile u32 *out=page?page+((x&32767)>>2):write_span(b,x&~3u,size);
        if(!out)break;
        unsigned off=(unsigned)(out-b->ram)*4;
        if((off>>12)==(unsigned)(v-b->ram)/1024 || b->code_pages[off>>12] ||
           (off<b->column_end && off+size>b->column_end-COLUMN_BYTES) ||
           (done+n>budget && dma_overlap(b,out,size)) || !prepare_words(b,out,size))break;
        unsigned pos=x&3;
        for(unsigned i=0;i<n;i++){
            unsigned count=packed&15;packed>>=4;
            if(!count)((volatile uint8_t*)out)[pos++]=r[0];
            else{
                for(unsigned j=0;j<count;j++)out[(pos>>2)+j]=r[j];
                pos+=4*count;
            }
        }
        r[11]+=bytes;
        writes+=words;
        done+=n;*pc+=4*n;v+=n;
        if(!(*pc&4095))break;
    }
    if(rows){
        *p=sub_psr(*p,r[13]+1,1);
        b->logical+=3*rows+writes;b->ramreads+=3*rows;b->ramwrites+=writes;
    }
    return done;
}

// Fold the span setup between the edge walker and the fill jump table.
// Check the complete path before committing registers. This sequence is
// read-only, so aliases are safe and a failed guard can simply restart.
static __attribute__((noinline)) unsigned span_setup(Bus *b,u32 *r,volatile u32 *v,
                                                     u32 *p,u32 *pc,unsigned slots){
    if(slots<4 || (*p&3) || b->overlay || (*pc&4095)>4096-212 ||
       v[1]!=0xe043d002 || v[2]!=0xe35d0000 || v[3]!=0xda000012)return 0;
    volatile u32 *src=point_span(b,r[9],20);
    if(!src)return 0;
    u32 colour=src[0],lo=src[1],hi=src[2],height=hi-lo;
    if((int32_t)height<=0){
        r[0]=colour;r[2]=lo;r[3]=hi;r[4]=src[3];r[5]=src[4];r[13]=height;
        *p=sub_psr(*p,height,0u);
        b->logical+=5;b->ramreads+=5;*pc+=92;
        return 4;
    }
    static const u32 body[]={
        0xe085e182,0xe59f90b4,0xe8be1800,0xe05cc00b,0x43a0c000,
        0xe089c10c,0xe20ba003,0xe79ca58a,0xe0800400,0xe0800800,
        0xe1a01000,0xe1a02000,0xe1a03001,0xe1a04000,0xe1a05001,
        0xe1a06000,0xe1a07001,0xe1a08000,0xe1a0f00a
    };
    if(slots<23)return 0;
    for(unsigned i=0;i<19;i++)if(v[4+i]!=body[i])return 0;
    u32 edge=src[4]+(lo<<3);
    volatile u32 *pair=point_span(b,edge,8);
    if(!pair)return 0;
    u32 x=pair[0],end=pair[1],width=end-x,table=v[52];
    u32 row=table+((width&NBIT)?0:width<<2);
    volatile u32 *target=point_span(b,row+((x&3)<<11),4);
    if(!target)return 0;
    *p=sub_psr(*p,end,x);
    colour+=colour<<8;colour+=colour<<16;
    for(unsigned i=0;i<=8;i++)r[i]=colour;
    r[9]=table;r[10]=*target;r[11]=x;r[12]=row;r[13]=height;r[14]=edge+8;
    b->logical+=9;b->ramreads+=9;*pc=r[10]&PCMASK;
    return 23;
}

// Reverse palette expansion and keyed byte copy. Each iteration executes
// six ARM instructions, including the untaken return and conditional store.
// Stop before the return, a mapping boundary or a write to the loop.
static __attribute__((noinline)) unsigned reverse_pixels(Arm *c,volatile u32 *v,
        u32 *p,u32 pc,unsigned slots){
    if(slots<6 || (*p&3) || (pc&4095)>4096-24 ||
       v[1]!=0x41b0f00e || v[5]!=0xeafffff9)return 0;
    bool expand=v[0]==0xe25aa001;
    if(expand){
        if(v[2]!=0xe7dc900a || v[3]!=0xe08b9409 || v[4]!=0xe78c910a)return 0;
    }else if(v[2]!=0xe7d13002 || v[3]!=0xe35300ff || v[4]!=0x17c03002)return 0;
    Bus *b=active;
    u32 *r=c->r;
    unsigned count=r[expand?10:2],n=slots/6;
    if(!count || count>0x80000000u)return 0;
    if(n>count)n=count;
    u32 from=r[expand?12:1]+count-1,to=r[expand?12:0]+((count-1)<<(expand?2:0));
    if(expand && (to&3))return 0;
    unsigned readable=(from&4095)+1,writable=((to&4095)>>(expand?2:0))+1;
    if(n>readable)n=readable;
    if(n>writable)n=writable;
    volatile u32 *in=indexed_read(b,from);
    unsigned low=(to-((n-1)<<(expand?2:0)))&~3u;
    volatile u32 *out=write_span(b,low,(to&~3u)-low+4);
    if(!in || !out || (out<v+6 && out+((to-low)>>2)>=v))return 0;
    volatile uint8_t *src=(volatile uint8_t*)in+(from&3);
    unsigned stores=0;
    u32 value=0;
    for(unsigned i=0;i<n;i++){
        value=src[-(int)i];
        if(expand){
            value=r[11]+(value<<8);
            bus_put(c,to-i*4,value,out+n-1-i,false);
        }else if(value!=255){
            bus_put(c,to-i,value,out+((to-i-low)>>2),true);
        }else continue;
        stores++;
    }
    b->logical+=n+stores;b->ramreads+=n;b->ramwrites+=stores;
    r[expand?9:3]=value;r[expand?10:2]=count-n;
    *p=expand?arithmetic_flags(*p,count-n+1,~1u,count-n,true):
              arithmetic_flags(*p,value,~255u,value-255,value>=255);
    return n*6;
}

// Translate the three-vertex perspective loop as one native operation.
// Consume whole triples only, preserving intermediate MUL results and
// the final SUBS flags. Recheck the code once per run. Stores cannot
// touch the code and the next iteration reloads all aliased inputs.
static SMALL_RUN unsigned project_three(Arm *c,volatile u32 *v,
        u32 *p,u32 *pc,unsigned slots){
    static const u32 code[]={
        0xe8bc01ff,0xe3c1103f,0xe79a1241,0xe0090190,0xe1a008c9,0xe0090192,0xe1a028c9,
        0xe25bb001,0x4a000011,0xe3c4403f,0xe79a4244,0xe0090493,0xe1a038c9,0xe0090495,
        0xe1a058c9,0xe25bb001,0x4a00000b,0xe3c7703f,0xe79a7247,0xe0090796,0xe1a068c9,
        0xe0090798,0xe1a088c9,0xe8ae016d,0xe25bb001,0x5affffe5
    };
    enum { OPS=sizeof code/sizeof *code };
    u32 *r=c->r;
    if((*p&3) || (*pc&4095)>4096-sizeof code || r[11]<2 || (r[11]&NBIT))return 0;
    // A projected triple may cross a service point only if the event
    // window permits it and its output cannot change pending audio.
    unsigned boundary=slots;
    slots+=geometry_window(c,active);
    if(slots<OPS)return 0;
    for(unsigned i=1;i<OPS;i++)if(v[i]!=code[i])return 0;
    Bus *b=active;
    unsigned used=0;
    while(slots-used>=OPS && r[11]>=2){
        volatile u32 *src=point_span(b,r[12],36),*out=write_span(b,r[14],24);
        if(!src || !out || (out<v+OPS && out+6>v) ||
           (used+OPS>boundary && dma_overlap(b,out,24)))break;
        u32 a[9],last=0;
        for(unsigned j=0;j<9;j++)a[j]=src[j];
        for(unsigned j=0;j<9;j+=3){
            volatile u32 *scale=point_span(b,r[10]+((a[j+1]&~63u)>>4),4);
            if(!scale)return used;
            a[j+1]=*scale;
            a[j]=(u32)((int32_t)(a[j]*a[j+1])>>17);
            last=a[j+2]*a[j+1];
            a[j+2]=(u32)((int32_t)last>>17);
        }
        for(unsigned j=0;j<9;j++)r[j]=a[j];
        r[9]=last;r[12]+=36;
        if(prepare_words(b,out,24)){
            for(unsigned j=0;j<6;j++)out[j]=a[3*(j/2)+2*(j&1)];
        }else{
            for(unsigned j=0;j<6;j++)bus_put(c,r[14]+4*j,a[3*(j/2)+2*(j&1)],out+j,false);
        }
        r[14]+=24;r[11]-=3;
        *p=arithmetic_flags(*p,r[11]+1,~1u,r[11],r[11]!=~0u);
        b->logical+=18;b->ramreads+=12;b->ramwrites+=6;
        used+=OPS;
        if(r[11]&NBIT){*pc+=sizeof code;break;}
    }
    return used;
}

// Link an in-place six-word motion update to the next object when the
// complete path stays on one code page. Only the common non-expiring
// path is fused. Check every store against the code through physical RAM.
static SMALL_RUN unsigned motion_run(Arm *c,volatile u32 *v,
                                                    u32 *p,u32 *pc,unsigned slots){
    static const u32 body[]={
        0xe8935f00,0xe04bb34b,0xe04cc34c,0xe04ee34e,0xe088800b,0xe089900c,
        0xe09aa00e,0x43a0a000,0x426ee000,0xe8835f00,0xe3570010,0xa1a01005,
        0xabfff7d9,0xe1a00006,0xeaffffd1
    };
    static const u32 head[]={
        0xe5902008,0xe3520001,0x1affff55,0xe5906004,0xe5903020,0xe590400c,
        0xe3540014,0xba000009
    };
    static const u32 middle[]={
        0xe3540004,0xe5907010,0xb2877001,0x02877003,0xc2877002,0xe5807010,
        0xe3570010,0xaa00000e,0xe3540002,0x13540004,0x092d0001,0x0a00000a,0xe2803014
    };
    u32 *r=c->r;
    if((*p&3) || (*pc&4095)<124 || (*pc&4095)>4096-60 ||
       (int32_t)r[7]>=16)return 0;
    unsigned boundary=slots;
    slots+=geometry_window(c,active);
    if(slots<15)return 0;
    for(unsigned i=1;i<15;i++)if(v[i]!=body[i])return 0;
    volatile u32 *start=v-31;
    Bus *b=active;
    unsigned used=0;
    for(;;){
        u32 addr=r[3];
        volatile u32 *dst;
        if(!used){
            dst=write_span(b,addr,24);
            if(!dst || (dst<v+15 && dst+6>start) || (boundary<15 && dma_overlap(b,dst,24)))return 0;
        }else{
            volatile u32 *obj=write_span(b,r[0],44);
            if(!obj || (obj<v+15 && obj+11>start) || obj[2]!=1 ||
               (used+36>boundary && dma_overlap(b,obj+4,28)))break;
            u32 kind=obj[3];
            if((int32_t)kind>=20 || kind==2 || kind==4)break;
            u32 age=obj[4]+((int32_t)kind<4?1:2);
            if((int32_t)age>=16)break;
            r[2]=1;r[4]=kind;r[6]=obj[1];r[7]=age;
            bus_put(c,r[0]+16,age,obj+4,false);
            b->ramreads+=5;b->ramwrites++;b->logical+=6;
            addr=r[3]=r[0]+20;dst=obj+5;
            used+=21;
        }
        for(unsigned i=0;i<3;i++){
            u32 velocity=dst[3+i];
            velocity-=(u32)((int32_t)velocity>>6);
            u32 pos=dst[i]+velocity;
            if(i==2 && (pos&NBIT)){pos=0;velocity=0u-velocity;}
            r[8+i]=pos;r[i==2?14:11+i]=velocity;
        }
        if(prepare_words(b,dst,24)){
            for(unsigned i=0;i<6;i++)dst[i]=r[i==5?14:8+i];
        }else{
            for(unsigned i=0;i<6;i++)bus_put(c,addr+4*i,r[i==5?14:8+i],dst+i,false);
        }
        b->ramreads+=6;b->ramwrites+=6;b->logical+=12;
        *p=arithmetic_flags(*p,r[7],~16u,r[7]-16,r[7]>=16);
        r[0]=r[6];used+=15;
        if(slots-used<36)break;
        if(used==15){
            for(unsigned i=0;i<8;i++)if(start[i]!=head[i])goto done;
            for(unsigned i=0;i<13;i++)if(start[18+i]!=middle[i])goto done;
        }
    }
done:
    *pc-=124;
    b->motion_steps+=used;
    return used;
}

#include "rotation.inc"
// Continue an accepted rotation through perspective scaling and packet output.

static SMALL_RUN unsigned project_packet(Arm*c,volatile u32 *v,
        u32 *p,u32 *pc,unsigned slots){
    static const u32 code[]={
        0xe59b0000,0xe3500010,0xe1a0000e,0xd2891801,0xc2891a0e,0xe3c9603f,
        0xe3560c02,0xb3a06c02,0xe59f7054,0xe7977246,0xe0080897,0xe00a0a97,
        0xe1a088c8,0xe1a0a8ca,0xe28880a0,0xe28aa080,0xe3a02003,0xe59b901c,
        0xe3590000,0xd3a09001,0xe3590004,0xc3a09001,0xe1a07917,0xe8ae0d84,
        0xe1a02000
    };
    enum {COUNT=sizeof code/4, TOTAL=ROTATION_OPS+COUNT};
    Bus*b=active;
    if((*pc&4095)<4*ROTATION_OPS || (*pc&4095)>4096-sizeof code)return 0;
    if(TOTAL>slots && (TOTAL-slots>b->lookahead || !texture_window(b,TOTAL-slots)))return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(off+sizeof code!=b->packet_end){
        for(unsigned i=0;i<COUNT;i++)if(v[i]!=code[i])return 0;
        b->code_pages[off>>12]|=2;
        b->packet_end=off+sizeof code;
    }
    u32 *r=c->r;
    volatile u32 *obj=point_span(b,r[11],32),*base=point_span(b,*pc+0x7c,4);
    if(!obj || !base)return 0;
    u32 depth=r[9]&~63u;
    if((int32_t)depth<512)depth=512;
    volatile u32 *scale=point_span(b,*base+(depth>>4),4);
    volatile u32 *dst=write_span(b,r[14],20);
    if(!scale || !dst || (dst<v+COUNT && dst+5>v-ROTATION_OPS) ||
       (TOTAL>slots && dma_overlap(b,dst,20)))return 0;
    u32 factor=*scale,shift=obj[7],kind=obj[0];
    if((int32_t)shift<=0)shift=1;
    *p=sub_psr(*p,shift,4);
    if(shift>4)shift=1;
    r[0]=r[14];r[1]=r[9]+((int32_t)kind<=16?65536:57344);
    r[6]=depth;r[7]=factor<<shift;r[9]=shift;
    r[8]=160u+(u32)((int32_t)(factor*r[8])>>17);
    r[10]=128u+(u32)((int32_t)(factor*r[10])>>17);
    u32 packet[]={3,r[7],r[8],r[10],r[11]};
    if(prepare_words(b,dst,20)){
        for(unsigned i=0;i<5;i++)dst[i]=packet[i];
    }else for(unsigned i=0;i<5;i++)bus_put(c,r[14]+4*i,packet[i],dst+i,false);
    r[2]=r[0];r[14]+=20;
    b->logical+=9;b->ramreads+=4;b->ramwrites+=5;
    *pc+=sizeof code;
    return COUNT;
}



// Three signed coordinate deltas, two fixed-point rotations and two
// clip planes. Each MI negate pair brackets a non-flag-setting MUL,
// so the pair cancels modulo 2^32. Preserve each intermediate shift.
// Only enter for the complete instruction pattern, never a guest PC.
static __attribute__((noinline)) unsigned clip_xyz(Arm *c,volatile u32 *v,
        u32 *p,u32 *pc,unsigned slots){
    enum { N=ROTATION_OPS, FIRST_EXIT=56, REJECT_OFFSET=0x18c };
    Bus *b=active;
    if((*p&3) || (*pc&4095)>4096-sizeof rotation_ops || c->pending)return 0;
    if(slots<N && (N-slots>b->lookahead || !texture_window(b,N-slots)))return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(b->rotation_end!=off+sizeof rotation_ops){
        for(unsigned i=0;i<N;i++)if(v[i]!=rotation_ops[i])return 0;
        b->code_pages[off>>12]|=2;
        b->rotation_end=off+sizeof rotation_ops;
    }
    // The two PC-relative LDRs reference adjacent table pointers.
    // Cache only the code identity. The data and mappings may change.
    u32 *r=c->r;
    volatile u32 *src=point_span(b,r[1],12);
    volatile u32 *tables=point_span(b,*pc+0x1e8,8);
    if(!src || !tables)return 0;
    u32 a=src[0],y=src[1],z=src[2];
    u32 dx=r[4]-a,dy=r[5]-y,dz=r[6]-z;
    const u32 bound=0x30000000u;
    if(dx+bound>2*bound || dy+bound>2*bound || dz+bound>2*bound)return 0;
    volatile u32 *first=point_span(b,tables[0],8);
    volatile u32 *second=point_span(b,tables[1],8);
    if(!first || !second)return 0;
    // All reads have now passed translation and alignment checks.
    // The first rotation shifts the depth contributions separately.
    u32 x=(u32)((int32_t)dx>>14),t=(u32)((int32_t)dy>>14);
    u32 u=first[0],w=first[1];
    u32 h=(u32)((int32_t)(x*u)>>7)-(u32)((int32_t)(t*w)>>7);
    u32 depth=(u32)((int32_t)(x*w)>>10)+(u32)((int32_t)(t*u)>>10);
    // The second rotation preserves the final products even on rejection.
    u32 k=(u32)((int32_t)dz>>14);
    u32 m=second[0],n=second[1];
    u32 product=k*n;
    u32 d=(u32)((int32_t)(depth*m)>>7)-(u32)((int32_t)product>>7);
    u32 limit=d+4096,mag=h&NBIT?0u-h:h;
    r[0]=m;r[1]=n;r[3]=product;r[4]=dx;r[5]=depth;
    r[8]=h;r[9]=d;r[10]=dz;r[12]=limit;
    b->logical+=9;b->ramreads+=9;
    unsigned used=FIRST_EXIT;
    if((int32_t)limit>=(int32_t)mag){
        r[3]=k*m;
        u32 height=(u32)((int32_t)(depth*n)>>7)+(u32)((int32_t)r[3]>>7);
        r[10]=height;
        mag=height&NBIT?0u-height:height;
        used=N;
    }
    r[2]=mag;
    *p=sub_psr(*p,limit,mag);
    if((int32_t)limit<(int32_t)mag)*pc+=REJECT_OFFSET;
    else{
        *pc+=sizeof rotation_ops;
        used+=project_packet(c,v+N,p,pc,slots);
    }
    return used;
}

// Rejected objects pop the origin, follow the link and push the same
// origin with a new link. Only chain through a verified user RAM page.
static SMALL_RUN unsigned clip_chain(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    Bus *b=active;
    u32 *r=c->r,here=*pc;
    unsigned used=clip_xyz(c,v,p,pc,slots);
    if(!used || *pc!=here+396 || (here&4095)<24 || (here&4095)>4096-408)return used;
    if(v[99]!=0xe8bd0870 || v[100]!=0xe59bb004 || v[101]!=0xeaffff93 ||
       v[-6]!=0xe59b2008 || v[-5]!=0xe3520001 || v[-4]!=0x18bd8000 ||
       v[-3]!=0xe92d0870 || v[-2]!=0xe28bb00c || v[-1]!=0xe28b1008)return used;
    unsigned original=b->lookahead,limit=slots+geometry_window(c,b);
    volatile u32 *stack=point_span(b,r[13],16);
    if(!stack || write_span(b,r[13],16)!=stack || (stack<v+102 && stack+4>v-6) ||
       dma_overlap(b,stack,16))return used;
    while(used+9<=limit){
        volatile u32 *link=point_span(b,stack[3]+4,4);
        if(!link)break;
        u32 obj=*link;
        volatile u32 *type=point_span(b,obj+8,4);
        if(!type || *type!=1 || !prepare_words(b,stack,16))break;
        r[4]=stack[0];r[5]=stack[1];r[6]=stack[2];
        stack[3]=obj;
        r[11]=obj+12;r[1]=obj+20;r[2]=1;
        *p=sub_psr(*p,1,1);*pc=here;
        b->logical+=10;b->ramreads+=6;b->ramwrites+=4;
        used+=9;
        unsigned left=slots>used?slots-used:0;
        b->lookahead=limit-used-left;
        used+=clip_xyz(c,v,p,pc,left);
        if(*pc!=here+396)break;
    }
    b->lookahead=original;
    return used;
}

// Select the sprite scale, fetch two colour indices and clamp the size.
static SMALL_RUN unsigned sprite_scale(Arm *c,volatile u32 *v,
        u32 *p,u32 *pc,unsigned slots){
    static const u32 prefix[]={0xe89b0060,0xe3550010,0xba00000b};
    static const u32 body[]={
        0xe3550000,0xb1a02102,0xd28f70fc,0x01a020c2,0xc28f7f41,0xc1a02082,
        0xe3550003,0xa1a02182,0xa28f7f46,0xe3550005,0xa28f70fc,0xe2555005,
        0x43a05000,0xe1a02552,0xe7d70006,0xe2866001,0xe7d71006,0xe51f9058,
        0xe1b0a4c2,0x43a0a000,0xe35a000f,0xca000007
    };
    enum { N=3+sizeof body/4 };
    Bus*b=active;
    if((*p&3)||c->pending||(*pc&4095)>4096-60-sizeof body)return 0;
    if(slots<N && (N-slots>b->lookahead || !texture_window(b,N-slots)))return 0;

    u32*r=c->r;
    volatile u32 *obj=point_span(b,r[11],8);
    if(!obj || (int32_t)obj[0]>=16)return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(off+148!=b->scale_end){
        for(unsigned i=0;i<3;i++)if(v[i]!=prefix[i])return 0;
        for(unsigned i=0;i<N-3;i++)if(v[15+i]!=body[i])return 0;
        b->code_pages[off>>12]|=2;
        b->scale_end=off+148;
    }
    int32_t kind=(int32_t)obj[0];
    u32 index=obj[1],x=r[2];
    u32 table=*pc+(kind<=0?0x148:kind<3?0x158:kind<5?0x17c:0x168);
    if(kind<0)x<<=2;
    else if(kind==0)x=(u32)((int32_t)x>>1);
    else x<<=1;
    if(kind>=3)x<<=3;
    u32 shift=(u32)kind-5;
    if(shift&NBIT)shift=0;
    unsigned bits=shift&255;
    x=(u32)((int32_t)x>>(bits>31?31:bits));
    u32 addr=table+index;
    volatile u32 *lo=indexed_read(b,addr),*hi=indexed_read(b,addr+1);
    if(!lo||!hi)return 0;
    r[0]=(*lo>>((addr&3)*8))&255;
    r[1]=(*hi>>(((addr+1)&3)*8))&255;
    r[2]=x;r[5]=shift;r[6]=index+1;r[7]=table;r[9]=v[12];
    r[10]=(x&NBIT)?0:x>>9;
    *p=sub_psr(*p,r[10],15);
    *pc+=r[10]>15?0xb4:0x94;
    b->logical+=5;b->ramreads+=5;
    return N;
}

// Continue the validated winding test. A rejected face can jump directly
// back to the list walker. Visible triangles and quads share a draw call.
static __attribute__((noinline)) unsigned face_tail(Arm*c,volatile u32*v,
        u32*p,u32*pc,unsigned slots,u32 start,bool ahead){
    static const u32 reject[]={0xe08cc109,0xe24cc008,0xe25bb001,0x5affffdc};
    static const u32 tri[]={0xca00001d,0xe49ce004,0xe92d1c00,0xe8aa003f,
        0xe88a0003,0xe1a00009,0xe28f1e1d,0xe7d1100e,0xeb0017bb};
    static const u32 quad[]={0xe8bc4040,0xe89600c0,0xe92d1c00,0xe8aa00ff,
        0xe88a0003,0xe1a00009,0xe28f1f62,0xe7d1100e,0xeb0017a9};
    u32*r=c->r;
    if((start&4095)>4096-184 || c->pending)return 0;
    Bus*b=active;
    if(*p&NBIT){
        if(slots<20 || *pc!=start+124)return 0;
        for(unsigned i=0;i<4;i++)if(v[31+i]!=reject[i])return 0;
        r[12]+=(r[9]<<2)-8;
        *p=sub_psr(*p,r[11],1);r[11]--;
        *pc=(r[11]&NBIT)?start+140:start;
        return 4;
    }
    unsigned n=r[9];
    if((n!=3 && n!=4) || slots<27 || b->learning ||
        v[16]!=0xe3590004 || v[17]!=0x0a000011)return 0;
    bool four=n==4;
    const u32 *path=four?quad:tri;
    for(unsigned i=0;i<9;i++)if(v[(four?36:18)+i]!=path[i])return 0;
    volatile u32 *list=point_span(b,r[12],four?8:4);
    if(!list)return 0;
    volatile u32 *last=four?point_span(b,list[0],8):NULL;
    if(four&&!last)return 0;
    u32 index=list[four],addr=start+0x238+index;
    volatile u32 *colour=indexed_read(b,addr);
    volatile u32 *stack=write_span(b,r[13]-12,12),*out=write_span(b,r[10],8*(n+1));
    if(!colour || !stack || !out ||
        (ahead && (dma_overlap(b,stack,12) || dma_overlap(b,out,8*(n+1)))) ||
        (stack<v+45 && stack+3>v) ||
        (out<v+45 && out+2*n+2>v))return 0;
    if(four){r[6]=last[0];r[7]=last[1];}
    r[12]+=four?8:4;r[13]-=12;
    if(prepare_words(b,stack,12)){
        stack[0]=r[10];stack[1]=r[11];stack[2]=r[12];
    }else for(unsigned i=0;i<3;i++)bus_put(c,r[13]+4*i,r[10+i],stack+i,false);
    unsigned words=2*n+2;
    if(prepare_words(b,out,4*words)){
        for(unsigned i=0;i<2*n;i++)out[i]=r[i];
        out[2*n]=r[0];out[2*n+1]=r[1];
    }else for(unsigned i=0;i<words;i++)
        bus_put(c,r[10]+4*i,r[i%(2*n)],out+i,false);
    r[10]+=n*8;r[0]=n;r[1]=(*colour>>((addr&3)*8))&255;
    *p=sub_psr(*p,n,4);
    r[14]=(start+(four?180:108))|*p;
    *pc=start+0x5f5c;
    b->ramreads+=four?5:2;b->ramwrites+=words+3;b->logical+=words+(four?8:5);
    return 11;
}

// A mesh stream alternates STMIA r12!,{r9-r11} with three parallel
// ADD/SUB instructions. Recheck each triple in the current guest page.
// No flags change. Never speculate across writes to code or sound data.
static __attribute__((noinline)) unsigned vector_stream(Arm *c,volatile u32 *v,
        u32 psr,u32 *pc,unsigned slots){
    Bus *b=active;
    if((psr&3) || b->learning || b->overlay || !b->live)return 0;
    unsigned limit=(4096-(*pc&4095))/4,budget=slots;
    slots+=geometry_window(c,b);
    if(limit>slots)limit=slots;
    u32 *r=c->r;
    // The output advances by exactly 12 bytes. A non-code, non-display
    // page with no audio overlap can be reused for successive triples.
    unsigned n=0,stores=0,room=0;
    volatile u32 *next=NULL;
    while(n<limit){
        u32 op=v[n];
        if(op==0xe8ac0e00){
            if(!room){
                next=write_span(b,r[12],12);
                if(!next || (next<v+limit && next+3>v) ||
                   (n>=budget && dma_overlap(b,next,12)) || !prepare_words(b,next,12))break;
                unsigned off=(unsigned)(next-b->ram)*4;
                unsigned bytes=4096-(off&4095);
                room=1;
                if(bytes>=24 && !b->code_pages[off>>12] &&
                   (off+bytes<=b->reg[0] || off>=b->reg[0]+81920) &&
                   (off+bytes<=b->reg[3] || off>=b->reg[3]+256) &&
                   !dma_overlap(b,next,bytes))room=bytes/12;
            }
            next[0]=r[9];next[1]=r[10];next[2]=r[11];
            next+=3;room--;
            r[12]+=12;stores+=3;n++;continue;
        }
        unsigned src=op&15,shift=(op>>7)&31;
        u32 kind=op&0xfffff070;
        if(n+3>limit || src>6 || (kind!=0xe0899000 && kind!=0xe0499000 &&
           kind!=0xe0899040 && kind!=0xe0499040) || ((op&64) && !shift) ||
           v[n+1]!=op+0x11001 || v[n+2]!=op+0x22002)break;
        for(unsigned j=0;j<3;j++){
            u32 value=r[src+j];
            value=(op&64)?(u32)((int32_t)value>>shift):value<<shift;
            r[9+j]+=(op&(1u<<23))?value:0u-value;
        }
        n+=3;
    }
    b->ramwrites+=stores;b->logical+=stores;
    *pc+=4*n;
    return n;
}

// ADDS / ADDPLS / BMI followed by two signed clip tests and up to
// three conditional byte stores. A pattern miss commits only ADDS.
// A store translation miss resumes after the two comparisons.
static SMALL_RUN unsigned plot_point(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    u32 *r=c->r,src=v[0]&15,here=*pc;
    u32 dx=(u32)((int32_t)r[src]>>2);
    r[10]=r[3]+dx;*p=add_psr(*p,r[3],dx);*pc+=4;
    if((*p&3) || slots<8 || (here&4095)>4096-40 ||
       v[1]!=0x5094b140u+src+1 || v[2]<0x4a000004 || v[2]>0x4a000006)return 1;
    unsigned n=v[2]-0x4a000004+8;
    if(n>slots || v[3]!=0xe35a0f4f || v[4]!=0xb35b00fe || v[5]!=0xb087a00a ||
       v[6]!=0xb08aa30b || v[7]!=0xb7eae40b || (n>=9 && v[8]!=0xb5cae001) ||
       (n==10 && v[9]!=0xb5cae140))return 1;
    if(!(*p&NBIT)){
        u32 dy=(u32)((int32_t)r[src+1]>>2);
        r[11]=r[4]+dy;*p=add_psr(*p,r[4],dy);
    }
    if(*p&NBIT){*pc=here+4*n;return 3;}
    *p=sub_psr(*p,r[10],316);
    if(r[10]<316){
        *p=sub_psr(*p,r[11],254);
        if(r[11]<254){
            Bus *b=active;
            u32 x=r[7]+r[10]+320*r[11],base=x&~3u;
            unsigned bytes=((x&3)+(n==10?320:n-8)+4)&~3u;
            volatile u32 *out=write_span(b,base,bytes);
            if(!out || (out<v+n && out+bytes/4>v)){
                *pc=here+20;return 5;
            }
            r[10]=x;
            bus_put(c,x,r[14],out,true);
            if(n>=9)bus_put(c,x+1,r[14],out+(((x&3)+1)>>2),true);
            if(n==10)bus_put(c,x+320,r[14],out+80,true);
            b->logical+=n-7;b->ramwrites+=n-7;
        }
    }
    *pc=here+4*n;return n;
}

// Two rotations and perspective projection. MI negates both the
// operand and the low product, so the two negations cancel modulo 2^32.
// Shift each product separately to retain the guest's rounding.
static SMALL_RUN unsigned rotate_point(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    static const u32 code[]={
        0xe89c0018,0xe1b05000,0x42655000,0xe0050593,0x42655000,
        0xe1b0c001,0x426cc000,0xe00c0c94,0x426cc000,0xe1a053c5,
        0xe05563cc,0xe1b05000,0x42655000,0xe0050594,0x42655000,
        0xe1b0c001,0x426cc000,0xe00c0c93,0x426cc000,0xe1a05545,
        0xe085154c,0xe51fc068,0xe89c0018,0xe1b05001,0x42655000,
        0xe0050593,0x42655000,0xe1b0c002,0x426cc000,0xe00c0c94,
        0x426cc000,0xe1a053c5,0xe05573cc,0xe1b05001,0x42655000,
        0xe0050594,0x42655000,0xe1b0c002,0x426cc000,0xe00c0c93,
        0x426cc000,0xe1a053c5,0xe08583cc,0xe51f50bc,0xe3c7003f,
        0xe7955240,0xe0000596,0xe1a008c0,0xe0020598,0xe1a028c2,
    };
    enum { N=sizeof code/4 };
    Bus *b=active;
    u32 *r=c->r;
    if((*p&3) || (*pc&4095)<12 || (*pc&4095)>4096-sizeof code ||
       (slots<N && N-slots>geometry_window(c,b)))return 0;
    // The literals at -3 and -2 and all translated operands stay live.
    // Only the verified instruction words are reusable across calls.
    _Static_assert(sizeof code==POINT_BYTES,"point projection length");
    unsigned off=(unsigned)(v-b->ram)*4;
    if(b->point_end!=off+sizeof code){
        for(unsigned i=1;i<N;i++)if(v[i]!=code[i])return 0;
        b->code_pages[off>>12]|=2;
        b->point_end=off+sizeof code;
    }
    volatile u32 *a=point_span(b,r[12],8),*d=point_span(b,v[-3],8);
    if(!a || !d)return 0;
    u32 x=r[0],y=r[1],z=r[2],u=a[0],w=a[1],m=d[0],n=d[1];
    u32 horizontal=(u32)((int32_t)(x*u)>>7)-(u32)((int32_t)(y*w)>>7);
    u32 depth=(u32)((int32_t)(x*w)>>10)+(u32)((int32_t)(y*u)>>10);
    u32 lhs=(u32)((int32_t)(depth*m)>>7),rhs=(u32)((int32_t)(z*n)>>7);
    u32 distance=lhs-rhs,product=z*m;
    u32 height=(u32)((int32_t)(depth*n)>>7)+(u32)((int32_t)product>>7);
    volatile u32 *table=point_span(b,v[-2]+((distance&~63u)>>4),4);

    // Last SUBS supplies C and V. The final unshifted MOVS sets N,Z.
    *p=(sub_psr(*p,lhs,rhs)&0x3fffffffu)|(z&NBIT)|(z?0:ZBIT);
    r[1]=depth;
    r[3]=m;r[4]=n;r[6]=horizontal;r[7]=distance;r[8]=height;r[12]=product;
    if(!table){
        // Retire through BIC only. The following LDR must still run via
        // the normal decoder for non-RAM addresses and address exceptions.
        r[0]=distance&~63u;r[5]=v[-2];
        b->logical+=6;b->ramreads+=6;*pc+=45*4;
        return 45;
    }
    u32 scale=*table;
    r[5]=scale;
    r[0]=(u32)((int32_t)(horizontal*scale)>>17);
    r[2]=(u32)((int32_t)(height*scale)>>17);
    b->logical+=7;b->ramreads+=7;*pc+=sizeof code;
    return N;
}

// Update position, velocity and three wrapped angles in two ordered
// six-word blocks. Keep the negative-Z exit on the regular decoder.
static SMALL_RUN unsigned spin_step(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    static const u32 code[]={
        0xe89e003f,0xe59e6030,0xe3560004,0xb2455802,0xa2455701,
        0xe3560008,0xa2455701,0xe0800003,0xe0811004,0xe0922005,
        0x4a00002f,0xe0433343,0xe0444344,0xe0455345,0xe8ae003f,
        0xe89e0fc0,0xe0966009,0x42866602,0xe3560602,0xc2466602,
        0xe097700a,0x42877602,0xe3570602,0xc2477602,0xe098800b,
        0x42888602,0xe3580602,0xc2488602,0xe0499449,0xe04aa44a,
        0xe04bb44b,0xe88e0fc0,0xe24ee018,
    };
    enum { N=sizeof code/4 };
    Bus *b=active;
    u32 *r=c->r,addr=r[14];
    if((*p&3) || (*pc&4095)>4096-sizeof code || (addr&4095)>4096-52 ||
       (slots<N && N-slots>geometry_window(c,b)))return 0;
    for(unsigned i=1;i<N;i++)if(v[i]!=code[i])return 0;
    volatile u32 *a=write_span(b,addr,48);
    if(!a || (a<v+N && a+12>v) || (slots<N && dma_overlap(b,a,48)))return 0;
    int32_t type=(int32_t)a[12];
    u32 dz=a[5]-(type<4?0x20000:type<8?0x40000:0x80000);
    u32 z=a[2]+dz;
    if(z&NBIT)return 0;
    for(unsigned j=0;j<3;j++){
        u32 d=j==2?dz:a[j+3],w=a[j+9],angle=a[j+6]+w;
        if(angle&NBIT)angle+=0x200000;
        if(j==2)*p=sub_psr(*p,angle,0x200000);
        if((int32_t)angle>0x200000)angle-=0x200000;
        r[j]=a[j]+d;r[j+3]=d-((int32_t)d>>6);
        r[j+6]=angle;r[j+9]=w-((int32_t)w>>8);
    }
    if(prepare_words(b,a,48)){
        for(unsigned j=0;j<12;j++)a[j]=r[j];
    }else for(unsigned j=0;j<12;j++)bus_put(c,addr+4*j,r[j],a+j,false);
    b->ramreads+=13;b->ramwrites+=12;b->logical+=25;
    *pc+=sizeof code;return N;
}

// Fixed-point rotation with an object-dependent clipping extent. The two
// matrices and object field are read afresh, even on a verified code hit.
static SMALL_RUN unsigned extent_clip(Arm*c,volatile u32*v,u32*p,u32*pc,unsigned slots){
    static const u32 tail[]={
        0xe59bc030,0xe1a0c14c,0xe089c50c,0xe28ccb01,0xe3580000,0xa1a02008,
        0xb2682000,0xe15c0002,0xba000016,0xe1b02005,0x42622000,0xe0020291,
        0x42622000,0xe1b0374a,0x42633000,0xe0030390,0x42633000,0xe1a023c2,
        0xe082a3c3,0xe35a0000,0xa1a0200a,0xb26a2000,0xe15c0002,0xba000007
    };
    enum { N=33+sizeof tail/4 };
    Bus*b=active;
    if((*p&3) || (*pc&4095)>4096-N*4 || (slots<N && N-slots>geometry_window(c,b)))return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(b->extent_end!=off+4*N){
        for(unsigned i=0;i<33;i++)if(v[i]!=(i==21?0xe59fc6d4:rotation_ops[i+17]))return 0;
        for(unsigned i=33;i<N;i++)if(v[i]!=tail[i-33])return 0;
        b->code_pages[off>>12]|=2;
        b->extent_end=off+4*N;
    }
    u32*r=c->r;
    volatile u32 *ptr=point_span(b,*pc+0x730,4),*a=point_span(b,r[12],8);
    volatile u32 *extent=point_span(b,r[11]+48,4);
    if(!ptr || !a || !extent)return 0;
    volatile u32 *d=point_span(b,*ptr,8);
    if(!d)return 0;
    u32 x=(int32_t)r[4]>>14,y=(int32_t)r[5]>>14,z=(int32_t)r[10]>>14;
    u32 u=a[0],w=a[1],m=d[0],n=d[1];
    u32 h=(u32)((int32_t)(x*u)>>7)-(u32)((int32_t)(y*w)>>7);
    u32 depth=(u32)((int32_t)(x*w)>>10)+(u32)((int32_t)(y*u)>>10);
    u32 product=z*n,dist=(u32)((int32_t)(depth*m)>>7)-(u32)((int32_t)product>>7);
    u32 limit=dist+((*extent>>2)<<10)+1024;
    u32 mag=h&NBIT?0u-h:h;
    unsigned used=42;
    if((int32_t)limit>=(int32_t)mag){
        product=z*m;
        u32 height=(u32)((int32_t)(depth*n)>>7)+(u32)((int32_t)product>>7);
        r[10]=height;mag=height&NBIT?0u-height:height;
        used=N;
    }
    r[0]=m;r[1]=n;r[2]=mag;r[3]=product;r[5]=depth;r[8]=h;r[9]=dist;r[12]=limit;
    *p=sub_psr(*p,limit,mag);
    *pc+=(int32_t)limit<(int32_t)mag?0x104:N*4;
    b->logical+=6;b->ramreads+=6;
    return used;
}

// LDMIA, stack save and BL around the projection kernel. The store is
// observable. Refuse code overlap and read all operands in guest order.
static SMALL_RUN unsigned point_call(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    Bus *b=active;
    u32 *r=c->r,here=*pc,target=here-0xa40cu;
    if((*p&3) || slots<4 || (here&4095)>4096-24 || target<0x800c ||
       target>=0x02000000 || (target&4095)<12 || (target&4095)>4096-208 ||
       v[1]!=0xe92d0c20 || v[2]!=0xebffd6f9)return 0;
    volatile u32 *fn=indexed_read(b,target),*in=point_span(b,r[10],16);
    volatile u32 *sp=write_span(b,r[13]-12,12);
    if(!fn || !in || !sp || fn[0]!=0xe51fc014 || fn[1]!=0xe89c0018)return 0;
    if((sp>=v && sp<v+6) || (sp<v && v-sp<3) ||
       (sp>=fn && sp<fn+52) || (sp<fn && fn-sp<3))return 0;
    if(!prepare_words(b,sp,12))return 0;
    r[0]=in[0];r[1]=in[1];r[2]=in[2];r[5]=in[3];r[10]+=16;
    r[13]-=12;sp[0]=r[5];sp[1]=r[10];sp[2]=r[11];
    r[14]=(here+12)|*p;r[12]=fn[-3];*pc=target+4;
    b->logical+=8;b->ramreads+=5;b->ramwrites+=3;
    // Share the event check between rotation and its read-only tail.
    unsigned limit=slots;
    if(limit<58)limit+=geometry_window(c,b);
    if(limit<54)return 4;
    unsigned used=4+rotate_point(c,fn+1,p,pc,limit-4);
    if(used!=54 || limit<58 || fn[51]!=0xe1a0f00e || v[3]!=0xe8bd0c20 ||
       v[4]!=0xe3570902 || v[5]!=0xba000006)return used;
    r[5]=sp[0];r[10]=sp[1];r[11]=sp[2];r[13]+=12;
    b->logical+=3;b->ramreads+=3;
    *p=sub_psr(*p,r[7],32768);
    *pc=here+((int32_t)r[7]<32768?52:24);
    return 58;
}

// Translate an object offset, rotate about two axes and clip against
// both signed extents. The first rejection leaves Z unrotated in r2.
static SMALL_RUN unsigned offset_clip(Arm*c,volatile u32*v,u32*p,u32*pc,unsigned slots){
#if defined(__ARM_ARCH_8M_MAIN__)
    __attribute__((section(".flashdata.offset_ops")))
#endif
    static const u32 offset_ops[]={
        0xe89601c0,0xe0430006,0xe0441007,0xe0452008,0xe51fa22c,
        0xe89a1400,0xe1b06740,0x42666000,0xe006069a,0x42666000,
        0xe1b07741,0x42677000,0xe007079c,0x42677000,0xe1a083c6,
        0xe1b06740,0x42666000,0xe006069c,0x42666000,0xe04803c7,
        0xe1b07741,0x42677000,0xe007079a,0x42677000,0xe1a06546,
        0xe0861547,0xe51fa280,0xe89a1400,0xe1b06001,0x42666000,
        0xe006069a,0x42666000,0xe1b07742,0x42677000,0xe007079c,
        0x42677000,0xe1a083c6,0xe1b06001,0x42666000,0xe006069c,
        0x42666000,0xe05813c7,0xe3500000,0xa1a07000,0xb2607000,
        0xe1510007,0xba00005a,0xe1b07742,0x42677000,0xe007079a,
        0x42677000,0xe1a063c6,0xe08623c7,0xe3520000,0xa1a07002,
        0xb2627000,0xe1510007,0xba00004f,
        0xe51fa304,0xe89a1400,0xe1b06743,0x42666000,0xe006069a,
        0x42666000,0xe1b07744,0x42677000,0xe007079c,0x42677000,
        0xe1a083c6,0xe1b06743,0x42666000,0xe006069c,0x42666000,
        0xe04833c7,0xe1b07744,0x42677000,0xe007079a,0x42677000,
        0xe1a06546,0xe0864547,0xe51fa358,0xe89a1400,0xe1b06004,
        0x42666000,0xe006069a,0x42666000,0xe1b07745,0x42677000,
        0xe007079c,0x42677000,0xe1a083c6,0xe1b06004,0x42666000,
        0xe006069c,0x42666000,0xe05843c7,0xe3530000,0xa1a07003,
        0xb2637000,0xe1540007,0xba000024,0xe1b07745,0x42677000,
        0xe007079a,0x42677000,0xe1a063c6,0xe08653c7,0xe3550000,
        0xa1a07005,0xb2657000,0xe1540007,0xba000019,
    };
    enum { N=sizeof offset_ops/sizeof *offset_ops };
    _Static_assert(N==112,"offset clip length");
    Bus*b=active;
    if((*p&3) || (*pc&4095)<0x214 || (*pc&4095)>4096-sizeof offset_ops ||
       slots<4)return 0;
    unsigned budget=slots;
    if(budget<N)budget+=geometry_window(c,b);
    if(budget<58)return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(b->offset_end!=off+sizeof offset_ops){
        for(unsigned i=0;i<N;i++)if(v[i]!=offset_ops[i])return 0;
        b->code_pages[off>>12]|=2;
        b->offset_end=off+sizeof offset_ops;
    }
    u32*r=c->r;
    volatile u32 *src=point_span(b,r[6],12);
    if(!src)return 0;
    volatile u32 *a=point_span(b,v[-133],8),*d=point_span(b,v[-132],8);
    if(!a || !d)return 0;
    u32 u=a[0],w=a[1],m=d[0],n=d[1];
    u32 dx=r[3]-src[0],dy=r[4]-src[1],z=r[5]-src[2];
    b->logical+=9;b->ramreads+=9;
    unsigned base=0;
    for(;;){
        u32 x=(u32)((int32_t)dx>>14),y=(u32)((int32_t)dy>>14);
        u32 k=(u32)((int32_t)z>>14);
        u32 h=(u32)((int32_t)(x*u)>>7)-(u32)((int32_t)(y*w)>>7);
        u32 t=(u32)((int32_t)(x*w)>>10)+(u32)((int32_t)(y*u)>>10);
        u32 first=(u32)((int32_t)(t*m)>>7);
        u32 depth=first-(u32)((int32_t)(k*n)>>7);
        u32 mag=(h&NBIT)?0u-h:h,product=t*n;
        unsigned used=base?101:47;
        if((int32_t)depth>=(int32_t)mag){
            product=(u32)((int32_t)product>>7);
            z=product+(u32)((int32_t)(k*m)>>7);
            mag=(z&NBIT)?0u-z:z;
            used=base?N:58;
        }
        r[base]=h;r[base+1]=depth;r[base+2]=z;
        r[6]=product;r[7]=mag;r[8]=first;r[10]=m;r[12]=n;
        *p=sub_psr(*p,depth,mag);
        if((int32_t)depth<(int32_t)mag){*pc+=0x228;return used;}
        if(base || budget<N){*pc+=4*used;return used;}
        // The second endpoint shares both matrices. No guest store or
        // device service intervenes. Charge both literal and pair loads.
        base=3;dx=r[3];dy=r[4];z=r[5];
        b->logical+=6;b->ramreads+=6;
    }
}

static __attribute__((noinline)) unsigned graphics_run(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    u32 *r=c->r;
    // One live opcode read per dispatch. No guest writes or service
    // callbacks occur between the tests selecting a handler.
    u32 op=v[0];
    if(op==0xe093a148 || op==0xe093a14a)return plot_point(c,v,p,pc,slots);
    if(op==0xe8ac0e00)return vector_stream(c,v,*p,pc,slots);
    if(op==0xe89b0060)return sprite_scale(c,v,p,pc,slots);
    if(op==0xe8ba0027)return point_call(c,v,p,pc,slots);
    if(op==0xe89601c0)return offset_clip(c,v,p,pc,slots);
    if(op==0xe89c0018)return rotate_point(c,v,p,pc,slots);
    if(op==0xe89e003f)return spin_step(c,v,p,pc,slots);
    if(op==0xe891000e)return clip_chain(c,v,p,pc,slots);
    if(op==0xe8935f00)return motion_run(c,v,p,pc,slots);
    if(op==0xe89c0003){
        if((*pc&4095)<=4088 && v[1]==0xe1b02744){
            unsigned n=extent_clip(c,v,p,pc,slots);
            if(n)return n;
        }
#ifdef HAVE_ALU_JIT
        return alu_load(c,v,p,pc,slots);
#else
        return 0;
#endif
    }
    if(op==0xe25aa001 || op==0xe2522001){
        unsigned n=reverse_pixels(c,v,p,*pc,slots);
        if(n)return n;
        // A single SUBS is also the side exit at a short service slice.
        unsigned reg=op==0xe25aa001?10:2;
        u32 old=r[reg]--;
        *p=sub_psr(*p,old,1u);
        *pc+=4;
        return 1;
    }
    if(op==0xe8bc01ff)return project_three(c,v,p,pc,slots);
    if(op==0xe899003d)return span_setup(active,r,v,p,pc,slots);
    if((*p&3) || (*pc&4095)>4096-64)return 0;
    unsigned budget=slots;
    slots+=geometry_window(c,active);
    if(slots<16)return 0;
    static const u32 body[]={
        0xe8bc0215,0xe8900003,0xe892000c,0xe8940030,0xe0426000,
        0xe0448002,0xe0557003,0x42677000,0xe0070796,0x42677000,
        0xe0536001,0x42666000,0xe0060698,0x42666000,0xe0577006
    };
    Bus *b=active;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(off+64!=b->face_end){
        for(unsigned i=1;i<15;i++)if(v[i]!=body[i])return 0;
        if(v[15]>>24!=0x4a)return 0;
        b->code_pages[off>>12]|=2;
        b->face_end=off+64;
    }
    // A rejected face advances the list without writing RAM. The
    // instruction page remains valid until a visible face or side exit.
    unsigned used=0;
    do{
        volatile u32 *list=point_span(b,r[12],16);
        if(!list)break;
        volatile u32 *a=point_span(b,list[0],8),*d=point_span(b,list[1],8),*e=point_span(b,list[2],8);
        if(!a || !d || !e)break;
        r[0]=a[0];r[1]=a[1];r[2]=d[0];r[3]=d[1];r[4]=e[0];r[5]=e[1];
        r[9]=list[3];r[12]+=16;
        r[8]=r[4]-r[2];
        u32 lhs=(r[2]-r[0])*(r[5]-r[3]),rhs=r[8]*(r[3]-r[1]);
        r[6]=rhs;r[7]=lhs-rhs;
        *p=sub_psr(*p,lhs,rhs);
        u32 start=*pc;
        *pc=(r[7]&NBIT)?(*pc+68+(v[15]<<2))&PCMASK:*pc+64;
        b->logical+=10;b->ramreads+=10;
        unsigned tail=face_tail(c,v,p,pc,slots-used,start,used+27>budget);
        used+=16+tail;
        if(*pc!=start || tail!=4)break;
    }while(slots-used>=16);
    return used;
}

// Link native templates for the in-bounds path only. Validate all taken
// branches in a single mapped page. Never execute guest bytes as host code.
static __attribute__((noinline)) bool link_edges(volatile u32 *v){
    static const u32 bounds[]={0xe8990050,0xe1510004,0xb1a04001,0xe1530004,
        0xb1a04003,0xe1510006,0xc1a06001,0xe1530006,0xc1a06003,0xe8890050};
    if(v[0]!=0xe3550000 || v[1]!=0xb26cc000 || v[2]!=0xe35100ff ||
       v[3]>>24!=0xca || v[4]!=0xe3510000 || v[5]>>24!=0xba ||
       v[6]!=0xe35300ff || v[7]>>24!=0xca || v[8]!=0xe3530000 ||
       v[9]>>24!=0xba)return false;
    for(unsigned i=0;i<10;i++)if(v[10+i]!=bounds[i])return false;
    if(v[20]!=0xe053a001 || !edge_valid(v+20))return false;
    if(v[42]!=0x0a00008a)return false;
    v+=43;
    for(unsigned i=0;i<8;i++,v+=6)
        if(v[0]!=0xe0868540 || v[1]!=0xe6858007 || v[2]!=0xe25aa001 ||
           v[3]!=0x4a000086-6*i || v[4]!=0xe080000c || v[5]!=0xe0866004)return false;
    return *v==0xeaffffce && v[91]==0xe25ee001 && v[92]==0x5afffde6;
}

// Side exits leave architectural state at the next unexecuted instruction.
// Beyond a service boundary, exclude every possible current sound DMA
// word. texture_window also rules out a queued reload and pending IRQs.
static inline bool dma_overlap(Bus *b,volatile u32 *ptr,unsigned bytes){
    if(!(b->control&0x800) || !b->soundend)return false;
    unsigned off=(unsigned)(ptr-b->ram)*4;
    unsigned lo=b->soundbase<b->soundpos?b->soundbase:b->soundpos;
    return off<b->soundend+8 && off+bytes>(lo&~3u);
}

static __attribute__((noinline)) unsigned trace_run(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    Bus *b=active;
    u32 *r=c->r,start=*pc;
    unsigned used=0,boundary=slots;
    slots+=geometry_window(c,b);
    for(;;){
        unsigned n=vertex_run(c,v,p,pc,slots-used);
        used+=n;
        if(!n || used>=slots || (start&4095)>4096-TRACE_BYTES)return used;
        unsigned skip=*pc-start-DIVIDE_BYTES;
        if(skip!=0 && skip!=8){
            // The setup has already validated the ladder. Finish whole
            // stages here, without re-entering the instruction dispatcher.
            if(*pc==start+88 && slots-used>=4){
                unsigned m=divide_run(v+22,r,p,pc,slots-used,NULL);
                b->slope_steps+=m;used+=m;
            }
            return used;
        }
        if((r[1]|r[3])>=256){
            // Both endpoints beyond the same vertical boundary. Verify
            // the two out-of-line targets on every visit, since they lie
            // outside the cached trace's invalidation range.
            bool above=(r[1]&r[3]&NBIT)!=0;
            bool below=(int32_t)r[1]>255 && (int32_t)r[3]>255;
            unsigned cost=(above?8:6)-skip/4;
            if((!above && !below) || slots-used<cost+2 || (start&4095)<552)return used;
            volatile u32 *t=v+DIVIDE_BYTES/4;
            if(!b->linked){
                if(!link_edges(t))return used;
                b->linked=1;
            }
            if(above){
                if(t[3]!=0xcafffe1e || t[5]!=0xbafffe0e ||
                   v[-138]!=0xe3530000 || v[-137]!=0xba00029e)return used;
            }else if(t[3]!=0xcafffe1e || v[-124]!=0xe35300ff ||
                     v[-123]!=0xca000290)return used;
            if(!skip && (r[5]&NBIT))r[12]=0u-r[12];
            used+=cost;
            *pc=start+TRACE_BYTES-8;
            goto next_edge;
        }
        if(slots-used<20-skip/4)return used;
        volatile u32 *tail=v+DIVIDE_BYTES/4;
        if(!b->linked){
            if(!link_edges(tail))return used;
            b->linked=1;
        }
        volatile u32 *dst=write_span(b,r[9],8);
        if(!dst || (used+20>boundary && dma_overlap(b,dst,8)))return used;
        if(!skip && (r[5]&NBIT))r[12]=0u-r[12];
        int32_t lo=dst[0],hi=dst[1],a=r[1],d=r[3];
        if(a<lo)lo=a;
        if(d<lo)lo=d;
        if(a>hi)hi=a;
        r[4]=lo;r[6]=d>hi?d:hi;
        if(prepare_words(b,dst,8)){
            dst[0]=r[4];dst[1]=r[6];
        }else{
            bus_put(c,r[9],r[4],dst,false);
            bus_put(c,r[9]+4,r[6],dst+1,false);
        }
        b->logical+=4;b->ramreads+=2;b->ramwrites+=2;
        *p=sub_psr(*p,(u32)d,(u32)hi);
        *pc=start+DIVIDE_BYTES+80;
        used+=20-skip/4;
        if(!b->linked || slots-used<23 || r[0]>=320 || r[2]>=320)return used;
        if(!edge_body(c,tail+20,p,pc))return used;
        used+=23;
        // Translate a complete in-page edge to a strided native store loop.
        // Keep individual bus writes for display, watched code and DMA.
        unsigned height=r[10],cost=6*height+height/8+4;
        if(height && cost<=slots-used && !b->learning){
            unsigned low=r[5]-(r[7]==8?0:8*height),bytes=height*8+4;
            dst=write_span(b,low,bytes);
            if(dst){
                unsigned off=(unsigned)(dst-b->ram)*4,end=off+bytes;
                if((end<=b->reg[0] || off>=b->reg[0]+81920) &&
                   (end<=b->reg[3] || off>=b->reg[3]+256) &&
                   (end<=b->divide_end-DIVIDE_BYTES || off>=b->divide_end+TRACE_BYTES-DIVIDE_BYTES) &&
                   (used+cost<=boundary || !dma_overlap(b,dst,bytes))){
                    code_write(b,off,bytes);
                    b->poll_phase=0;
                    u32 x=r[0],base=r[6],value;
                    int stride=r[7]==8?2:-2;
                    if(stride<0)dst+=2*height;
                    for(unsigned i=0;;i++){
                        value=base+(u32)((int32_t)x>>10);
                        *dst=value;
                        if(i==height)break;
                        dst+=stride;x+=r[12];base+=r[4];
                    }
                    r[0]=x;r[6]=base;r[8]=value;r[10]=~0u;r[5]+=r[7]*(height+1);
                    *p=arithmetic_flags(*p,0,~1u,~0u,false);
                    b->logical+=height+1;b->ramwrites+=height+1;
                    used+=cost;*pc=start+TRACE_BYTES-8;
                }
            }
        }
        // Eight unrolled scan lines followed by one back branch.
        // A store through a code alias ends the trace before the SUBS.
        unsigned lane=0;
        while(*pc!=start+TRACE_BYTES-8){
            if(slots-used<6)return used;
            dst=write_span(b,r[5],4);
            if(!dst || (used+2>boundary && dma_overlap(b,dst,4)))return used;
            r[8]=r[6]+(u32)((int32_t)r[0]>>10);
            bus_put(c,r[5],r[8],dst,false);
            b->logical++;b->ramwrites++;r[5]+=r[7];
            if(!b->linked){*pc+=8;return used+2;}
            u32 left=r[10]--;
            *p=sub_psr(*p,left,1u);
            if(!left){used+=4;*pc=start+TRACE_BYTES-8;break;}
            r[0]+=r[12];r[6]+=r[4];
            used+=6;*pc+=24;
            if(++lane==8){
                if(used==slots)return used;
                used++;lane=0;*pc-=192;
            }
        }
next_edge:
        if(slots-used<2)return used;
        u32 count=r[14]--;
        *p=sub_psr(*p,count,1u);
        used+=2;
        if(r[14]&NBIT){*pc+=8;return used;}
        *pc=start;
        if(slots-used<10)return used;
    }
}

// Link a verified 16-pixel fetch to STMIA / SUBS / BPL. The three tail
// words share the translation page and are checked on each entry. Stop
// before a write to the code, an audio DMA source or an unmapped page.
static __attribute__((noinline)) unsigned texture_tail(Arm *c,u32 *pc,u32 *psr,unsigned slots){
    Bus *b=active;
    enum { PIXELS=16*INDEX_OPS, BYTES=4*PIXELS };
    unsigned end=b->code_end,here=*pc;
    if(!end || end-b->code_first!=BYTES || (here&4095)<BYTES ||
       (here&4095)>4084 || slots<3 || (*psr&3))return 0;
    volatile u32 *v=b->ram+end/4;
    if(v[0]!=0xe8ae000f || v[1]!=0xe25bb001 || v[2]!=0x5affff4c)return 0;
    unsigned used=0,extra=b->lookahead;
    if(extra && extra<=1024 && texture_window(b,extra))slots+=extra;
    b->lookahead=0;
    u32 *r=c->r;
#ifdef THUMB_INDEX
    // r12, r13 and the validated code range are invariant. Each store
    // below excludes the code and each invocation rereads the table.
    bool native=b->shift==15 && r[13]==15 && !(r[12]&3) &&
                r[12]<=0x02000000-262144 && b->translated_ok;
#endif
    // Each store costs three guest steps, with 176 between stores.
    // Reuse the page translation only if the entire span is safe.
    unsigned words=4*(1+(slots-3)/(PIXELS+3));
    volatile u32 *span=words>4?write_span(b,r[14],words*4):NULL;
    if(span && ((span<v+3 && span+words>v-PIXELS) || dma_overlap(b,span,4*words)))span=NULL;
    // SUBS is the only flag writer. No instruction between stores
    // consumes its flags except BPL, which only needs the sign bit.
    unsigned stores=0;
    for(;;){
        u32 addr=r[14];
        volatile u32 *dst=span?span:write_span(b,addr,16);
        if(span)span+=4;
        else if(!dst || (dst<v+3 && dst+4>v-PIXELS) || dma_overlap(b,dst,16))break;
        if(prepare_words(b,dst,16)){
            for(unsigned j=0;j<4;j++)dst[j]=r[j];
        }else{
            for(unsigned j=0;j<4;j++)bus_put(c,addr+4*j,r[j],dst+j,false);
        }
        stores++;r[14]+=16;r[11]--;
        used+=3;
        if(r[11]&NBIT){*pc=here+12;break;}
        *pc=here-BYTES;
        if(slots==used)break;
        unsigned n;
#ifdef THUMB_INDEX
        if(native && slots-used>=PIXELS &&
           fast_index(r,b,0)){
            b->thumb_steps+=PIXELS;b->ramreads+=32;b->logical+=32;
            n=PIXELS;
        }else
#endif
        {
            n=indexed_run(b,r,b->code_first,slots-used);
        }
        used+=n;b->indexed_steps+=n;*pc+=4*n;
        if(n!=PIXELS || slots-used<3)break;
    }
    if(stores){
        u32 count=r[11]+1;
        *psr=sub_psr(*psr,count,1u);
        b->ramwrites+=4*stores;b->logical+=4*stores;
    }
    b->lookahead=extra;
    return used;
}

// CMP r1,r0 followed by conditional shifts, then a descending quotient
// ladder. Check the executed stages and all of their branch destinations.
static SMALL_RUN unsigned quotient_ladder(Arm *c,volatile u32 *v,u32 *r,
        u32 *p,u32 *pc,unsigned slots){
    u32 x=r[0],y=r[1];
    if(r[2]!=1 || !y || (x|y)&NBIT || (*pc&4095)>4096-1324 ||
       v[1]!=0x31a01081 || v[132]!=0xe3a03000)return 0;
    unsigned shift=0;
    if(x>y){
        shift=__builtin_clz(y)-__builtin_clz(x);
        shift+=(y<<shift)<x;
    }
    unsigned cost=1+10*(shift+1);
    if(cost>slots && cost-slots>geometry_window(c,active))return 0;
    for(unsigned i=0;i<=shift;i++){
        volatile u32 *a=v+4*i,*b=v+133+6*i;
        if(a[0]!=0xe1510000 || a[1]!=0x31a01081 || a[2]!=0x31a02082 ||
           a[3]!=0x2a00007f-4*i || b[0]!=0xe1500001 || b[1]!=0x20400001 ||
           b[2]!=0x20833002 || b[3]!=0xe1b020a2 || b[4]!=0x11a010a1 ||
           b[5]!=0x0a0000bf-6*i)return 0;
    }
    // Recover the last CMP input before the final conditional SUB.
    // MOVS of 1 >> 1 then sets Z and C, preserving CMP overflow.
    u32 q=x/y,rem=x-q*y,last=rem+((q&1)?y:0);
    *p=(sub_psr(*p,last,y)&0x1fffffffu)|ZBIT|CBIT;
    r[0]=rem;r[2]=0;r[3]=q;*pc+=1324;
    return cost;
}

// Normalise and divide a positive magnitude, including the final CMP
// flags preserved by MOVS. A zero divisor or a potentially wrapping
// shift remains on the ordinary instruction path.
static __attribute__((noinline)) unsigned short_divide(volatile u32 *v,u32 *r,u32 *p,u32 pc,unsigned slots){
    u32 x=r[3],y=r[11];
    if((pc&4095)>4096-44 || !y || x>=NBIT || y>=NBIT || r[12]!=1)return 0;
    static const u32 body[]={0xe15b0003,0x31a0b08b,0x31a0c08c,0x3afffffb,
        0xe3a00000,0xe153000b,0x2043300b,0x2080000c,0xe1b0c0ac,0x11a0b0ab,0x1afffff9};
    for(unsigned i=1;i<11;i++)if(v[i]!=body[i])return 0;
    unsigned shifts=0;
    if(x>y){
        shifts=__builtin_clz(y)-__builtin_clz(x);
        shifts+=(y<<shifts)<x;
    }
    unsigned n=11+10*shifts;
    if(n>slots && (n-slots>active->lookahead || !texture_window(active,n-slots)))return 0;
    u32 q=x/y,rem=x-q*y,last=rem+((q&1)?y:0);
    r[0]=q;r[3]=rem;r[12]=0;
    *p=(sub_psr(*p,last,y)&0x1fffffff)|ZBIT|CBIT;
    return n;
}

// Unrolled post-indexed byte stores through r2 using either of two colours.
// Keep stores ordered. Only batch writable RAM with no cursor,
// executable alias, page crossing or overlapping active sound fetch.
static __attribute__((noinline)) unsigned plot_bytes(Arm *c,volatile u32 *v,
        u32 psr,u32 *pc,unsigned slots){
    Bus *b=active;
    if((psr&3) || !b->live || b->learning || b->overlay)return 0;
    u32 *r=c->r,x=r[2];
    unsigned base=x&~4095u;
    volatile u32 *dst=write_span(b,base,4096);
    if(!dst)return 0;
    unsigned off=(unsigned)(dst-b->ram)*4;
    if((b->code_pages[off>>12] && page_live(b,off>>12)) || (off>>12)==(unsigned)(v-b->ram)/1024 ||
       (off<b->reg[3]+256 && off+4096>b->reg[3]))return 0;
    unsigned max=(4096-(*pc&4095))/4;
    // The next 4 KiB may share this translation. Guard both halves
    // against code aliases, cursor updates and pending sound reads.
    unsigned span=4096;
    if(b->shift>12 && (base&((1u<<b->shift)-1))<=(1u<<b->shift)-8192 &&
       (!b->code_pages[(off>>12)+1] || !page_live(b,(off>>12)+1)) && (off>>12)+1!=(unsigned)(v-b->ram)/1024 &&
       !(off<b->reg[3]+256 && off+8192>b->reg[3]) &&
       !(off<b->column_end && off+8192>b->column_end-COLUMN_BYTES))span=8192;
    if(slots<64 && !dma_overlap(b,dst,span))slots+=geometry_window(c,b);
    if(max>slots)max=slots;
    unsigned n=0;
    bool screen=off<b->reg[0]+81920 && off+span>b->reg[0];
    while(n<max && x-base<span){
        u32 op=v[n];
        if((op&0xff7fe000)!=0xe4420000)break;
        unsigned delta=screen?off+(x-base)-b->reg[0]:81920;
        if(delta<81920){
            unsigned y=delta/320;
            b->dirty[y>>5]|=1u<<(y&31);
        }
        ((volatile uint8_t*)dst)[x-base]=r[(op>>12)&1];
        unsigned step=op&4095;
        x+=(op&(1u<<23))?step:0u-step;
        n++;
    }
    if(n){
        b->poll_phase=0;b->ramwrites+=n;b->logical+=n;
        *pc+=4*n;r[2]=x;
    }
    return n;
}

// Ordered-list head selection. All literals are in the same translated
// page. Even if the counter is on a watched page its store is observable.
static SMALL_RUN unsigned choose_head(Arm *c,volatile u32 *v,u32 *p,u32 *pc,unsigned slots){
    static const u32 prefix[]={
        0xe51f3058,0xe3530d12,0xb2833001,0xb50f3064,0xe3510a12,0xda000049,
        0xe3510905,0xda00002e,0xe3510906,0xda000013,0xe51f00ac,0xe1a04000
    };
    u32 here=*pc,*r=c->r;
    Bus *b=active;
    if((*p&3) || slots<12 || (here&4095)<124 || (here&4095)>4096-sizeof prefix)return 0;
    for(unsigned j=1;j<12;j++)if(v[j]!=prefix[j])return 0;
    u32 count=v[-20];
    if((int32_t)count<1152){
        if(write_span(b,here-80,4)!=v-20)return 0;
        bus_put(c,here-80,++count,v-20,false);
        b->logical++;b->ramwrites++;
    }
    r[3]=count;b->logical++;b->ramreads++;
    u32 depth=r[1],threshold=0x12000,offset=320;
    unsigned n=6;
    if((int32_t)depth>0x12000){
        threshold=0x14000;offset=220;n=8;
        if((int32_t)depth>0x14000){
            threshold=0x18000;offset=120;n=10;
            if((int32_t)depth>0x18000){
                r[0]=r[4]=v[-31];b->logical++;b->ramreads++;
                offset=48;n=12;
            }
        }
    }
    *p=sub_psr(*p,depth,threshold);*pc+=offset;
    return n;
}
static SMALL_RUN unsigned sprite_origin(Arm *c,volatile u32 *v,u32 *flags,u32 *addr,unsigned slots){
    u32 *r=c->r,pc=*addr,p=*flags;
    // Fuse only the interior path. The two conditional MOVS pc,lr
    // returns must both be skipped. CMPLE y,#239 supplies final flags.
    if(slots>=10 && !(p&3) && r[2]-17u<283 && r[3]-17u<222 &&
       (pc&4095)<=4096-40 && v[1]==0xa3530010 && v[2]==0xd1b0f00e &&
       v[3]==0xe3520f4b && v[4]==0xd35300ef && v[5]==0xa1b0f00e &&
       v[6]==0xe0822004 && v[7]==0xe0822303 && v[8]==0xe0822403 && v[9]==0xe2422b05){
        p=sub_psr(p,r[3],239);
        r[2]+=r[4]+320*r[3]-5120;
        *flags=p;
        *addr=pc+40;
        if(slots==10 || !(*addr&4095))return 10;
        return 10+plot_bytes(c,v+10,p,addr,slots-10);
    }
    return 0;
}

// Convert a packed coordinate and its basis into the initial texture
// sample and increments. All products wrap before arithmetic shifts.
static SMALL_RUN unsigned basis_setup(Arm*c,volatile u32*v,u32 p,u32 pc,unsigned slots){
    static const u32 ops[]={
        0xe1a0080b,0xe1a00820,0xe1a0882b,0xe2488c02,0xe0000092,
        0xe0010298,0xe1a00340,0xe1a012c1,0xe0060193,0xe0070094,
        0xe08a5107,0xe0855007,0xe0455106,0xe0060093,0xe0080194,
        0xe0894106,0xe0844006,0xe0844108,0xe3a0b013,0xe1a00000
    };
    enum { N=sizeof ops/4 };
    Bus*b=active;
    if((p&3) || (pc&4095)>4096-sizeof ops ||
       (slots<N && N-slots>geometry_window(c,b)))return 0;
    unsigned off=(unsigned)(v-b->ram)*4;
    if(b->basis_end!=off+sizeof ops){
        for(unsigned i=0;i<N;i++)if(v[i]!=ops[i])return 0;
        b->code_pages[off>>12]|=2;
        b->basis_end=off+sizeof ops;
    }
    u32 *r=c->r;
    u32 x=(int32_t)((r[11]&65535)*r[2])>>6;
    u32 y=(int32_t)(((r[11]>>16)-512)*r[2])>>5;
    u32 a=r[3],d=r[4];
    r[0]=x;r[1]=y;r[6]=a*x;r[7]=d*x;r[8]=d*y;
    r[5]=r[10]+5*r[7]-4*(a*y);
    r[4]=r[9]+5*r[6]+4*r[8];
    r[11]=19;
    return N;
}

#undef SMALL_RUN

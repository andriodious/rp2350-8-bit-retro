// Fuse consecutive ARM2 two-level indexed byte reads. The input is code,
// not pixel data: recognise the register allocation and decode the output
// register and packing shift. No dependence on a ROM, title or guest PC.
// A run contains no stores, flag writes or branches. Interrupts are sampled
// by advance() between slices, including when a slice ends partway through a group.
enum { INDEX_OPS=11, INDEX_BYTES=4*INDEX_OPS, INDEX_MAX=32 };


#include "thumb.inc"
static __attribute__((noinline)) bool indexed_decode(Bus *b,volatile u32 *src){
    unsigned off=(unsigned)(src-b->ram)*4, count=0;
    // Never span a MEMC page, even at the smallest configured page size.
    unsigned limit=(4096-(off&4095))/INDEX_BYTES;
    if(limit>INDEX_MAX)limit=INDEX_MAX;
    for(;count<limit;count++,src+=INDEX_OPS){
        // LSR pair, ADD and indexed LDR of a base pointer.
        if(src[0]!=0xe1a08c24 || src[1]!=0xe1a09c25 ||
           src[2]!=0xe0888409 || src[3]!=0xe79ca108)break;
        // Masked LSR pair, ADD, indexed LDRB and two signed increments.
        if(src[4]!=0xe00d8a24 || src[5]!=0xe00d9a25 ||
           src[6]!=0xe0888209 || src[7]!=0xe7da8008 ||
           src[8]!=0xe04442c6 || src[9]!=0xe04552c7)break;
        u32 op=src[10],d=(op>>12)&15,shift=(op>>7)&31;
        if(d>=4)break;
        if(op==(0xe1a00008u|(d<<12)))shift=0;
        else if(!shift||op!=(0xe0800008u|(d<<16)|(d<<12)|(shift<<7)))break;
        b->packing[count].dest=d;b->packing[count].shift=shift;
    }
    if(!count)return false;
#ifdef THUMB_INDEX
    b->translated_ok=translate_index(b,count);
#endif
    b->code_pages[off>>12]|=2;
    b->code_first=off;b->code_end=off+count*INDEX_BYTES;
    return true;
}

static __attribute__((noinline)) volatile u32 *checked_indexed_read(Bus*b,u32 addr){
    unsigned sh=b->shift;
    int pp=b->map[addr>>sh];
    if(pp<0 || (b->perms[pp]>=2 && !(b->control&4096)))return NULL;
    if(sh==15 && !b->perms[pp])
        b->direct_page[addr>>15]=b->ram+((pp&63)<<13);
    unsigned off=((unsigned)pp<<sh)|(addr&((1u<<sh)-1));
    return b->ram+((off&(RAM_SIZE-1))>>2);
}
static inline volatile u32 *indexed_read(Bus*b,u32 addr){
    if(addr>=0x02000000)return NULL;
    volatile u32 *page=b->direct_page[addr>>15];
    if(page)return page+((addr&32767)>>2);
    return checked_indexed_read(b,addr);
}

// At either edge of a service slice, preserve the exact intermediate
// register values. On a translation miss leave the offending instruction
// for normal dispatch, including the usual abort and accounting.
static unsigned indexed_edge(Bus*b,u32 *r,unsigned group,unsigned first,unsigned count){
    // A single entry dispatch followed by fall-through avoids dispatching
    // each individual operation again at either end of a service slice.
    unsigned end=first+count;
    switch(first){
    case 0:r[8]=r[4]>>24; if(end==1)break;
    case 1:r[9]=r[5]>>24; if(end==2)break;
    case 2:r[8]+=r[9]<<8; if(end==3)break;
    case 3:{
        u32 a=r[12]+(r[8]<<2);
        volatile u32 *ptr=indexed_read(b,a);
        if(!ptr)return 3-first;
        r[10]=ror(*ptr,8*(a&3));
        b->ramreads++;b->logical++;if(end==4)break;
    }
    case 4:r[8]=r[13]&(r[4]>>20);if(end==5)break;
    case 5:r[9]=r[13]&(r[5]>>20);if(end==6)break;
    case 6:r[8]+=r[9]<<4;if(end==7)break;
    case 7:{
        u32 a=r[10]+r[8];
        volatile u32 *ptr=indexed_read(b,a);
        if(!ptr)return 7-first;
        r[8]=((volatile uint8_t*)ptr)[a&3];
        b->ramreads++;b->logical++;if(end==8)break;
    }
    case 8:r[4]-=(int32_t)r[6]>>5;if(end==9)break;
    case 9:r[5]-=(int32_t)r[7]>>5;if(end==10)break;
    case 10:{
        unsigned d=b->packing[group].dest,sh=b->packing[group].shift;
        r[d]=sh?r[d]+(r[8]<<sh):r[8];break;
    }
    }
    return count;
}

static __attribute__((noinline)) unsigned texture_refill(Bus *b,u32 addr){
    int pp=b->map[addr>>15];
    if(pp<0 || (b->perms[pp]>=2 && !(b->control&4096)))return 0;
    // Direct translations also serve stores. Keep protected pages in
    // the read-only fallback cache, even when the read is permitted.
    if(!b->perms[pp])b->direct_page[addr>>15]=b->ram+((pp&63)<<13);
    return b->texture_page[addr>>15]=(pp&63)+1;
}

// Only unchanged, read-only indexed code may run past the current slice.
// Count every 64-tick boundary strictly before the last instruction. Input
// commands take 2048 ticks, longer than the largest block (352 steps).
static inline bool texture_window(const Bus *b,unsigned extra){
    unsigned horizon=(extra+63)&~63u;
    if(b->loop>=2048 || b->unmapped>128 || b->learning || b->poll_phase ||
       (b->ioc[16]&b->ioc[24]) || (b->ioc[32]&b->ioc[40]) || (b->ioc[48]&b->ioc[56]) ||
       b->ticks-b->vsync>=160000-horizon ||
       ((b->running&1) && b->timer[0]<=horizon/4) ||
       ((b->running&2) && b->timer[1]<=horizon/4) ||
       (b->delay && b->delay<=horizon))return false;
    // At most one eight-byte sound fetch per boundary. Reload may raise IRQ.
    return !b->queued || !(b->control&0x800) || !b->soundend ||
           (b->soundpos<b->soundend && b->soundend-b->soundpos>horizon/8);
}

static __attribute__((noinline)) unsigned indexed_run(Bus*b,u32*r,unsigned off,unsigned slots){
    unsigned avail=(b->code_end-off)/4;
    if(b->lookahead && avail>slots){
        unsigned extra=avail-slots;
        if(extra>b->lookahead)extra=b->lookahead;
        if(texture_window(b,extra))slots+=extra;
    }
    if(slots>avail)slots=avail;
    unsigned start=(off-b->code_first)/4,group=start/INDEX_OPS,k=start%INDEX_OPS;
    unsigned used=0;
    if(k){
        unsigned n=INDEX_OPS-k;
        if(n>slots)n=slots;
        used=indexed_edge(b,r,group,k,n);
        if(used<n || used==slots)return used;
        group++;
    }
    unsigned n=(slots-used)/INDEX_OPS;
    u32 x=r[4],y=r[5],dx=(int32_t)r[6]>>5,dy=(int32_t)r[7]>>5;
    // Fast path for 32 KiB MEMC mappings. Cache translations only,
    // never tile contents. A CAM or control write flushes the cache.
    if(n && b->shift==15 && r[13]==15 && !(r[12]&3) && r[12]<=0x02000000-262144){
#ifdef THUMB_INDEX
        if(b->translated_ok && (n+group==THUMB_GROUPS ?
           fast_index(r,b,group) :
           (n>=3 && partial_run(r,b,group,group+n)))){
            b->thumb_steps+=n*INDEX_OPS;
            b->logical+=2*n;b->ramreads+=2*n;
            used+=n*INDEX_OPS;
            if(used<slots)used+=indexed_edge(b,r,group+n,0,slots-used);
            return used;
        }
#endif
        u32 last=~0u,base=0,table=r[12],byte=0;
        unsigned i=0;
        for(;i<n;i++){
            u32 a=table+(((y>>24)<<8 | x>>24)<<2);
            if(a!=last){
                unsigned page=b->texture_page[a>>15];
                if(!page && !(page=texture_refill(b,a)))break;
                base=b->ram[((page-1)<<13)+((a&32767)>>2)];
                last=a;
            }
            u32 addr=base+(((y>>16)&240)|((x>>20)&15));
            if(addr>=0x02000000)break;
            unsigned page=b->texture_page[addr>>15];
            if(!page && !(page=texture_refill(b,addr)))break;
            byte=((volatile uint8_t*)b->ram)[((page-1)<<15)+(addr&32767)];
            unsigned d=b->packing[group+i].dest,sh=b->packing[group+i].shift;
            r[d]=sh?r[d]+(byte<<sh):byte;
            r[10]=base;
            x-=dx;y-=dy;
        }
        if(i){r[8]=byte;r[9]=((y+dy)>>20)&15;}
        r[4]=x;r[5]=y;
        b->logical+=2*i;b->ramreads+=2*i;
        used+=i*INDEX_OPS;
        if(i==n && used<slots)used+=indexed_edge(b,r,group+i,0,slots-used);
        return used;
    }
    // No guest writes or page changes until the end of this call. Reuse
    // adjacent table entries and byte lanes, charging every guest read.
    u32 last_table=~0u,last_word=~0u,base=0,word=0;
    unsigned i=0;
    u32 row=0,byte=0;
    for(;i<n;i++){
        u32 a=r[12]+(((x>>24)+((y>>24)<<8))<<2);
        if(!i || a!=last_table){
            volatile u32 *table=indexed_read(b,a);
            if(!table)break;
            base=ror(*table,8*(a&3));
            last_table=a;
        }
        u32 next_row=r[13]&(y>>20),addr=base+(r[13]&(x>>20))+(next_row<<4);
        if((addr>>2)!=last_word){
            volatile u32 *v=indexed_read(b,addr);
            if(!v)break;
            word=*v;last_word=addr>>2;
        }
        byte=(uint8_t)(word>>((addr&3)*8));row=next_row;
        r[10]=base;
        x-=dx;y-=dy;
        unsigned d=b->packing[group+i].dest,sh=b->packing[group+i].shift;
        r[d]=sh?r[d]+(byte<<sh):byte;
    }
    if(i){r[8]=byte;r[9]=row;}
    r[4]=x;r[5]=y;
    b->logical+=2*i;b->ramreads+=2*i;
    used+=i*INDEX_OPS;
    if(i==n && used<slots)used+=indexed_edge(b,r,group+i,0,slots-used);
    return used;
}

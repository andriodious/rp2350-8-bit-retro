// RISC OS 3.11 OS_BGet via the buffered file vector. Recognise the
// supervisor-only cache hit. Misses, replacement vectors, aliases and
// page crossings fall back before any state change or I/O.
static inline volatile u32 *supervisor_span(Bus*b,u32 a,unsigned bytes){
    if(a>=0x02000000 || (a&3) || ((a^(a+bytes-1))>>b->shift))return NULL;
    int page=b->map[a>>b->shift];
    if(page<0)return NULL;
    u32 off=(((u32)page<<b->shift)|(a&((1u<<b->shift)-1)))&(RAM_SIZE-1);
    return b->ram+(off>>2);
}
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
__attribute__((optimize("Os")))
#endif
static __attribute__((noinline)) bool buffered_get(Arm*c){
    Bus *b=active;
    u32 *r=c->r;
    volatile u32 *stack=supervisor_span(b,r[13]-20,20);
    volatile u32 *table=supervisor_span(b,0x800,4);
    if(!stack || !table || (table>=stack && table<stack+5))return false;
    volatile u32 *vector=supervisor_span(b,*table,12);
    if(!vector || (vector<stack+5 && stack<vector+3) || vector[2]!=0x03831c04)return false;
    volatile u32 *file=supervisor_span(b,vector[1],20);
    if(!file || (file<stack+5 && stack<file+5) || file[4]!=r[1] || file[3]!=10)return false;
    if(file[2]>0x01fffff8)return false;
    volatile u32 *cursor=supervisor_span(b,file[2]+4,4);
    if(!cursor || (cursor>=stack && cursor<stack+5))return false;
    u32 pos=*cursor;
    if(pos>=0x02000000 || (pos>>10)!=file[0] || file[1]>=0x02000000-pos)return false;
    u32 a=file[1]+pos;
    volatile u32 *data=supervisor_span(b,a&~3u,4);
    if(!data || (data>=stack && data<stack+5))return false;
    u32 byte=((volatile uint8_t*)data)[a&3],handler=vector[0],workspace=vector[1];
    // Reproduce the two link saves, vector push, and increment in order.
    u32 sp=r[13];
    bus_put(c,sp-4,r[14],stack+4,false);
    bus_put(c,sp-8,0x8380329f,stack+3,false);
    bus_put(c,sp-20,r[8],stack,false);
    bus_put(c,sp-16,r[9],stack+1,false);
    bus_put(c,sp-12,r[11],stack+2,false);
    bus_put(c,file[2]+4,pos+1,cursor,false);
    r[0]=byte;r[10]=handler;r[12]=workspace;r[14]&=~CBIT;
    b->ramreads+=16;b->ramwrites+=6;b->logical+=22;b->romreads++;
    b->bget_steps+=25;
    return true;
}

// Writable SWI veneer. Check the instructions and vector on each visit.
// Keep the exception itself and its bank switch on the regular ARM2 path.
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
__attribute__((optimize("Os")))
#endif
static __attribute__((noinline)) bool enter_get(Arm*c,volatile u32 *v){
    static const u32 entry[]={
        0xe92d1c00,0xe3cec3ff,0xe51cb004,0xe3cbb4ff,0xe92d0800,0xe3dbb802,
        0x0a63ff49,0xe38ea003,0xe33af000,0xe35b0017,0x135b0034,0x13cee201,
        0xe35b0c01,0x379ff10b
    };
    u32 *r=c->r;
    if((r[14]&~PCMASK)!=0x60000003)return false;
    for(unsigned i=0;i<14;i++)if(v[i]!=entry[i])return false;
    if(v[25]!=0x03803290)return false;
    Bus*b=active;
    volatile u32 *stack=supervisor_span(b,r[13]-16,16);
    u32 ret=r[14]&PCMASK;
    volatile u32 *swi=supervisor_span(b,ret-4,4);
    if(!stack || !swi || *swi!=0xef00000a || (swi>=stack && swi<stack+4) ||
       (stack<v+26 && v<stack+4))return false;
    for(unsigned i=0;i<3;i++)bus_put(c,r[13]-12+i*4,r[10+i],stack+i+1,false);
    r[13]-=16;
    bus_put(c,r[13],10,stack,false);
    r[10]=r[14];r[11]=10;r[12]=ret;
    b->logical+=6;b->ramwrites+=4;b->ramreads+=2;b->bget_steps+=14;
    return true;
}
#if defined(__GNUC__) && !defined(__clang__) && defined(__ARM_ARCH_8M_MAIN__)
__attribute__((optimize("Os")))
#endif
static __attribute__((noinline)) bool leave_get(Arm*c,volatile u32 *v){
    static const u32 tail[]={0xe8bd0800,0xe31e0201,0x1a000005,0xe3a0a000,
        0xe5dabae5,0xe35b0000,0x08bd1c00,0x01b0f00e};
    Bus*b=active;
    u32 *r=c->r;
    if((r[14]&(VBIT|3))!=3)return false;
    for(unsigned i=0;i<8;i++)if(v[i]!=tail[i])return false;
    volatile u32 *stack=supervisor_span(b,r[13],16);
    volatile u32 *flag=supervisor_span(b,0xae4,4);
    if(!stack || !flag || (*flag&0xff00) || stack[0]!=10)return false;
    r[10]=stack[1];r[11]=stack[2];r[12]=stack[3];r[13]+=16;
    b->ramreads+=5;b->logical+=5;b->bget_steps+=8;
    return true;
}

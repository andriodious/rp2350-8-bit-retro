// Validated RISC OS 3.11 TEQP/TEQP/LDRB/TEQ/BEQ loop. No guest memory
// writers run inside advance except the CPU. Keep every 64-step device
// boundary and stop as soon as an interrupt becomes pending.
static inline int waiting(Bus *b,Arm *c){
    u32 pc=c->r[15];
    if(pc-0x038225e0u>16 || !b->poll_ok || b->reference || c->pending ||
       (c->psr&3)!=3 || (c->r[14]&3)!=3 || c->prefetched_pc || b->overlay ||
       c->r[12]>=0x01fffff6 || c->r[0]>255)return 0;
    if(pc>=0x038225ec && c->r[1]!=c->r[0])return 0;
    if(pc==0x038225f0 && !(c->psr&ZBIT))return 0;
    unsigned a=c->r[12]+10,sh=b->shift;
    int pp=b->map[a>>sh];if(pp<0)return 0;
    unsigned offset=((unsigned)pp<<sh)|(a&((1u<<sh)-1));
    return ((volatile uint8_t*)b->ram)[offset&(RAM_SIZE-1)]==c->r[0];
}
static inline void advance_wait(Bus*b,Arm*c,unsigned count){
    unsigned phase=(c->r[15]-0x038225e0u)/4;
    unsigned end=phase+count,tail=end%5;
    unsigned loads=(end+2)/5-(phase>=3);
    c->r[1]=c->r[0];c->r[15]=0x038225e0+4*tail;
    unsigned p=c->r[14]&~PCMASK;
    if(tail==0||tail==4)p=(p&~(NBIT|ZBIT))|ZBIT;
    if(tail==1)p^=IRQMASK;
    c->psr=p;
    b->slots+=count;b->romreads+=count;b->ramreads+=loads;b->logical+=loads;
    b->wait_steps+=count;b->batched+=count-1;b->loop=0;
}

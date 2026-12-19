// SPDX-License-Identifier: GPL-3.0-only
// Straight-line ARM2 data processing -> Thumb-2. No guest-selected host
// addresses, branches or SP/PC operands. LR always holds the register file.
#if defined(__thumb__) && !defined(NO_ALU_JIT)
#define HAVE_ALU_JIT 1
enum { ALU_MAX=20, ALU_MIN=6, ALU_COUNT=4 };
typedef struct {
    volatile u32 *source;
    u32 words[ALU_MAX];
    uint16_t code[7+3*ALU_MAX+6];
    uint16_t count;
} AluBlock;
static AluBlock alu_blocks[ALU_COUNT];
typedef u32 (*AluEntry)(u32*,u32);

// Encodings from the M33 data-processing shifted-register and modified-
// immediate classes. Only representable ARM rotations are accepted.
static unsigned alu_emit(uint16_t *out,u32 op){
    static const uint16_t base[]={
        0xea00,0xea80,0xeba0,0xebc0,0xeb00,0xeb40,0xeb60,0,
        0xea00,0xea80,0xeba0,0xeb00,0xea40,0xea40,0xea20,0xea60
    };
    unsigned cond=op>>28,fn=(op>>21)&15,n=(op>>16)&15,d=(op>>12)&15,m=op&15;
    unsigned flags=(op>>20)&1,imm=(op>>25)&1;
    if(cond==15 || (op&0x0c000000) || n>12 || d>12 || !base[fn])return 0;
    unsigned a=base[fn],b;
    if(!imm && (op&16)){
        unsigned s=(op>>8)&15;
        if((op&0x0fd000f0)!=0x90 || m>12 || s>12)return 0;
        a=0xfb00|m;
        b=(((op&(1u<<21))?d:15)<<12)|(n<<8)|s;
    }else{
        if(fn>=8 && fn<=11){
            if(!flags || d)return 0;
            d=15; // TST, TEQ, CMP or CMN, never a PC write
        }
        if(fn==13 || fn==15)n=15; // MOV/MVN aliases
        if(imm){
            unsigned rot=(op>>7)&30,x=op&255;
            if(rot){
                if(!x)return 0;
                unsigned normalise=__builtin_clz(x)-24;
                rot+=normalise;
                if(rot<8 || rot>31)return 0;
                x=(rot<<7)|((x<<normalise)&127);
            }
            a=0xf000|(a&0x1e0)|((x&0x800)>>1);
            b=((x&0x700)<<4)|(x&255);
        }else{
            if(m>12)return 0;
            unsigned sh=(op>>7)&31;
            b=(sh>>2)<<12 | (sh&3)<<6 | ((op>>5)&3)<<4 | m;
        }
        a|=(flags<<4)|n;b|=d<<8;
    }
    unsigned i=0;
    if(cond!=14)out[i++]=0xbf08|(cond<<4);
    out[i++]=a;out[i++]=b;
    return i;
}

static __attribute__((noinline)) bool alu_compile(AluBlock *block,volatile u32 *v,unsigned cap){
    // Save callee-saved registers, capture register base, restore NZCV and
    // load guest r0-r12. Write back before returning the new flags.
    static const uint16_t head[]={0xe92d,0x4ff0,0x4686,0xf381,0x8800,0xe89e,0x1fff};
    static const uint16_t tail[]={0xe88e,0x1fff,0xf3ef,0x8000,0xe8bd,0x8ff0};
    block->count=0;
    memcpy(block->code,head,sizeof head);
    uint16_t *dst=block->code+7;
    unsigned i=0;
    for(;i<cap && i<ALU_MAX;i++){
        u32 op=v[i];
        unsigned size=alu_emit(dst,op);
        if(!size)break;
        dst+=size;block->words[i]=op;
    }
    if(i<ALU_MIN)return false;
    memcpy(dst,tail,sizeof tail);
    __asm volatile("dsb\n isb":::"memory");
    block->count=i;
    return true;
}
static __attribute__((noinline)) unsigned alu_run(AluBlock *block,volatile u32 *v,
        u32 *r,u32 *p,unsigned slots){
    unsigned n=block->count;
    if(!n || n>slots)return 0;
    for(unsigned i=0;i<n;i++)if(v[i]!=block->words[i])return 0;
    u32 flags=((AluEntry)((uintptr_t)block->code|1u))(r,*p);
    *p=(*p&0x0fffffff)|(flags&0xf0000000);
    return n;
}

// Keep host branch destinations and memory addresses out of generated code.
// A short chain can cross a pair load, an aligned LDR/STR or a conditional
// B. Stop before any unverified mapping or taken branch. Never run past a
// store, which can invalidate the very next instruction via a RAM alias.
static __attribute__((noinline)) unsigned alu_load(Arm *c,volatile u32 *v,u32 *p,
                                                   u32 *pc,unsigned slots){
    unsigned left=(4096-(*pc&4095))/4,used=0;
    if((*p&3) || slots<=ALU_MIN || left<=ALU_MIN)return 0;
    u32 *r=c->r;
    if(left>slots)left=slots;
    for(unsigned chain=0;chain<3 && left;chain++){
        bool pair=*v==0xe89c0003;
        if(left<ALU_MIN+pair || (v[pair]&0x0c000000))break;
        volatile u32 *code=v+pair;
        uintptr_t addr=(uintptr_t)code;
        AluBlock *b=&alu_blocks[((addr>>2)^(addr>>5))&(ALU_COUNT-1)];
        if(b->source!=code){
            b->source=code;
            alu_compile(b,code,(4096-(*pc&4095))/4-pair);
        }
        if(!b->count || b->count+pair>left)break;
        u32 x=r[0],y=r[1];
        if(pair){
            volatile u32 *src=point_span(active,r[12],8);
            if(!src)break;
            r[0]=src[0];r[1]=src[1];
        }
        unsigned n=alu_run(b,code,r,p,left-pair);
        if(!n){r[0]=x;r[1]=y;b->source=NULL;break;}
        if(pair){active->logical+=2;active->ramreads+=2;}
        active->alu_steps+=n;
        n+=pair;*pc+=4*n;used+=n;left-=n;v+=n;
        if(!left)break;
        u32 op=*v;
        if((op&0x0f000000)==0x0a000000){
            *pc+=4;used++;left--;v++;
            if(condition(op>>28,*p)){
                *pc=(*pc+4+(op<<2))&PCMASK;
                break;
            }
            continue;
        }
        unsigned d=(op>>12)&15,base=(op>>16)&15;
        if((op&0xff600000)!=0xe5000000 || d==15)break;
        bool load=op&(1u<<20);
        if(base==15 && !load)break;
        u32 a=base==15?*pc+8:r[base],delta=op&4095;
        a+=(op&(1u<<23))?delta:0u-delta;
        if(load){
            volatile u32 *src=point_span(active,a,4);
            if(!src)break;
            r[d]=*src;active->ramreads++;
        }else{
            volatile u32 *dst=write_span(active,a,4);
            if(!dst || dst==v+1)break;
            bus_put(c,a,r[d],dst,false);active->ramwrites++;
        }
        active->logical++;
        *pc+=4;used++;left--;v++;
        if(!load)break;
    }
    return used;
}
#endif

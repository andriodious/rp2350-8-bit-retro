// SPDX-License-Identifier: GPL-3.0-only
// Run generated Thumb-2 against the original ARM2 interpreter on the M33.
#include "arm2.c"
Bus *active;
volatile u32 *bus_ptr(Arm*c,u32 a,bool w){return NULL;}
void bus_put(Arm*c,u32 a,u32 x,volatile u32 *v,bool byte){*v=x;}
void bus_trace(Arm*c,u32 pc,u32 op){}
static u32 seed=4157;
static u32 rnd(void){return seed=1664525*seed+1013904223;}
static void host(int fn,const void *arg){
    register int r0 asm("r0")=fn;
    register const void *r1 asm("r1")=arg;
    asm volatile("bkpt 0xab":"+r"(r0):"r"(r1):"memory");
}
#define CHECK(x) do{if(!(x)){host(4,"FAIL " #x "\n");host(24,(void*)0x20023);}}while(0)
void start(void);
__attribute__((section(".vectors"))) const uintptr_t vectors[]={0x103ff000,(uintptr_t)start};
static Arm cpu;
static u32 words[1024];
void start(void){
    AluBlock *b=alu_blocks;
    cpu.page[0]=words;
    // Exercise both tagged and unconditional handlers, including NV,
    // against the interpreter across all condition and NZCV combinations.
    for(unsigned cond=0;cond<16;cond++)for(unsigned nzcv=0;nzcv<16;nzcv++){
        cpu.psr=(nzcv<<28)|IRQMASK|3;cpu.r[15]=0;
        cpu.r[0]=7;cpu.r[1]=3;cpu.r[2]=0;
        words[0]=(cond<<28)|0x00802001;
        words[1]=0xe2822001;
        Arm reference=cpu;
        execute_v3(&reference,2);execute(&cpu,2);
        CHECK(!memcmp(reference.r,cpu.r,sizeof cpu.r) && reference.psr==cpu.psr);
    }
    const u32 limits[]={0,1,0x7fffffff,0x80000000,0xffffffff};
    for(unsigned i=0;i<5;i++)for(unsigned j=0;j<5;j++){
        u32 a=limits[i],v=limits[j],p=FIQMASK|3;
        CHECK(add_psr(p,a,v)==arithmetic_flags(p,a,v,a+v,a+v<a));
        CHECK(sub_psr(p,a,v)==arithmetic_flags(p,a,~v,a-v,a>=v));
    }
    for(unsigned trial=0;trial<4096;trial++){
        u32 fast[16],p=cpu.psr=(rnd()&0xf0000000)|3;
        for(unsigned i=0;i<15;i++)fast[i]=cpu.r[i]=rnd();
        cpu.r[15]=0;
        for(unsigned j=0;j<ALU_MAX;j++){
            uint16_t tmp[3];
            do{
                u32 op=(rnd()&0xf3ffffff);
                if(((op>>21)&15)-8<4)op=(op&~0xf000)|0x100000;
                if((rnd()>>28)==0)op=(op&0xf02fff0f)|0x90;
                words[j]=op;
            }while(!alu_emit(tmp,words[j]));
        }
        CHECK(alu_compile(b,words,ALU_MAX));
        CHECK(!alu_run(b,words,fast,&p,ALU_MAX-1));
        words[4]^=1;
        CHECK(!alu_run(b,words,fast,&p,ALU_MAX));
        words[4]^=1;
        execute_v3(&cpu,ALU_MAX);
        CHECK(alu_run(b,words,fast,&p,ALU_MAX)==ALU_MAX);
        CHECK(!memcmp(fast,cpu.r,15*sizeof(u32)));
        CHECK(cpu.psr==p);
    }
    // Execute a linked pair load and six arithmetic instructions, then
    // invalidate a middle word. On rejection the load must be invisible.
    static Bus bus;
    active=&bus;bus.shift=12;bus.ram=words;
    u32 seq[]={0xe89c0003,0xe1b02744,0x42622000,0xe0020290,
               0x42622000,0xe1b03745,0x42633000,0xeafffffe};
    memcpy(words,seq,sizeof seq);
    words[128]=4;words[129]=7;
    Arm linked={0};
    u32 *r=linked.r,pc=0,p=0;
    r[12]=512;r[4]=3<<14;
    CHECK(!alu_load(&linked,words,&p,&pc,6));
    CHECK(alu_load(&linked,words,&p,&pc,7)==7);
    CHECK(r[0]==4 && r[1]==7 && r[2]==12 && pc==28 && bus.alu_steps==6);
    words[3]=0xeafffffe;r[0]=99;r[1]=88;pc=0;
    CHECK(!alu_load(&linked,words,&p,&pc,7));
    CHECK(r[0]==99 && r[1]==88 && !pc && bus.ramreads==2);
    pc=4092;
    CHECK(!alu_load(&linked,words,&p,&pc,7));
    // LDM + six ADDs + NE branch + six ADDs + STR. Host access must
    // go through mapped guest RAM. Reject aliases of the prefetched word.
    for(unsigned i=1;i<=14;i++)words[i]=0xe2800001;
    words[7]=0x1a000002;words[14]=0xe58c0008;
    pc=0;p=0;
    CHECK(alu_load(&linked,words,&p,&pc,15)==8 && pc==44 && r[0]==10);
    pc=0;p=ZBIT;
    CHECK(alu_load(&linked,words,&p,&pc,15)==15 && pc==60 && r[0]==16 && words[130]==16);
    pc=0;p=ZBIT;words[14]=0xe58b0000;r[11]=60;
    CHECK(alu_load(&linked,words,&p,&pc,15)==14 && pc==56);
    pc=0;p=ZBIT;words[14]=0xe59c1008;
    CHECK(alu_load(&linked,words,&p,&pc,15)==15 && r[1]==16);
    pc=0;p=ZBIT;words[14]=0xe58c0008;bus.perms[0]=2;bus.control=4096;
    CHECK(alu_load(&linked,words,&p,&pc,15)==14 && pc==56);
    const u32 bad[]={0xe1a0f000,0xe1a0d000,0xe1a0e000,0xe1a0000f,0xe5801000,0xe8bd8000,0xeafffffe,0xef000000};
    for(unsigned i=0;i<sizeof bad/4;i++)CHECK(!alu_emit(b->code,bad[i]));
    host(4,"4096 generated blocks matched ARM2 registers and NZCV\n");
    host(24,(void*)0x20026);
}

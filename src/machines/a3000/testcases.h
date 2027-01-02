// SPDX-License-Identifier: GPL-3.0-only
#include "arm2.h"
#include <string.h>
#if defined(A3000_ELITE_LINK) && defined(BOOT_SCRATCH)
/* Normal and Link boot use the same CPU storage and only switch by reboot. */
Arm cpu;
#else
static Arm cpu;
#endif
#ifdef BOOT_SCRATCH
#define scratch shared_video.test
#else
static u32 scratch[2048];
#endif
static unsigned selftest(void){
    Arm *c=&cpu;
    memset(c,0,sizeof *c);
    c->page[0]=scratch;c->page[1]=scratch+1024;
    u32 *r=c->r;
#define TEST(x) do{if(!(x)) return __LINE__;}while(0)
#define STEP(x) do{scratch[0]=(x);r[15]=0;execute(c,1);}while(0)
    r[13]=42;r[8]=13;
    STEP(0xef000000);TEST(r[15]==8 && r[14]==4 && c->psr==(IRQMASK|3));
    r[13]=55;scratch[2]=0xe1b0f00e;execute(c,1);
    TEST(r[15]==4 && !c->psr && r[13]==42);
    set_status(c,3);TEST(r[13]==55);
    // LDMIA sp!,{pc}^ returns to user mode. Only supervisor SP advances.
    r[13]=256;scratch[64]=0x80;STEP(0xe8fd8000);
    TEST(!c->psr && r[15]==0x80 && r[13]==42);
    set_status(c,3);TEST(r[13]==260);r[13]=55;
    STEP(0xe1a0000f);TEST(r[0]==11);
    STEP(0xe28f0000);TEST(r[0]==8);
    STEP(0xe33ff003);TEST((c->psr&3)==3);
    STEP(0xe33ff000);TEST(c->psr==0);
    STEP(0xe33ff003);TEST(c->psr==0);
    c->pending=IRQMASK|FIQMASK;r[15]=32;execute(c,1);
    TEST(r[15]==28 && r[14]==36 && r[8]==0 && (c->psr&3)==1);
    r[8]=99;c->pending=IRQMASK;scratch[7]=0xe25ef004;execute(c,1);
    TEST(r[8]==13 && !c->psr && r[15]==32);
    execute(c,1);TEST(r[15]==24 && (c->psr&3)==2 && r[14]==36);
    c->pending=0;set_status(c,1);TEST(r[8]==99);set_status(c,0);
    r[0]=4096;scratch[1024]=0x11223344;
    STEP(0xe5901001);TEST(r[1]==0x44112233);
    STEP(0xe5d01002);TEST(r[1]==0x22);
    STEP(0xe4c01001);TEST(r[0]==4097&&scratch[1024]==0x11223322);
    r[0]=4096;r[1]=17;r[2]=29;
    STEP(0xe9200006);TEST(r[0]==4088&&scratch[1022]==17&&scratch[1023]==29);
    STEP(0xe8b00018);TEST(r[3]==17&&r[4]==29&&r[0]==4096);
    STEP(0xe0050291);TEST(r[5]==493);
    STEP(0xe0253291);TEST(r[5]==510);
    STEP(0xe580f000);TEST(scratch[1024]==12);
    c->ro[1]=1;STEP(0xe5801000);TEST(r[15]==16&&r[14]==8&&scratch[1024]==12);
    set_status(c,0);r[0]=1u<<26;STEP(0xe5902000);TEST(r[15]==20);
    set_status(c,0);r[15]=8192;execute(c,1);TEST(r[15]==12&&r[14]==8196);
    set_status(c,0);STEP(0xee000000);TEST(r[15]==4&&r[14]==4);
    set_status(c,CBIT);STEP(0xeb000002);TEST(r[15]==16 && r[14]==(CBIT|4));
    STEP(0xe1a0f00e);TEST(r[15]==4 && c->psr==CBIT);
    STEP(0xe3b00102);TEST(r[0]==NBIT&&c->psr==(CBIT|NBIT));
    r[0]=1;STEP(0xe1b01060);TEST(r[1]==NBIT&&c->psr==(CBIT|NBIT));
    r[3]=32;STEP(0xe1b01310);TEST(!r[1]&&c->psr==(ZBIT|CBIT));
    r[3]=33;STEP(0xe1b01310);TEST(!r[1]&&c->psr==ZBIT);
    r[0]=0x7fffffff;STEP(0xe2900001);TEST(r[0]==NBIT&&c->psr==(VBIT|NBIT));
    r[0]=0xffffffff;STEP(0xe2900001);TEST(!r[0]&&c->psr==(ZBIT|CBIT));
    STEP(0xf3a00005);TEST(!r[0]);
    // Exercise the read-only code cache and verify its invalidation boundaries.
    memset(c,0,sizeof *c);
    c->page[0]=scratch;c->page[1]=scratch+1024;c->ro[0]=1;
    scratch[0]=0xe2800001; // ADD r0,r0,#1
    scratch[1]=0xeafffffd; // B 0
    execute(c,100);
    TEST(r[0]==50 && !r[15] && stats.decodes==2 && stats.slow==0);
    STEP(0xe2800003);TEST(r[0]==53 && stats.decodes==1);
    scratch[255]=0xe2800002;scratch[256]=0xe2800004;
    r[15]=1020;execute(c,2);
    TEST(r[0]==59 && r[15]==1028 && stats.regions==2);
    c->page[2]=scratch;
    STEP(0xe2800001);TEST(r[0]==60 && stats.slow==0);
    c->page[2]=0;r[0]=4096;r[1]=17;
    STEP(0xe5801000);TEST(scratch[1024]==17 && stats.slow==0);
    c->ro[1]=1;
    STEP(0xe5801000);TEST(r[15]==16 && stats.slow==1);
    // Test writes through a separate logical alias and generic byte stores.
    for(unsigned mode=0;mode<3;mode++){
        memset(c,0,sizeof *c);
        c->page[0]=scratch;c->page[1]=scratch;c->ro[0]=1;
        scratch[0]=0xe2800001; // ADD r0,r0,#1
        scratch[1]=mode==0?0xe5812000:mode==1?0xe5c12000:0xe881003c;
        scratch[2]=0xeafffffc;
        r[1]=4096;r[2]=0xe2800004;r[3]=scratch[1];r[4]=scratch[2];
        execute(c,4);
        TEST(r[0]==5 && r[15]==4 && stats.invalidated>=1);
        TEST(stats.slow==(mode==1));
    }
    return 0;
#undef TEST
#undef STEP
}

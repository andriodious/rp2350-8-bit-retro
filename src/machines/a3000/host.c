#include "trial.h"
#include "bus.h"
#include "testcases.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
static Bus b;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4];
int main(int argc,char **argv){
    assert(!selftest());
    assert(diagnostic(&b,&cpu,ram));
    puts("CPU and diagnostic ROM passed");
    if(argc<2)return 0;
    FILE *f=fopen(argv[1],"rb");assert(f);
    size_t n=fread(rom,1,sizeof rom,f);assert((n==ROM_SIZE||n==524288)&&fgetc(f)==EOF);fclose(f);
    memset(ram,0,sizeof ram);
    reset_bus(&b,&cpu,ram,rom,n);
    b.reference=getenv("REF")!=NULL;
    unsigned count=argc>2?atoi(argv[2]):10000000;
    for(unsigned i=0;i<count&&!b.reason;i+=1000000){
        for(unsigned n=0;n<1000000&&n+i<count&&!b.reason;n+=4000)advance(&cpu,4000);
        printf("%u PC=%08x PSR=%08x high=%08x cam=%u mem=%u vid=%u IO=%u/%u RAM=%u/%u logical=%u last=%08x:%08x faults=%u first=%08x trap=%u:%08x exceptions=%u stop=%u\n",b.slots,cpu.r[15],cpu.psr,b.high,b.camwrites,b.memwrites,b.vidwrites,b.ioread,b.iowrite,b.ramreads,b.ramwrites,b.logical,b.lastaddr,b.lastval,b.unmapped,b.firstfault,b.firstvec,b.firstfaultpc,cpu.exceptions,b.reason);
    }
    if(getenv("APPS")){b.live=1;for(int stage=0;stage<3;stage++){trial(&b,stage);for(int i=0;i<1000;i++)advance(&cpu,4000);printf("pointer %d,%d keys=%u mouse=%u ack=%u faults=%u stop=%u\n",pointer_x(&b),pointer_y(&b),b.keys,b.mouse,b.acks,b.unmapped,b.reason);}}
#include "repro.inc"
    if(argc>3&&!getenv("TRIAL")){for(int j=3;j<argc;j++){int k=strtol(argv[j],0,16);key(&b,k,1);advance(&cpu,280000);key(&b,k,0);advance(&cpu,280000);}advance(&cpu,30000000);printf("keys=%u acks=%u mode=%u stop=%u faults=%u\n",b.keys,b.acks,b.mode,b.reason,b.unmapped);}
    printf("audio samples=%u nonzero=%u reloads=%u control=%x mask=%x irq=%x pos=%x end=%x\n",b.samples,b.audible,b.reloads,b.control,b.ioc[40],b.ioc[32],b.soundpos,b.soundend);
    printf("rtc %u %u\n",b.nvreads,b.nvwrites);for(int i=0;i<256;i++)printf("%02x",b.nv[i]);puts("");
    for(int i=0;i<8;i++)printf("M%d:%08x ",i,b.reg[i]);
    puts("");
    for(int i=0;i<64;i++)if(b.vid[i])printf("V%d:%08x ",i,b.vid[i]);
    puts("");
    FILE *o=fopen("local/screen.bin","wb");fwrite(ram,1,sizeof ram,o);fclose(o);
    for(unsigned i=0;i<12&&i<b.touches;i++)printf("write %08x %08x\n",b.first_addr[i],b.first[i]);
    for(unsigned i=0;i<16;i++){unsigned ix=(b.slots+i)&15;printf("r%u=%08x %08x %08x\n",i,cpu.r[i],b.pc[ix],b.op[ix]);}
    return 0;
}

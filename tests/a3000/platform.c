#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "trial.h"
#include "testcases.h"
#include "drive.h"
static uint64_t us;
static uint64_t time_us_64(void){return us;}
#define CLOCK_TEST 1
#include "clock.c"
static Bus bus;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4];
static uint8_t first[819200],second[819200];
extern int drive_call(Arm *);
static void changed(unsigned seq,unsigned flags,unsigned next){
    Arm temp={0};
    temp.r[15]=0x038e62b4;temp.r[0]=1;temp.r[2]=seq;
    assert(drive_call(&temp)&&temp.r[2]==next&&temp.r[3]==flags);
}
static uint64_t soft_time(void){
    uint64_t value=0;
    memcpy(&value,(uint8_t*)ram+0x80a2c,5);return value;
}
// Exercise mapped user code above 512 KiB, including partial slices and
// changes to later words while the first instruction remains cached.
static void shifted_index_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.vid[56]=0xe000007c;bus.map[0x91]=0;
    ram[0]=0xe0032220u; // AND r2,r3,r0,LSR #4
    ram[1]=0xe0034221u; // AND r4,r3,r1,LSR #4
    ram[2]=0xe0822184u; // ADD r2,r2,r4,LSL #3
    ram[3]=0xe0400241u; // SUB r0,r0,r1,ASR #4
    for(unsigned change=0;change<4;change++){
        if(change==1)ram[2]^=0x80;
        if(change==2)ram[1]^=1;
        if(change==3){ram[0]=0xe1a02220;ram[1]=0xe1a04221;}
        if(change)code_write(&bus,change==3?0:change==1?8:4,change==3?8:4);
        for(unsigned count=1;count<=4;count++){
            cpu.psr=CBIT;cpu.r[15]=0x91000;
            cpu.r[0]=0x12345678;cpu.r[1]=0x81234567;cpu.r[3]=255;
            cpu.r[2]=cpu.r[4]=0;
            Arm ref=cpu;
            execute_v3(&ref,count);
            unsigned before=bus.ramreads;
            execute(&cpu,count);
            assert(bus.ramreads-before==count && !stats.slow);
            assert(cpu.psr==ref.psr && !memcmp(cpu.r,ref.r,sizeof cpu.r));
        }
    }
    memset(ram,0,4*sizeof *ram);
}
// The fixtures below replace RAM directly, outside the bus. Notify
// the decoder only for words changed since the previous replay.
static void fixture_writes(void){
    static u32 previous[3072];
    for(unsigned i=0;i<3072;i++){
        if(previous[i]!=ram[i])retire_ram(&bus,4*i,4);
        previous[i]=ram[i];
    }
}

static void decoder_alias_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=bus.map[17]=0;
    cpu.psr=0;
    ram[0]=0xe3a00001;ram[1]=0xea000001;
    for(unsigned i=0;i<8;i++){
        unsigned base=i&1?0x11000:0x10000;
        cpu.r[15]=base;execute(&cpu,2);
        assert(cpu.r[0]==i+1 && cpu.r[15]==base+16);
        unsigned alias=base^4096;
        bus_put(&cpu,alias,i+2,bus_ptr(&cpu,alias,true),true);
    }
    // Same virtual tag, different physical mapping, then restore it.
    ram[1024]=0xe3a000ff;
    bus.map[17]=1;cpu.r[15]=0x11000;execute(&cpu,1);assert(cpu.r[0]==255);
    bus.map[17]=0;cpu.r[15]=0x11000;execute(&cpu,1);assert(cpu.r[0]==9);
    // A bulk store spans two decoded lines.
    ram[31]=0xe3a01001;ram[32]=0xe3a02002;
    cpu.r[15]=0x1007c;execute(&cpu,2);
    assert(cpu.r[1]==1 && cpu.r[2]==2);
    code_write(&bus,124,8);ram[31]++;ram[32]++;
    cpu.r[15]=0x1007c;execute(&cpu,2);
    assert(cpu.r[1]==2 && cpu.r[2]==3);
    memset(ram,0,3072*sizeof *ram);
}
static void fetch_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.map[16]=1;cpu.psr=0;
    // First page is data only. A store starting there can invalidate
    // the first word of the next page through a physical alias.
    ram[1024]=0xe3a02001;
    cpu.r[15]=0x10000;execute(&cpu,1);assert(cpu.r[2]==1);
    assert(!bus.code_pages[0] && bus.code_pages[1]);
    code_write(&bus,4092,8);ram[1024]++;
    cpu.r[15]=0x10000;execute(&cpu,1);assert(cpu.r[2]==2);

    // Enter the indexed cache layout on a cold line. Revisit a warm
    // virtual alias after a physical write, then restore the fixture.
    bus.map[17]=1;
    ram[1024+64]=0xe3a02003;
    bus.indexed_steps=65536;
    cpu.r[15]=0x10100;execute(&cpu,1);assert(cpu.r[2]==3);
    cpu.r[15]=0x10000;execute(&cpu,1);assert(cpu.r[2]==2);
    bus_put(&cpu,0x11000,0xe3a02004,bus_ptr(&cpu,0x11000,true),false);
    cpu.r[15]=0x10000;execute(&cpu,1);assert(cpu.r[2]==4);
    bus.map[17]=-1;
    // Alternate between RAM and ROM, straddling a decoder line on both.
    cpu.r[0]=HIGH+124;cpu.r[1]=0x1007c;
    ram[1024+31]=rom[31]=0xe1a02002;
    ram[1024+32]=0xe1a0f000;rom[32]=0xe1a0f001;
    for(unsigned start=0;start<2;start++)for(unsigned n=1;n<=65;n++){
        cpu.r[15]=cpu.r[start];
        unsigned reads=bus.ramreads,fetch=bus.romreads,steps=bus.ram_steps;
        execute(&cpu,n);
        unsigned first=2*(n/4)+(n%4<2?n%4:2);
        unsigned expected=start?first:n-first;
        assert(bus.ramreads-reads==expected && bus.ram_steps-steps==expected);
        assert(bus.romreads-fetch==n-expected);
    }
    memset(ram,0,3072*sizeof *ram);
    rom[31]=rom[32]=0;
}
#include "runs.inc"
#include "scheduler.inc"
#include "rotation_test.inc"
#include "geometry_test.inc"
// Exercise page 127, a CAM remap, permission changes and a shift change.
static void page_cache_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.shift=15;bus.map[1]=0;
    ram[0]=0xe5910000; // LDR r0,[r1]
    ram[1]=0xe5812000; // STR r2,[r1]
    ram[63<<13]=11;ram[1<<13]=22;
    cpu.r[1]=0x10000;cpu.r[2]=33;
    bus_put(&cpu,HIGH+0x1007f,0,&bus.io,false);
    assert(bus.map[2]==127);
    cpu.psr=0;cpu.r[15]=0x8000;execute(&cpu,2);
    assert(cpu.r[0]==11 && ram[63<<13]==33 && bus.direct_page[2]==ram+(63<<13));
    bus_put(&cpu,HIGH+0x10008,0,&bus.io,false);
    assert(!bus.direct_page[2] && bus.map[2]==1);
    cpu.r[15]=0x8000;execute(&cpu,1);
    assert(cpu.r[0]==22 && bus.direct_page[2]==ram+(1<<13));
    bus_put(&cpu,HIGH+0x10208,0,&bus.io,false);
    assert(!bus.direct_page[2] && bus.perms[1]==2);
    cpu.r[15]=0x8004;execute(&cpu,1);
    assert(ram[1<<13]==22 && !bus.direct_page[2] && cpu.last_vector==16);
    bus_put(&cpu,HIGH+0x10008,0,&bus.io,false);
    cpu.r[15]=0x8000;execute(&cpu,1);
    assert(bus.direct_page[2]);
    bus_put(&cpu,0x036e0000,0,&bus.io,false);
    assert(bus.shift==12 && !bus.direct_page[2]);
}
static void fetch_page_test(void){
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    bus.live=1;bus.overlay=0;bus.shift=15;
    ram[0]=0xe3a00001;ram[1<<13]=0xe3a00002;
    bus_put(&cpu,HIGH+0x10000,0,&bus.io,false);
    cpu.psr=0;cpu.r[15]=0x10000;execute(&cpu,1);
    assert(cpu.r[0]==1 && bus.direct_page[2]==ram);
    cpu.r[0]=0;cpu.r[15]=0x10000;execute(&cpu,1);
    assert(cpu.r[0]==1);
    bus_put(&cpu,HIGH+0x10008,0,&bus.io,false);
    cpu.r[15]=0x10000;execute(&cpu,1);
    assert(cpu.r[0]==2 && bus.direct_page[2]==ram+(1<<13));
    bus_put(&cpu,HIGH+0x10208,0,&bus.io,false);
    cpu.r[0]=0;cpu.r[15]=0x10000;execute(&cpu,1);
    assert(!cpu.r[0] && !bus.direct_page[2] && cpu.last_vector==12);
}
#include "desktop_slices.inc"
#include "decoder.inc"
int main(int argc,char **argv){
    assert(!selftest() && diagnostic(&bus,&cpu,ram));
    decoder_alias_test();fetch_test();shifted_index_test();native_runs_test();graphics_runs_test();motion_test();loader_runs_test();scheduler_test();geometry_test();
    large_geometry_test();rotation_test();broadcast_test();
    page_cache_test();fetch_page_test();decoder_test();
    for(int i=0;i<103;i++)assert(matrix(caps[i].hid)==caps[i].code);
    assert(matrix(58)==1&&matrix(69)==12&&matrix(88)==0x67);
    assert(matrix(0x223)<0&&mouse_mask(1)==1&&mouse_mask(4)==2&&mouse_mask(2)==4);
    memset(ram,0,sizeof ram);
    if(argc>1){
        FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==ROM_SIZE);fclose(f);
        desktop_slices();
    }
    reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    if(argc>2){
        FILE *f=fopen(argv[2],"rb");assert(f&&fread(first,1,sizeof first,f)==819200);fclose(f);
    }else{
        memcpy(first+4,"\x0a\x05\x02\x02",4);memcpy(first+20,"\x00\x80\x0c\x00",4);
    }
    buffered_get_test();reset_bus(&bus,&cpu,ram,rom,ROM_SIZE);
    if(argc!=2)assert(mount_floppy(first));
    clock_set(1797508800u);clock_poll(&bus);
    uint64_t ref=(1797508800ull+2208988800ull)*100;
    if(argc>1){
        for(unsigned i=0;i<START_STEPS;i+=4000)advance(&cpu,4000);
        assert(!bus.reason&&!bus.unmapped&&bus.mode==3&&bus.vid[56]==0xe000007a&&bus.high==HIGH+0x1ac);
        assert(soft_time()>=ref&&soft_time()<ref+3000);
        printf("RISC OS boot, RTC and desktop passed, ADF %s\n",disc?"present":"absent");
    }
    bus.live=1;
    if(argc>2){
        for(unsigned i=0;i<3;i++){
            trial(&bus,i);
            for(unsigned j=0;j<TEST_STEPS;j+=4000)advance(&cpu,4000);
        }
        assert(!bus.reason&&!bus.unmapped&&drive_reads&&!drive_errors);
    }
    if(argc>1){
        us=60000000;clock_poll(&bus);assert(soft_time()==ref+6000);
    }
    if(!disc){changed(0,0x48,0);assert(mount_floppy(first));changed(0,0x94,1);}
    unsigned seq=argc==2?1:0;
    changed(seq,0x11,seq);
    assert(!mount_floppy(second)&&disc==first);
    memcpy(second,first,sizeof second);second[700000]^=1;
    assert(mount_floppy(second)&&disc==second);
    changed(seq,0x94,seq+1);changed(seq+1,0x11,seq+1);
    puts("ARM2, keyboard, pointer and media changes passed");
}

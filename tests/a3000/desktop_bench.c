// SPDX-License-Identifier: GPL-3.0-only
// Build like platform.c with DISKS and supply RISC OS 3.11 and Elite ADF.
// Use identical 800-step budgets on both builds. CPU times exclude hashing
// and boot. They measure the host, not the RP2350.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <time.h>
#include "trial.h"
#include "drive.h"
static uint64_t time_us_64(void){return 0;}
#define CLOCK_TEST 1
#include "clock.c"
static Bus machine;
static Arm cpu;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4],fb[256][61],extra_pixels[256][20];
static uint8_t first[819200];
static atomic_bool game_mode;
#define publish_cursor(...) ((void)0)
#define update_game_palette(p) ((void)0)
#define update_desktop_palette(p) ((void)0)
#define service() ((void)0)
#include "render.inc"

static void point(int x,int y){
    machine.dx=2*(x-pointer_x(&machine));machine.dy=4*(pointer_y(&machine)-y);
}
static void double_click(unsigned i){
    if(i==900||i==1040||i==1180||i==1320)key(&machine,112,i==900||i==1180);
}
static void keystrip(unsigned phase,unsigned i){
    // Double-click Keystrip, wait for Draw, then drag the horizontal
    // scroll thumb across the document. Repaint starts on button release.
    if(!phase){
        if(!i)point(145,54);
        double_click(i);
    }
    if(phase==18){
        if(!i)point(130,175);
        if(i==1200)key(&machine,112,true);
    }
    if(phase>=19 && phase<=22 && !(i%500))machine.dx=12;
    if(phase==23 && !i)key(&machine,112,false);
}
static void window(unsigned phase,unsigned i){
    if(phase==1 && !(i%200)){machine.dx=8;machine.dy=24;}
    if(phase==2 && !i)key(&machine,112,true);
    if(phase==3 && !(i%200)){machine.dx=6;machine.dy=-6;}
    if(phase==4 && !i)key(&machine,112,false);
    if(phase==5){
        if(!i)point(380,96);
        if(i==1000||i==1160||i==1320||i==1480)key(&machine,112,i==1000||i==1320);
    }
    if(phase==7 && !(i%200)){machine.dx=10;machine.dy=-12;}
    if(phase==8){
        if(!i)key(&machine,112,true);
        if(i>=600 && !(i%200)){machine.dx=-8;machine.dy=-8;}
    }
    if(phase==9 && !i)key(&machine,112,false);
}
static void cli(unsigned phase,unsigned i){
    static const unsigned keys[]={12,65,41,68,48,71}; // F12, HELP, Return
    if(phase<6 && (i==0 || i==750))key(&machine,keys[phase],!i);
    if(phase==13 && (i==2000 || i==2750))key(&machine,71,i==2000);
}
static unsigned hash(const u32 *data,unsigned words){
    unsigned h=0;
    for(unsigned j=0;j<words;j++)h=h*33+data[j];
    return h;
}
int main(int argc,char **argv){
    assert(argc==4);
    FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==ROM_SIZE);fclose(f);
    f=fopen(argv[2],"rb");assert(f&&fread(first,1,sizeof first,f)==sizeof first);fclose(f);
    reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);assert(mount_floppy(first));
    clock_set(1797508800u);clock_poll(&machine);
    for(unsigned i=0;i<START_STEPS;i+=4000)advance(&cpu,4000);
    machine.live=1;
    for(int i=0;i<3;i++){trial(&machine,i);for(int j=0;j<1000;j++)advance(&cpu,4000);}
    machine.desktop_idle=1;
    static const unsigned durations[]={5000,8000,1500,10000,4500,5000,8000,8000,8000,4000,5000};
    bool draw=!strcmp(argv[3],"keystrip"),help=!strcmp(argv[3],"help");
    assert(draw || help || !strcmp(argv[3],"window"));
    unsigned phases=draw?30:help?16:11;
    for(unsigned j=0;j<phases;j++){
        unsigned count=draw?5000:help?4000:durations[j];
        unsigned slots=machine.slots,slow=stats.slow,rows=rendered;
        clock_t begin=clock();
        for(unsigned i=0;i<count;i++){
            if(draw)keystrip(j,i);else if(help)cli(j,i);else window(j,i);
            advance(&cpu,800);
            assert(!machine.reason&&!machine.unmapped&&!drive_errors);
            if(!(i%166))desktop((uint8_t*)ram);
        }
        double ms=(clock()-begin)*1000.0/CLOCKS_PER_SEC;
        unsigned screen=hash(&fb[0][0],sizeof fb/4);
        printf("%s %u %08x %08x %08x %08x %u %u %u %u %.3f\n",argv[3],j,
               hash(ram,RAM_SIZE/4),screen,cpu.r[15],cpu.psr,drive_reads,
               machine.slots-slots,rendered-rows,stats.slow-slow,ms);
        if(draw && j>=11)assert(drive_reads>=12);
        if(help && j==11)assert(machine.reg[0]==0x5a00);
        if(help && j==15)assert(!machine.reg[0]);
    }
}

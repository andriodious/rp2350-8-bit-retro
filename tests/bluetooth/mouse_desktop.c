// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "trial.h"
#include "drive.h"
#include "platform.h"
#include "presto_bluetooth.h"
#include "controller.h"
#include "radio.c"
static enum sd_prompt_state prompt;
enum sd_prompt_state sd_request_state(void){return prompt;}
static uint64_t time_us_64(void){return 0;}
#define CLOCK_TEST 1
#include "clock.c"
static Bus desktop_bus;
static Arm cpu;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4];
static uint8_t image[819200];
char mounted[76]="blank.adf";
bool live;
void machine_key(int code,bool down){machine_key_raw(code,down);}
void presto_bluetooth_frame(void){}
void controller_frame(void){}
void presto_bluetooth_setup_state(bool keyboard,bluetooth_setup_state_t *s){memset(s,0,sizeof *s);}
void commander_begin(bool on);
void mouse_start(void);
void mouse_packet(int,int,int);
extern uint32_t test_time;
static void tick(void){
    test_time+=20;radio_poll();
    for(int i=0;i<100;i++)advance(&cpu,4000);
}
static void send(int b,int x,int y){
    mouse_packet(b,x,y);tick();
}
static void hold(unsigned mask){
    send(mask,0,0);
    // A stationary two-button mouse may be silent throughout the chord window.
    if(mask==1||mask==2)tick();
}
static void check_chord(Bus *b,unsigned first,unsigned remaining){
    unsigned n=b->tail;
    if(first){
        send(first,0,0);
        assert(b->tail==n&&!held_mouse);
    }
    send(3,0,0);
    assert(b->tail==n+1&&b->queue[n&127]==113&&held_mouse==2);
    send(3,0,0);
    assert(b->tail==n+1);
    send(remaining,0,0);
    assert(b->tail==n+2&&b->queue[(n+1)&127]==(128|113)&&!held_mouse);
    // Holding the last switch past the chord window must not start Select or Adjust.
    tick();tick();send(0,0,0);tick();
    assert(b->tail==n+2&&!held_mouse);
}
int main(int argc,char **argv){
    assert(argc==3);
    FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
    f=fopen(argv[2],"rb");assert(f&&fread(image,1,sizeof image,f)==sizeof image);fclose(f);
    Bus *b=&desktop_bus;
    reset_bus(b,&cpu,ram,rom,ROM_SIZE);assert(mount_floppy_rw(image));
    clock_set(1797508800u);clock_poll(b);
    for(unsigned i=0;i<START_STEPS;i+=4000)advance(&cpu,4000);
    b->live=live=true;mouse_start();
    assert(!drive_reads);
    for(int i=0;i<5;i++)send(0,-118,88);
    send(0,0,2);
    printf("pointer %d,%d\n",pointer_x(b),pointer_y(b));
    assert(pointer_x(b)==25 && pointer_y(b)==238);
    mouse_packet(1,0,0);mouse_packet(0,0,0);
    send(0,0,0);send(0,0,0);
    for(int i=0;i<2500;i++)advance(&cpu,4000);
    assert(drive_reads>=3 && !drive_errors && !drive_writes && !b->reason);
    f=fopen("out/mouse-frame","wb");assert(f&&fwrite(ram,1,81920,f)==81920);fclose(f);
    uint8_t title[1100];
    for(unsigned y=0;y<20;y++)memcpy(title+55*y,(uint8_t*)ram+y*320+20,55);
    // Drag the Filer title bar right by 60 desktop pixels, then release.
    send(0,104,-120);send(0,0,-120);send(0,0,-120);send(0,0,-120);
    send(0,0,-120);send(0,0,-120);send(0,0,-120);send(0,0,-90);
    assert(pointer_x(b)==77 && pointer_y(b)<=6);
    hold(1);send(1,20,0);send(1,100,0);send(0,0,0);
    for(int i=0;i<1000;i++)advance(&cpu,4000);
    f=fopen("out/mouse-drag","wb");assert(f&&fwrite(ram,1,81920,f)==81920);fclose(f);
    assert(pointer_x(b)==137 && !held_mouse);
    for(unsigned y=0;y<20;y++)assert(!memcmp(title+55*y,(uint8_t*)ram+y*320+50,55));
    check_chord(b,0,0);
    for(unsigned first=1;first<=2;first++)
        for(unsigned remaining=1;remaining<=2;remaining++)
            check_chord(b,first,remaining);
    // A physical middle switch and the chord share exactly the same Menu key.
    const unsigned masks[]={1,2,4,3};
    for(unsigned i=0;i<sizeof masks/sizeof masks[0];i++){
        unsigned mask=masks[i],k=mask==1?112:mask==2?114:113;
        unsigned n=b->tail;
        hold(mask);assert(b->tail==n+1&&b->queue[n&127]==k);
        panel_key(k,true);send(0,0,0);assert(b->tail==n+1);
        panel_key(k,false);assert(b->tail==n+2&&b->queue[(n+1)&127]==(128|k));
        assert(arc_plugin_button(k,true));hold(mask);assert(arc_plugin_button(k,false));
        assert(b->tail==n+3);send(0,0,0);assert(b->tail==n+4);
        machine_key_raw(k,true);hold(mask);machine_key_raw(k,false);send(0,0,0);
        assert(b->tail==n+6);
    }
    // Prompt has been requested but the next OSD frame is not visible yet.
    prompt=SD_PROMPT_INSERT;
    int before_x=b->dx,before_y=b->dy;
    unsigned before_tail=b->tail;
    machine_controller(0,0,0,0,false);
    machine_key_raw(12,true);
    mouse_packet(3,30,40);poll_mouse();
    assert(b->dx==before_x && b->dy==before_y && b->tail==before_tail && !held_mouse);
    mouse_packet(0,0,0);poll_mouse();
    prompt=SD_PROMPT_IDLE;
    int x=pointer_x(b),y=pointer_y(b);
    osd_open=true;send(1,20,20);osd_open=false;send(0,0,0);
    assert(x==pointer_x(b)&&y==pointer_y(b)&&!held_mouse);
    unsigned n=b->tail;
    send(3,0,0);assert(held_mouse==2);
    osd_open=true;tick();assert(!held_mouse);
    osd_open=false;send(2,0,0);tick();send(0,0,0);tick();
    assert(b->tail==n+2&&b->queue[n&127]==113&&b->queue[(n+1)&127]==(128|113));
    // Hold Menu on entry and simulate a full IOC queue during the pause.
    // Further clicks there must not replay after the owed release.
    for(unsigned prior=0;prior<2;prior++){
        if(prior){send(3,0,0);assert(held_mouse==2);}
        unsigned tail=b->tail;
        b->tail=b->head+126;
        osd_open=true;
        mouse_packet(0,0,0);mouse_packet(1,0,0);mouse_packet(3,0,0);mouse_packet(0,0,0);
        poll_mouse();
        assert(b->tail==b->head+126&&held_mouse==prior*2);
        b->tail=tail;osd_open=false;
        poll_mouse();poll_mouse();poll_mouse();
        assert(b->tail==tail+prior&&!held_mouse);
        if(prior)assert(b->queue[tail&127]==(128|113));
    }
    assert(!b->reason&&!drive_errors&&!drive_writes);
    puts("RISC OS desktop opened floppy. Three buttons, middle chord, ownership and pause passed.");
}

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "controller.h"
#include "machine_if.h"
#include "mouse_input.h"
static bool keys[256],fire[2];
static unsigned dirs[2];
void machine_key_raw(int code,bool down){assert(code>=0&&code<256);keys[code]=down;}
void machine_controller(unsigned port,uint16_t x,uint16_t y,unsigned d,bool f){
    assert(port==1||port==2);dirs[port-1]=d;fire[port-1]=f;
}
void machine_key_sdl(uint32_t code,bool down){machine_key(code==225||code==229?0:(int)code,down);}
static bool connected=true,enabled=true,valid=true;
static uint32_t now(void){return 0;}
static MouseSample next;
static bool pending;
bool mouse_take(MouseSample *s,bool accept){
    if(!pending)return false;
    pending=false;*s=accept?next:(MouseSample){0};return true;
}
#include "mouse_router.inc"
#include "usb_lab.h"
static uint32_t us=0xfffffff0u;
uint32_t time_us_32(void){return us;}
int main(void){
    MouseSample m;
    connected=false;
    assert(lab_input("mouse -7 3 0"));
    assert(mouse_read(&m,true)&&m.x==-7&&m.y==3&&!m.buttons&&mouse_active());
    us+=100001u;assert(!mouse_active());
    assert(lab_input("mouse 1 0 0")&&mouse_read(&m,true));
    mouse_read(&m,false);assert(!mouse_active());
    connected=true;
    assert(!lab_input("key 4 1 bad")&&!lab_input("key 256 1")&&!lab_input("mouse 0 - 1"));
    assert(!lab_input("joy -32768 0 0")&&!lab_input("mouse 0 0 8"));
    assert(!lab_input("key 99999999999999999 0"));
    assert(lab_input("key 225 1")&&lab_input("key 229 1"));
    assert(lab_input("key 225 0")&&keys[0]);
    machine_key(0,true);
    assert(lab_input("release")&&keys[0]);
    machine_key(0,false);assert(!keys[0]);
    uint8_t held[32]={16};
    controller_bluetooth_keyboard(held);
    assert(lab_input("key 4 1"));
    memset(held,0,sizeof held);controller_bluetooth_keyboard(held);assert(keys[4]);
    assert(lab_input("mouse 20 8 1")&&lab_input("mouse 0 0 0"));
    next=(MouseSample){2,-2,2};pending=true;
    assert(mouse_read(&m,true)&&m.x==22&&m.y==6&&m.buttons==3);
    assert(mouse_read(&m,true)&&m.buttons==2);
    assert(lab_input("joy 32767 -32767 1"));
    controller_frame();
    int port=MACHINE_A3000?0:1;
    assert(dirs[port]==9 && fire[port]);
    if(MACHINE_A3000)assert(keys[112]);
    us+=1500001u;controller_frame();
    assert(!keys[4]&&!keys[112]&&!fire[port]&&!dirs[port]);
    for(int i=0;i<4;i++)assert(lab_input("mouse 1 0 1"));
    assert(!lab_input("mouse 1 0 1"));
    assert(lab_input("release")&&!lab_mouse_active());
    assert(lab_input("key 4 1"));
    controller_menu_capture(true);controller_frame();
    assert(!keys[4]&&!lab_input("key 5 1"));
    puts("Input isolation, validation, queue, menu and timer wrap OK");
}
void arc_pad(bool menu,bool back){}

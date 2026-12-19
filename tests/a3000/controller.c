// Shared mapping and key ownership with A3000 defaults.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "controller.h"
#include "machine_if.h"
#include "platform_keys.h"
static bool keys[128],menu,back;
static uint16_t mx,my;
void machine_key_raw(int code,bool down){
    assert(code>=0&&code<128);
    keys[code]=down;
}
void machine_key_sdl(uint32_t hid,bool down){machine_key(matrix(hid),down);}
void arc_pad(bool m,bool b){menu=m;back=b;}
void machine_controller(unsigned port,uint16_t x,uint16_t y,unsigned directions,bool fire){
    assert(port==1&&!fire);mx=x;my=y;
}
int main(void){
    int16_t axes[4]={32767,32767};int32_t buttons[8]={1,1,0,1};
    controller_input(true,axes,0,buttons,true);controller_frame();
    assert(mx<32768&&my>32768&&menu&&back);
    for(int i=0;i<128;i++)assert(keys[i]==(i>=112&&i<=114));
    controller_menu_capture(true);controller_frame();
    for(int i=0;i<128;i++)assert(!keys[i]);
    controller_menu_capture(false);controller_frame();assert(!keys[112]);
    controller_input(false,(int16_t[4]){0},0,(int32_t[8]){0},false);controller_frame();
    assert(!back&&!menu);
    uint8_t usages[32]={1<<4},map[64]={4,12};
    controller_bluetooth_keyboard(usages);assert(keys[60]);
    machine_key(60,true);memset(usages,0,sizeof usages);
    controller_bluetooth_keyboard(usages);assert(keys[60]);
    machine_key(60,false);assert(!keys[60]);
    controller_keyboard_map_set(map);usages[0]=1<<4;
    controller_bluetooth_keyboard(usages);assert(keys[12]&&!keys[60]);
    assert(controller_config("1 1 0 20 0 0 -1 -1 -1 -1 112 114 -1 113 -1 -1 -1 -1 60")==400);
    puts("A3000 controller defaults, Menu reservation, capture and input ownership passed");
}

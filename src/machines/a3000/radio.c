// SPDX-License-Identifier: GPL-3.0-only
// Host, discovery, bonding and reconnect are owned by the Presto board.
#include <stdio.h>
#include "pico/stdlib.h"
#include "controls.h"
#include "controller.h"
#include "machine_if.h"
#include "presto_bluetooth.h"
#include "platform.h"

bool osd_open,menu_edge;
unsigned connected,remembered,err,reports;
static bluetooth_setup_state_t state[2];


void arc_pad(bool menu,bool back){
    static bool previous;
    if(menu&&!previous)menu_edge=true;
    previous=menu;(void)back;
}
void machine_key_sdl(uint32_t usage,bool down){
    int code=matrix(usage);
    if(code>=0)machine_key(code,down);
}
static bool physical[128],panel[128],plugin[128];
static void deliver(int code,bool down,bool *source,bool *other){
    if(code<0||code>=128||!live||source[code]==down)return;
    source[code]=down;
    if(!other[code] && !plugin[code])key(active,code,down);
}
void machine_key_raw(int code,bool down){deliver(code,down,physical,panel);}
void panel_key(int code,bool down){deliver(code,down,panel,physical);}
void machine_controller(unsigned port,uint16_t x,uint16_t y,unsigned directions,bool fire){
    (void)port;(void)directions;(void)fire;
    if(!live||osd_open||menu_edge)return;
    // Keep the D-pad precise while retaining quadratic stick acceleration.
    int dx=speed((32768-(int)x)*100/32767,0);
    int dy=speed(((int)y-32768)*100/32767,0);
    if(active->dx<128&&active->dx> -128)active->dx+=dx;
    if(active->dy<128&&active->dy> -128)active->dy+=dy;
}
static void refresh(void){
    presto_bluetooth_setup_state(false,&state[0]);
    presto_bluetooth_setup_state(true,&state[1]);
    connected=state[0].connected+state[1].connected;
    remembered=state[0].remembered+state[1].remembered;
    reports=state[0].reports+state[1].reports;
}
void radio_poll(void){
    static unsigned next,status_at;
    unsigned now=time_us_32();
    if(next && (int32_t)(now-next)<0)return;
    next=now+20000;
    presto_bluetooth_frame();
    controller_frame();
    if(!status_at || (int32_t)(now-status_at)>=0){refresh();status_at=now+250000;}
}

// Independent ownership so unloading a plugin never releases a real key.
void arc_plugin_key(int row,int col,bool down){
    if(!live || (unsigned)row>=7 || (unsigned)col>=16)return;
    unsigned k=row*16+col;
    if(k>=104 || plugin[k]==down || (down && active->tail-active->head>=100))return;
    plugin[k]=down;
    if(!panel[k] && !physical[k])key(active,k,down);
}
bool arc_plugin_button(unsigned k,bool down){
    if(!live || k<112 || k>114)return false;
    if(plugin[k]==down)return true;
    if(down && (physical[k]||panel[k]||active->tail-active->head>=100))return false;
    if(!down && !physical[k] && !panel[k] && active->tail-active->head>=128)return false;
    plugin[k]=down;
    if(!panel[k] && !physical[k])key(active,k,down);
    return true;
}
void arc_release_plugin_keys(void){
    extern void commander_begin(bool);commander_begin(false);
    for(unsigned k=112;k<=114;k++)if(plugin[k])arc_plugin_button(k,false);
    for(unsigned k=0;k<104;k++)if(plugin[k])arc_plugin_key(k>>4,k&15,false);
}

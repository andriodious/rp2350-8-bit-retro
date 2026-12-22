// SPDX-License-Identifier: GPL-3.0-only
// Host, discovery, bonding and reconnect are owned by the Presto board.
#include <stdio.h>
#include "pico/stdlib.h"
#include "controls.h"
#include "controller.h"
#include "machine_if.h"
#include "presto_bluetooth.h"
#include "platform.h"
#include "mouse_input.h"
#include "sd_request.h"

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
static unsigned held_mouse;
static bool mouse_down(unsigned k){return k>=112 && k<=114 && (held_mouse&(1u<<(k-112)));}
static bool physical[128],panel[128],plugin[128];
static void deliver(int code,bool down,bool *source,bool *other){
    if(code<0||code>=128||!live||source[code]==down)return;
    if(down && sd_request_state()!=SD_PROMPT_IDLE)return;
    source[code]=down;
    if(!other[code] && !plugin[code] && !mouse_down(code))key(active,code,down);
}
void machine_key_raw(int code,bool down){deliver(code,down,physical,panel);}
void panel_key(int code,bool down){deliver(code,down,panel,physical);}
void machine_controller(unsigned port,uint16_t x,uint16_t y,unsigned directions,bool fire){
    (void)port;(void)directions;(void)fire;
    if(!live||osd_open||menu_edge||sd_request_state()!=SD_PROMPT_IDLE)return;
    // Keep the D-pad precise while retaining quadratic stick acceleration.
    int dx=speed((32768-(int)x)*100/32767,0);
    int dy=speed(((int)y-32768)*100/32767,0);
    if(active->dx<128&&active->dx> -128)active->dx+=dx;
    if(active->dy<128&&active->dy> -128)active->dy+=dy;
}
#if PRESTO_MOUSE_ROUTER
#define poll_sample mouse_read
#else
#define poll_sample mouse_take
#endif
static void poll_mouse(void){
    static bool release_pending;
    MouseSample s;
    if(!live)return;
    const bool paused=osd_open||menu_edge||sd_request_state()!=SD_PROMPT_IDLE;
    // A paused guest cannot drain the IOC queue. Discard overlay gestures
    // immediately, but deliver any owed release once there is space.
    if(paused){
        (void)poll_sample(&s,false);
        release_pending=held_mouse!=0;
    }
    if(active->tail-active->head>125)return;
    if(release_pending){
        s=(MouseSample){0};
        release_pending=false;
    }else if(paused||!poll_sample(&s,true))return;
    // USB HID button order is left, right, middle. Acorn uses Select, Menu, Adjust.
    unsigned mask=(s.buttons&1)|((s.buttons&4)>>1)|((s.buttons&2)<<1);
    for(unsigned i=0;i<3;i++){
        unsigned k=112+i;
        if(((mask^held_mouse)&(1u<<i))&&!physical[k]&&!panel[k]&&!plugin[k])
            key(active,k,(mask&(1u<<i))!=0);
    }
    held_mouse=mask;
    // Bound the backlog if the guest disables mouse reporting.
    if(s.x){int x=active->dx+s.x;active->dx=x>2047?2047:x< -2047?-2047:x;}
    if(s.y){int y=active->dy-s.y;active->dy=y>2047?2047:y< -2047?-2047:y;}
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
    poll_mouse();
    if(!status_at || (int32_t)(now-status_at)>=0){refresh();status_at=now+250000;}
}

// Independent ownership so unloading a plugin never releases a real key.
void arc_plugin_key(int row,int col,bool down){
    if(!live || (unsigned)row>=7 || (unsigned)col>=16)return;
    unsigned k=row*16+col;
    if(k>=104 || plugin[k]==down || (down && active->tail-active->head>=100))return;
    plugin[k]=down;
    if(!panel[k] && !physical[k] && !mouse_down(k))key(active,k,down);
}
bool arc_plugin_button(unsigned k,bool down){
    if(!live || k<112 || k>114)return false;
    if(plugin[k]==down)return true;
    if(down && (mouse_down(k)||physical[k]||panel[k]||active->tail-active->head>=100))return false;
    if(!down && !physical[k] && !panel[k] && active->tail-active->head>=128)return false;
    plugin[k]=down;
    if(!panel[k] && !physical[k] && !mouse_down(k))key(active,k,down);
    return true;
}
void arc_release_plugin_keys(void){
    extern void commander_begin(bool);commander_begin(false);
#ifdef A3000_LIVE_LOG
    extern void pl_live_cancel(void);pl_live_cancel();
#endif
    for(unsigned k=112;k<=114;k++)if(plugin[k])arc_plugin_button(k,false);
    for(unsigned k=0;k<104;k++)if(plugin[k])arc_plugin_key(k>>4,k&15,false);
}

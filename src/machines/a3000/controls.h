#pragma once
#include "bus.h"
extern unsigned connected,reports,err;
void panel_key(int,bool);
void radio_poll(void);
static inline int speed(int v,int dead){
    if(!v)return 0;
    int d=(v<0?-v:v)-dead;
    if(d<=0)return 0;
    int n=1+12*d*d/((100-dead)*(100-dead));
    return v<0?-n:n;
}
#include "platform_keys.h"
extern bool osd_open,menu_edge;
// Original Nimbus HID button usages A, B, X, Y. RISC OS Select, Menu, Adjust.
static inline int mouse_mask(unsigned u){
    return u==1?1:u==4?2:u==2?4:0;
}
static inline int mouse_vertical(int pad,int y,int dead){
    return pad?!!(pad&1)-!!(pad&2):speed(y,dead);
}
extern unsigned remembered;

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "mouse_input.h"
typedef struct {int x,y; unsigned pins; bool live;} Amx;
static inline int mouse_limit(int v,int max){return v>max?max:v< -max?-max:v;}
static inline void amx_add(Amx *a,MouseSample s,bool active){
    if(!active){*a=(Amx){0,0,255,false};return;}
    a->live=true;
    a->x=mouse_limit(a->x+s.x,128);
    a->y=mouse_limit(a->y-s.y,128);
    a->pins=(a->pins&3)| (0xe0 ^ ((s.buttons&1)<<5 | (s.buttons&4)<<4 | (s.buttons&2)<<6));
}
// Never change direction underneath an unacknowledged edge.
static inline unsigned amx_step(Amx *a,unsigned flags,unsigned pcr){
    unsigned edge=0;
    if(pcr&128){a->x=a->y=0;return 0;}
    if(a->x && !(flags&16)){
        a->pins=(a->pins&~1u)|(a->x>0);
        a->x+=a->x>0?-1:1;edge|=16;
    }
    if(a->y && !(flags&8)){
        a->pins=(a->pins&~2u)|((a->y>0)<<1);
        a->y+=a->y>0?-1:1;edge|=8;
    }
    return edge;
}
typedef struct {int dx,dy; unsigned x,y,buttons; bool live;} Pots;
static inline void pots_update(Pots *p,MouseSample s,bool active){
    p->live=active;p->buttons=active?s.buttons:0;
    p->dx=active?mouse_limit(p->dx+s.x,96):0;
    p->dy=active?mouse_limit(p->dy-s.y,96):0;
    int x=mouse_limit(p->dx,15),y=mouse_limit(p->dy,15);
    p->x=(p->x+x)&63;p->y=(p->y+y)&63;
    p->dx-=x;p->dy-=y;
}
static inline unsigned pots_switches(const Pots *p){
    return 255 ^ (((p->buttons&1)<<4)|((p->buttons&2)>>1));
}
static inline unsigned pots_read(const Pots *p,unsigned reg,unsigned mux,unsigned fallback){
    return p->live&&(mux&64)?((reg==25?p->x:p->y)<<1):fallback;
}

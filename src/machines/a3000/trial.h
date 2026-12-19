#pragma once
#include "controls.h"
enum {START_STEPS=140000000, TEST_STEPS=4000000};
static void trial(Bus*b,unsigned stage){
    if(stage==0){b->dx=-590;b->dy=-442;}
    if(stage==1||stage==2)key(b,112,stage==1);
}
static inline int pointer_x(Bus*b){return (int)((b->vid[38]>>13)&2047)-234;}
static inline int pointer_y(Bus*b){return (int)((b->vid[46]>>14)&1023)-37;}
// Reproduce the Configure launch and open its icon-bar window without saving any settings.
enum {CONFIG_SLICES=18000};
static void config_input(Bus*b,unsigned i){
    if(i==0){b->dx=618;b->dy=840;}
    if(i==600||i==760||i==900||i==1060)key(b,112,i==600||i==900);
    if(i==9500){b->dx=394;b->dy=-844;}
    if(i==10400||i==10600)key(b,112,i==10400);
}

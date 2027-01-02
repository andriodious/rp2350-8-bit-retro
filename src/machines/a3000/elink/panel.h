#pragma once
#include <stdint.h>
typedef struct {
    const char *wifi;
    unsigned requests,age,seconds;
    uint8_t scenario,hits,buttons,front,rear,energy,damage,wear,result,valid;
    int8_t x,y,u,v;
    unsigned tick;
    uint8_t back;  // local UI only, never part of the peer packet
    uint8_t link,pad;
#ifdef LINK_SCAN
    uint8_t nav[33],tracked;
#endif
#ifdef LINK_SCORE
#ifdef LINK_HYPER
    unsigned solo,offer,vote;
#endif
    unsigned paused,waiting,by,confirm,ended,ack,connected;
    unsigned suffix[2],points[2],loss[2],team;
#endif
} Panel;
void render(uint32_t fb[240][61],const Panel *s);

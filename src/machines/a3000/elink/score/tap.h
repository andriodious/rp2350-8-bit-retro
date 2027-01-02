#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {unsigned button;uint32_t start;bool sent;} TapGuard;
static unsigned action_tap(TapGuard *g,bool first,unsigned x,unsigned y,uint32_t now){
 unsigned b=y>=322&&y<372&&x>=12&&x<468?(x<234?1:x>=246?2:0):0;
#ifdef LINK_RALLY
 if(y>=322&&y<372&&x>=12&&x<468)b=x<156?1:x>=324?2:x>=168&&x<312?3:0;
#endif
 if(first){*g=(TapGuard){b,now,false};return 0;}
 if(g->button!=b)g->button=0;
 if(!g->button||g->sent||now-g->start<40||now-g->start>500)return 0;
 g->sent=true;return b;
}

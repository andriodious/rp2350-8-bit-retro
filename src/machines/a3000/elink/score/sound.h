#pragma once
#include <stdbool.h>
#include <stdint.h>
void audio_get(bool *,unsigned *);
void audio_set(int,int);
typedef struct { unsigned action; } LinkGesture;
// Latch the initial hit. A volume drag cannot mute or toggle the cockpit.
static bool sound_touch(LinkGesture *g,bool first,bool status,unsigned x,unsigned y){
 if(first){
  g->action=!status||y<382?0:y>=434?2:x<182?1:3;
  if(g->action==1){
   bool on;unsigned level;
   audio_get(&on,&level);audio_set(!on,-1);
  }
 }
 if(g->action==2)audio_set(-1,x<=20?0:x>=460?100:(int)(x-20)*100/440);
 return g->action!=0;
}

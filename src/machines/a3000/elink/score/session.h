#pragma once
#include <stdbool.h>
#include <stdint.h>
// Newest pause epoch wins. Votes are local, retained until the next pause.
// End is terminal for this boot. Repeated packets carry the acknowledgement.
typedef struct {uint32_t epoch,ready,ended;} SessionWire;
typedef struct {SessionWire wire;bool confirm,blocked,ack;unsigned by;} Session;
static void session_step(Session *s,unsigned me,SessionWire p,bool fresh,unsigned button){
 SessionWire *w=&s->wire;
 if(fresh&&p.ended&&p.ended<=2){
  if(!w->ended||p.ended<w->ended)w->ended=p.ended;
  s->ack=p.ended==w->ended;
 }
 if(w->ended){s->blocked=true;s->confirm=false;return;}
 if(fresh&&p.epoch>w->epoch){
  w->epoch=p.epoch;w->ready=0;s->by=(p.epoch&1)+1;
 }
 bool agreed=fresh&&w->epoch==p.epoch&&p.ready&&w->ready;
 bool paused=w->epoch&&!agreed;
 if(button==2&&s->confirm){
  w->ended=me;s->blocked=true;s->confirm=false;return;
 }
 if(button==1&&s->confirm){s->confirm=false;button=0;}
 if((button&&!paused)||(!fresh&&!s->blocked)){
  w->epoch=(w->epoch&~1u)+2+me-1;
  s->by=me;w->ready=0;paused=true;
 }else if(button==1&&fresh&&paused)w->ready=1;
 if(button==2){s->confirm=true;w->ready=0;}
 s->blocked=paused||s->confirm;
}

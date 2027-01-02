#pragma once
#include <stdint.h>
#include <stdbool.h>
// The ten words are also appended to GET1. Each boot binds to one peer.
typedef struct {
 uint32_t boot,echo,ack,epoch,phase,vote,age,rx_age,reject,tx_error;
} Jump;
enum {PAIRED,SOLO,COUNTDOWN,STAGED};
static Jump jump;
static unsigned echoed,ack_time,stable_since,departure,count_start,bound_boot;
#ifdef LINK_REGROUP
static unsigned restore_seq,restore_ms,staged_at,stage_wait,stage_count;
#endif
static bool tracking,stable,isolated,regroup_offer;

#ifdef LINK_CONTINUITY
#ifndef LINK_CONTACT_MS
#define LINK_CONTACT_MS 650u
#endif
// Presentation and lock continuity only. Keep isolated true for damage and new input.
static bool hold_contact;
static bool contact_hidden(void){return isolated&&!hold_contact;}
#else
#define contact_hidden() (isolated)
#endif
static void depart(unsigned now,unsigned epoch){
 if(!jump.phase)departure=now;
 jump.epoch=epoch;jump.phase=SOLO;jump.vote=0;
 stable=false;regroup_offer=false;
}
// Never use receipt alone to release the isolation barrier.
static bool step_jump(unsigned now,bool fresh,const Jump *p,bool vote,bool paused){
#ifdef LINK_CONTINUITY
 hold_contact=false;
#endif
 if(!tracking){tracking=true;ack_time=now;}
 jump.age=now-ack_time;
 bool recent=fresh&&jump.age<250&&jump.rx_age<250;
 if(fresh&&p->epoch>jump.epoch)depart(now,p->epoch);
 if(!jump.phase&&(!fresh||jump.age>=1200||jump.rx_age>=1200))
  depart(now,jump.epoch+1);
#ifdef LINK_REGROUP
 // Both processors may be copying their RAM checkpoints at once. Stay
 // isolated until the peer acknowledges our first post-copy transmission.
 if(!paused&&jump.phase>=COUNTDOWN&&now-count_start>=2500){
  bool staged=jump.phase==STAGED;
  bool timed_out=staged?now-staged_at>=1800:now-count_start>=4600;
  if(timed_out){depart(now,jump.epoch+1);isolated=true;return false;}
  if(!recent||(staged&&(int32_t)(echoed-restore_seq)<0)){
   isolated=true;return false;
  }
 }
#endif
 // Preserve recovery progress through short bursts, never permission to
 // fly or vote on stale data. A real timeout still invalidates the handshake.
 if(!paused&&!recent&&fresh&&jump.phase&&jump.age<1100&&jump.rx_age<1100){
  regroup_offer=false;isolated=true;return false;
 }
 if(!recent||paused){
  stable=false;
  if(jump.phase>=COUNTDOWN||jump.vote)depart(now,jump.epoch+1);
  jump.vote=0;
 }else if(!stable){stable=true;stable_since=now;}
 regroup_offer=jump.phase==SOLO&&stable&&now-stable_since>=2000&&p->epoch==jump.epoch;
 if(regroup_offer&&vote)jump.vote=1;
 bool reset=false;
 if(jump.phase&&p->epoch==jump.epoch&&recent&&!paused){
  if(jump.phase==SOLO&&jump.vote&&p->vote){
   jump.phase=COUNTDOWN;count_start=now;
  }
  if(jump.phase==COUNTDOWN&&now-count_start>=3000&&p->phase>=COUNTDOWN){
   jump.phase=STAGED;reset=true;
#ifdef LINK_REGROUP
   staged_at=now;stage_count++;
#endif
  }else if(jump.phase==STAGED&&(p->phase==STAGED||p->phase==PAIRED)){
#ifdef LINK_REGROUP
   stage_wait=now-staged_at;
#endif
   jump.phase=PAIRED;jump.vote=0;
  }
 }
#ifdef LINK_CONTINUITY
 hold_contact=!recent&&fresh&&!paused&&!jump.phase&&!p->phase&&jump.epoch==p->epoch&&
              jump.age<LINK_CONTACT_MS&&jump.rx_age<LINK_CONTACT_MS;
#endif
 isolated=jump.phase||!recent||p->phase||jump.epoch!=p->epoch;
 return reset;
}

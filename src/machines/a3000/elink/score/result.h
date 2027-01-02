#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
typedef struct {uint32_t event,started;unsigned lost,attacker;} LinkResult;
// Only an authoritative, attributed combat event can credit the other pilot.
// Ordinary telemetry (loss counters, missing contacts, resets) is insufficient.
static inline bool result_start(LinkResult *r,uint32_t event,unsigned lost,unsigned attacker,uint32_t now){
 if(!event||event<=r->event||lost<1||lost>2||attacker>2||lost==attacker)return false;
 *r=(LinkResult){event,now,lost,attacker};return true;
}
static inline bool result_text(const LinkResult *r,unsigned pilot,uint32_t now,char line[40]){
 uint32_t dt=now-r->started;
 line[0]=0;
 if(!r->event||dt>=4000||dt<1000)return false;
 if(pilot==r->lost)snprintf(line,40,"SHIP DESTROYED / RESPAWN IN %u",4-dt/1000);
 else if(pilot==r->attacker)snprintf(line,40,"RIGHT ON COMMANDER!");
 return line[0]!=0;
}

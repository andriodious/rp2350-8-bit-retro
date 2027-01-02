#pragma once
#include <stdint.h>
static uint32_t combat_ms,shield_until,defender_until;
static bool local_guard,remote_guard;
static unsigned remaining(bool enabled,uint32_t end){
 int32_t left=(int32_t)(end-combat_ms);
 return enabled&&left>0&&left<=2000?(unsigned)left:0;
}
static void protect(void){local_guard=true;shield_until=combat_ms+2000;}
static void peer_guard(unsigned duration){
 remote_guard=duration>0&&duration<=2000;
 defender_until=combat_ms+duration;
}
static void reset_guards(void){local_guard=remote_guard=false;}

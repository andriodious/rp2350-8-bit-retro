// Three-second renewable lease. Nimbus always takes precedence.
static bool bot_requested,soak;
static unsigned bot_stage,bot_start,bot_fired,bot_defended;
static unsigned bot_buttons(bool enabled){
 if(!enabled)return 0;
 if(bot_stage!=stage_count){bot_start=frame;bot_stage=stage_count;}
 if(isolated||session.blocked||status_view)return 0;
 if(soak&&!(peer.flags&32))return 0;
 unsigned age=frame-bot_start;
 if(soak){
  // Four passes per cycle: B and A launch into pre-armed ECM, then unprotected.
  bool shooter=((bot_stage&1)?239:21)==ROLE;
  bool protected_pass=((bot_stage-1)%4)<2;
  if(!bot_stage||age>100)return 0;
  if(!shooter&&protected_pass&&age>=12&&bot_defended!=bot_stage){
   bot_defended=bot_stage;return 64;
  }
  if(!shooter)return 0;
 }else if(opponent.active&&bot_defended!=opponent.launches){
  bot_defended=opponent.launches;return 64;
 }
 if(bot_stage&&bot_fired!=bot_stage&&age>=35&&age<75){
  bot_fired=bot_stage;return 16;
 }
 return 0;
}

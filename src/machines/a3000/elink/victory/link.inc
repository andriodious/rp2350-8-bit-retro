// Repeated cumulative lethal-hit counters survive lost and reordered datagrams.
static unsigned remote_deaths,contact_losses;
static bool finish_hold;
static int center_x,center_y;
static void begin_result(unsigned loser,unsigned now){
 if(finish_active)return;
 finish_accept(finish.event+1,loser,now);
 if(!finish_active)return;
#ifdef LINK_CUES
 extern void link_cue(bool);
 link_cue(loser==(ROLE==21?1:2));
#endif
 const int32_t *v=sweep.view[ROLE==239].ship;
 center_x=v[2]>0?160+184LL*v[0]/v[2]:-512;
 center_y=v[2]>0?100+184LL*v[1]/v[2]:-512;
 requested=0;
 shoulder_input(0,false);
 reset_guards();remote_pending=false;
}
static void update_result(unsigned now){
 if(peer.deaths!=remote_deaths){
  remote_deaths=peer.deaths;
#ifdef LINK_CONTINUITY
  // The first packet of a new burst can carry a lethal event while
  // isolated still describes the previous tick. Use current packet state.
  if(playing&&!session.blocked&&peer.showing&&!jump.phase&&!peer.net.phase&&
     jump.epoch==peer.net.epoch&&seen&&now-received<250)
   begin_result(ROLE==21?2:1,now);
#else
  if(playing&&!isolated)begin_result(ROLE==21?2:1,now);
#endif
 }
 if(finish_active&&now-finish.started>=4000){
  if(defeated){defeated=0;recover_guest();}
  finish_active=false;
 }
 local.showing=finish_active;
 finish_hold=finish_active||(seen&&now-received<1200&&peer.showing);
}

#include "colour.h"
#include "../speed/buttons.h"
#ifdef LINK_SYNC
#include "../sync/project.h"
#ifdef LINK_SCORE
#include "../score/session.h"
#include "boot_button.h"
static boot_button_t link_boot;
static bool link_boot_press(unsigned now){
 return boot_button_press(&link_boot,!gpio_get(BOARD_BOOT_BUTTON_PIN),now);
}
static Session session;
static unsigned session_button;
static bool session_visible;
bool link_controls_shown(void){return session_visible;}
bool link_action(unsigned x,unsigned y){
 if(!session_visible||y<316||y>=382)return false;
#ifdef LINK_RALLY
 if(!state.paused&&!state.confirm&&!state.solo&&state.connected){
  if(x>=12&&x<468)session_button=x<156?1:x>=324?2:x>=168&&x<312?3:0;
  return true;
 }
#endif
 if(x<234||x>=246)session_button=x<234?1:2;
 return true;
}
#endif
static unsigned updated_rows;
#include "../sync/trace.h"
#endif
extern bool link_load_sd(uint8_t *,uint8_t *);
static ip_addr_t other;
static u16_t peer_port=49221;
typedef struct {
 uint32_t magic,role,seq,frame,flags,error,rx,mode;
 int32_t pose[12];
 World encounter;
 unsigned shots,recoveries,knockouts;
#ifdef LINK_SYNC
 Sweep snapshot;
#endif
#ifdef LINK_SCORE
 SessionWire control;
 unsigned station,score[2];
#endif
#ifdef LINK_HYPER
 Jump net;
#ifdef LINK_REGROUP
 unsigned stats[16];
#endif
#endif
#ifdef LINK_ORDNANCE
 Weapons weapons;
#ifdef LINK_SHIELD
 unsigned guard_ms;
#endif
#endif
#ifdef LINK_FINISH
 unsigned deaths,showing,missing;
#endif
} Packet;
#ifdef LINK_SCORE
#include "../score/address.h"
#endif
// Both roles use the same physical-play wire format. No diagnostic command channel.
_Static_assert(sizeof(Packet)==396,"Link packet format");
static Packet local,peer;
static unsigned requested,slow_until;
static bool prompted;
static unsigned received,lease;
#ifdef LINK_HYPER
static unsigned gap_start;
static bool gap_active,gap_used;
#endif
static bool joined,status_view=true,playing,seen;
// A valid packet after a delivery gap can bring one regular heartbeat
// forward. Never synthesize an ACK or extend the contact deadline.
static bool echo_pending;
static uint32_t echo_at;
static bool expedite_echo(uint32_t now, uint32_t due){
 if(!echo_pending)return false;
 echo_pending=false;
 uint32_t wait=due-now;
 if(wait<8u || wait>29u || now-echo_at<250u)return false;
 echo_at=now;
 return true;
}
#ifdef LINK_LISTEN
// Stay passive through separation, status, manual pause and both restore phases.
bool link_radio_reserved(void){return playing&&!session.wire.ended;}
#endif
#ifdef LINK_SOUND
bool link_status_visible(void){return status_view||fault||frame<2180;}
#endif
static void send_packet(struct udp_pcb *pcb,const ip_addr_t *addr,u16_t port){
 struct pbuf *out=pbuf_alloc(PBUF_TRANSPORT,sizeof local,PBUF_RAM);
 if(out){
  #ifdef LINK_HYPER
  if(pbuf_take(out,&local,sizeof local)!=ERR_OK||udp_sendto(pcb,out,addr,port)!=ERR_OK)jump.tx_error++;
#else
  if(pbuf_take(out,&local,sizeof local)==ERR_OK)udp_sendto(pcb,out,addr,port);
#endif
  pbuf_free(out);
 }
}
#ifdef LINK_SHIELD
#include "../shield/bot.h"
#endif
static bool native_rx(struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *addr,u16_t port){
 uint32_t now=to_ms_since_boot(get_absolute_time());
 if(p->tot_len!=sizeof peer)return false;
 if(port!=49221||!netif_default||!ip4_addr_netcmp(ip_2_ip4(addr),netif_ip4_addr(netif_default),netif_ip4_netmask(netif_default)))return true;
 if(seen&&!ip_addr_cmp(addr,&other)&&(playing||now-received<1500))return true;

 Packet in;
 if(pbuf_copy_partial(p,&in,sizeof in,0)!=sizeof in||
    in.magic!=local.magic||in.role!=260-ROLE)return true;
#ifdef LINK_HYPER
 if(gap_active){
  if(now-gap_start<5000&&!state.pad&&lease&&(int32_t)(lease-now)>0)return true;
  gap_active=false;
 }
 if(in.error&&!playing)return true;
 if(!playing&&bound_boot&&bound_boot!=in.net.boot&&now-received>1500){
  bound_boot=echoed=0;seen=false;joined=false;
 }
 if(!in.net.boot||(bound_boot&&bound_boot!=in.net.boot)||in.net.phase>STAGED||
    in.net.vote>1||in.control.ended>2||in.control.ready>1||
    (seen&&(int32_t)(in.seq-peer.seq)<=0)){
  jump.reject++;return true;
 }
#else
 if(seen&&now-received<1500&&(int32_t)(in.seq-peer.seq)<=0)return true;
#endif
 for(int i=0;i<12;i++)if(i%4!=3&&(in.pose[i]<-34000||in.pose[i]>34000))return true;
#ifdef LINK_DUEL
 if(in.encounter.generation||in.encounter.target||in.encounter.hp||in.encounter.kills)return true;
#endif
 if(in.encounter.hp>7||(in.encounter.generation&&in.encounter.target!=21&&in.encounter.target!=239))return true;
 for(int i=0;i<12;i++){
  int limit=i%4==3?9000000:34000;
  if(in.pose[i]<-limit||in.pose[i]>limit||in.encounter.matrix[i]<-limit||in.encounter.matrix[i]>limit)return true;
 }
 // Only accept the opposite role on this LAN. Pin the peer for this session.
 other=*addr;
#ifdef LINK_HYPER
 bound_boot=in.net.boot;
 if(in.net.echo==jump.boot&&(int32_t)(in.net.ack-echoed)>0&&
    (int32_t)(local.seq-in.net.ack)>=0&&local.seq-in.net.ack<=7){
  echoed=in.net.ack;ack_time=now;
 }
 if(!jump.phase&&!in.net.phase&&jump.epoch==in.net.epoch&&(!playing||now-ack_time<250)){
#endif
#ifdef LINK_SYNC
 if(ROLE==239)sweep=in.snapshot;
#endif
 if(ROLE==239)world=in.encounter;
 remote_shots=in.shots;
#ifdef LINK_HYPER
 }
#endif
#ifdef LINK_ORDNANCE
 opponent=in.weapons;
#ifdef LINK_SHIELD
 combat_ms=now;
#ifdef LINK_CONTINUITY
 bool accepting=playing&&!contact_hidden()&&!session.blocked&&!jump.phase&&!in.net.phase&&jump.epoch==in.net.epoch;
 peer_guard(accepting?in.guard_ms:0);
#else
 peer_guard(playing&&!isolated&&!session.blocked&&!jump.phase&&!in.net.phase&&jump.epoch==in.net.epoch?in.guard_ms:0);
#endif
#endif
 if(seen_ecm!=opponent.ecm){
  seen_ecm=opponent.ecm;
#ifdef LINK_CONTINUITY
  remote_pending=accepting;
#else
  remote_pending=playing&&!isolated&&!session.blocked&&!jump.phase&&!in.net.phase&&jump.epoch==in.net.epoch;
#endif
 }
#endif
 if(playing && seen && now-received>=100u)echo_pending=true;
 peer=in;received=now;seen=true;local.rx++;
 return true;
}
#if defined(LINK_HYPER) && !defined(HOST_PAIR)
#include "pico/rand.h"
#endif
static void native_start(void){
#ifdef LINK_HYPER
#ifdef HOST_PAIR
 jump.boot=ROLE;
#else
 do{jump.boot=get_rand_32();}while(!jump.boot);
#endif
#endif
 local.magic=0x464b4c45; local.role=ROLE;ipaddr_aton("255.255.255.255",&other);
 uint8_t *mem=board_psram();
 if(!mem||board_psram_size()<(8<<20)){fault=9;return;}
 if(!link_load_sd(mem+RAM_SIZE,mem+RAM_SIZE+ROM_SIZE)){fault=2;return;}
 memset(mem,0,RAM_SIZE);start(mem);
}
#if defined(LINK_RGB) || defined(TEST_PROGRESS)
#include "../rgb/progress.h"
#endif
#ifdef LINK_FINISH
#include "../victory/link.inc"
#endif
#ifdef LINK_PACED
#include "../paced/copy.inc"
#endif
static void native_loop(struct udp_pcb *pcb,bool up,uint32_t now){
 static uint32_t tx,next_frame;
 static uint8_t prev;
 static bool down,release;
 uint8_t pad[24]={'P','A','D','1',ROLE,128};
 live_reply(pad);state.pad=pad[12];
 bool sim=lease&&(int32_t)(lease-now)>0&&!state.pad;
 if(!sim)lease=0;
#ifdef LINK_SHIELD
 combat_ms=now;
 if(!remaining(local_guard,shield_until))local_guard=false;
 if(!remaining(remote_guard,defender_until))remote_guard=false;
 if(!sim)bot_requested=soak=false;
 bool bot=sim&&bot_requested;
#else
 bool bot=false;
#endif
#ifdef LINK_HYPER
 if(!sim)gap_active=false;
#endif
#ifdef LINK_FINISH
#ifdef LINK_PACED
 // Restore under the last countdown digit. Keep both pilots held until 4 s.
 if(finish_active&&defeated&&now-finish.started>=3600){
  now=paced_restore(pcb,up,&tx,true);
  defeated=0;tx=now;next_frame=now;combat_ms=now;
  if(!lease||(int32_t)(lease-now)<=0)sim=bot=false;
 }
#endif
 update_result(now);
 training_hit=bot&&soak&&(peer.flags&32)&&now-received<500;
#endif
 bool fire=pad[18]&1;
 bool fresh=up&&seen&&now-received<1200&&!peer.error&&peer.frame>=2180;
 bool ready=frame>=2180&&!fault;
#ifdef LINK_HYPER
 jump.echo=bound_boot;jump.ack=peer.seq;jump.rx_age=now-received;
 if(!playing)fresh=fresh&&peer.net.echo==jump.boot&&echoed&&now-ack_time<250;
#endif
 if(ready&&fresh&&((fire&&!down)||sim))joined=true;
 down=fire;
 if(joined&&!fire)release=true;
 if(!playing&&joined&&release&&fresh&&(peer.flags&3)==3){
  playing=true;status_view=false;next_frame=now;
 }
#ifdef LINK_SCORE
 bool boot_edge=link_boot_press(now);
 if(playing&&(boot_edge||prev!=pad[13]))status_view=!status_view;
#else
 if(ready&&prev!=pad[13])status_view=!status_view;
#endif
 prev=pad[13];
#ifdef LINK_SCORE
 if(playing){
 #ifdef LINK_FINISH
 if(!finish_hold)
#endif
 {
 bool was=session.blocked;
#ifdef LINK_HYPER
  bool real_link=fresh&&now-ack_time<250&&jump.rx_age<250;
#ifdef LINK_RALLY
  if(session_button==3){
   if(real_link&&!was&&!jump.phase)requested=requested?0:now;
   session_button=0;
  }
  if(!fresh||was||jump.phase||session_button||now-requested>=30000)requested=0;
  bool incoming=real_link&&!jump.phase&&!peer.net.phase&&peer.net.vote;
#ifdef LINK_SHIELD
  if(ROLE==21&&bot&&soak&&(peer.flags&32)&&real_link&&!was&&!jump.phase&&
     (!stage_count||frame-bot_start>=190))requested=now;
#endif
  if(incoming&&bot&&!was)requested=now;
  if(incoming&&!prompted&&!was&&!bot)status_view=true;
  prompted=incoming;
#endif
  bool choose=jump.phase&&!was&&session_button==1;
  if(choose)session_button=0;
  // Link loss is a flight transition. Preserve an explicit manual pause.
  if(real_link||session_button)
   session_step(&session,ROLE==21?1:2,peer.control,real_link,session_button);
#ifdef LINK_RALLY
  if(requested&&real_link&&!session.blocked&&peer.net.vote&&peer.net.epoch==jump.epoch&&
     (peer.net.phase==PAIRED||peer.net.phase==COUNTDOWN)){
   jump.phase=COUNTDOWN;jump.vote=1;count_start=now;requested=0;status_view=false;
  }
#endif
  if(step_jump(now,fresh,&peer.net,choose||(sim&&regroup_offer),session.blocked)){
#ifdef LINK_REGROUP
   restore_seq=local.seq+1;
   unsigned copying=time_us_32();
#endif
#ifdef LINK_RALLY
   rally_aligned=true;slow_until=frame+100;
#endif
#ifdef LINK_PACED
   now=paced_restore(pcb,up,&tx,false);
   // Intermediate packets described the old pose. Require a new acknowledgement.
   restore_seq=local.seq+1;
   staged_at=now;tx=now;
   jump.ack=peer.seq;jump.rx_age=now-received;jump.age=now-ack_time;
#else
   recover_guest();
#endif
   inject(peer.pose);
#ifdef LINK_REGROUP
   restore_ms=(time_us_32()-copying)/1000;
#endif
   world.hp=0;remote_shots=peer.shots;world.shotA=shots;world.shotB=remote_shots;
   next_frame=now;
  }
  state.solo=jump.phase;state.offer=regroup_offer;state.vote=jump.vote;
  if(choose&&jump.vote)status_view=false;
  fresh=jump.phase<COUNTDOWN;
#endif
  local.control=session.wire;
  state.paused=session.blocked;state.by=session.by;
  state.confirm=session.confirm;state.ended=session.wire.ended;
  state.ack=session.ack;state.connected=fresh;
#ifdef LINK_HYPER
  state.connected=real_link;
#endif
  state.waiting=session.blocked&&session.wire.ready;
  if(session.blocked){status_view=true;fresh=false;}
  else if(was){status_view=false;next_frame=now;}
 }
 }
 session_button=0;session_visible=status_view&&playing;
#endif
#ifdef LINK_SHIELD
 if(contact_hidden()||session.blocked){reset_guards();remote_pending=false;}
#ifdef LINK_FINISH
 if(finish_hold){pad[18]=0;fire=false;fresh=false;next_frame=now;}
 else
#endif
 if(bot){
  pad[18]=bot_buttons(bot);
#ifdef LINK_CONTINUITY
  // Auto emits a single-frame pulse, even on the first fresh tick.
  if(pad[18])previous_pad&=~pad[18];
#endif
 }
#endif
#ifdef LINK_CONTINUITY
 if(!hold_contact||session.blocked||status_view||finish_hold)
#endif
#if defined(LINK_CONTINUITY) && defined(LINK_CONTACT_MS) && LINK_CONTACT_MS > 650
 linked_shoulders(pad[18],playing&&fresh&&!fault&&(bot||(!sim&&state.pad))&&!status_view);
#else
 shoulder_input(pad[18],playing&&fresh&&!fault&&(bot||(!sim&&state.pad))&&!status_view
#ifdef LINK_HYPER
   &&!isolated
#endif
 );
#endif
#ifdef LINK_FINISH
 if(finish_hold){ /* Keep flight mode and heartbeats active during the overlay. */ fresh=seen&&now-received<1200; }
 else
#endif
 if(!ready&&!fault){
  uint32_t begin=time_us_32();
  do{launch();if(m.reason||tick>600000)fault=10;}
  while(!fault&&frame<2180&&time_us_32()-begin<1800);
 }else if(playing&&fresh&&!fault&&(int32_t)(now-next_frame)>=0){
  unsigned old=frame,begin=time_us_32();
  int x=(int8_t)pad[14],y=(int8_t)pad[15];
  if(sim&&!bot){x=(frame/90)%2?25:-25;y=(frame/120)%2?15:-15;fire=frame%50<12;}
  static unsigned last_wave,hold_until;
  if(world.generation!=last_wave){
   last_wave=world.generation;
   hold_until=frame+75;
  }
  if(sim&&world.target==ROLE&&frame<hold_until){x=0;y=0;fire=true;}
  do{
   int speed=sim?113:pilot_speed(pad[18]);
#ifdef LINK_RALLY
   if(frame<slow_until&&!speed)speed=113;
   if(isolated)fire=false;
#endif
   fly(peer.pose,x/4,y/4,fire,speed);
#ifdef LINK_FINISH
   if(defeated&&fault==6){
    fault=0;local.deaths++;begin_result(defeated,now);local.showing=1;
    break;
   }
   local.missing=lost_contacts;
#endif
   if(m.reason||drive_errors)fault=10;
  }while(!fault&&old==frame&&time_us_32()-begin<1800);
  if(old!=frame)next_frame=(now-next_frame>40?now:next_frame)+20;
 }
#if defined(LINK_RGB) || defined(TEST_PROGRESS)
#ifdef LINK_FINISH
 progress_check(sim&&!finish_hold,fresh,now);
#else
 progress_check(sim,fresh,now);
#endif
#endif
#ifdef LINK_HYPER
#ifdef LINK_ORDNANCE
 if(contact_hidden()){counted_a=weapons.impacts;counted_b=opponent.impacts;}
#endif
 if(isolated){world.shotA=ROLE==21?shots:remote_shots;world.shotB=ROLE==239?shots:remote_shots;}
#endif
 unsigned mode=fault?10:!ready?1:!fresh?0:playing?7:joined?(release?4:6):(peer.flags&1)?5:!state.pad?2:3;
#ifdef LINK_SCORE
 if(session.blocked&&!fault)mode=8;
#ifdef LINK_HYPER
 if(jump.phase&&!session.blocked&&!fault)mode=9;
#endif
#endif
 state.link=128|64|mode;state.requests=1;last=now;
 state.tick=fault?fault:frame;
 if(ready&&!fault){
  state.front=get(0x5a934);state.rear=get(0x5a938);state.energy=get(0x5a93c);state.valid=1;
 }
#ifdef LINK_SCORE
 local.station=station_suffix(state.wifi);
 if(ROLE==239&&state.connected
#ifdef LINK_HYPER
    &&!isolated
#endif
 )memcpy(points,peer.score,sizeof points);
 memcpy(local.score,points,sizeof points);
 memcpy(state.points,points,sizeof points);
 state.suffix[ROLE==239]=local.station;
 state.suffix[ROLE==21]=(fresh||state.connected)?peer.station:0;
 state.loss[ROLE==239]=knockouts;state.loss[ROLE==21]=peer.knockouts;
#ifdef LINK_RALLY
 state.team=requested?1:prompted?2:0;
#else
 state.team=world.kills;
#endif
#endif
#ifdef LINK_ORDNANCE
 local.weapons=weapons;
#ifdef LINK_SHIELD
 local.guard_ms=remaining(local_guard,shield_until);
#endif
#endif
 local.frame=frame;local.mode=mode;local.error=fault;
 local.flags=joined|release<<1|playing<<2|status_view<<3|state.pad<<4|sim<<5|link_is_live<<6;
 local.encounter=world;local.shots=shots;local.recoveries=recoveries;local.knockouts=knockouts;
 memcpy(local.pose,pose,sizeof pose);
#ifdef LINK_HYPER
 local.net=jump;
#ifdef LINK_RALLY
 if(requested&&!jump.phase&&!session.blocked)local.net.vote=1;
#endif
#ifdef LINK_REGROUP
 local.stats[0]=now;local.stats[1]=restore_ms;local.stats[2]=stage_wait;local.stats[3]=stage_count;
#ifndef HOST_PAIR

 /* diagnostic counters absent in release */
#ifdef LINK_SOUND
 local.stats[12]=audio_running|(unsigned)(!muted)<<1|(unsigned)volume<<8;
 local.stats[13]=audio_blocks;local.stats[14]=m.audible;local.stats[15]=played;
#endif
#endif
#endif
#endif
 if(up && playing && expedite_echo(now,tx))tx=now;
 if(up&&(int32_t)(now-tx)>=0){local.seq++;
#ifdef LINK_SYNC
  if(ROLE==21&&playing&&fresh&&!fault
#ifndef LINK_DUEL
     &&world.generation
#endif
#ifdef LINK_HYPER
     &&!isolated
#endif
    ){
   int32_t b[12]={0};transform(b,peer.pose);
#ifdef LINK_DUEL
   if(!fault)project_sweep(local.seq,0,pose,b,NULL);
#else
   if(!fault)project_sweep(local.seq,world.generation,pose,b,world.matrix);
#endif
  }
  local.snapshot=sweep;
#endif
  // Broadcast only a discovery packet until paired. A reboot before FIRE
  // must not leave either station permanently targeting a stale lease.
  if(!playing&&seen&&now-received>1500){
   seen=false;joined=release=false;bound_boot=echoed=0;
   ipaddr_aton("255.255.255.255",&other);
  }
  send_packet(pcb,&other,peer_port);tx=now+(seen?33:300);}
}
static bool cockpit(uint32_t fb[240][61]){
 if(fault||status_view||frame<2180||m.reg[0]>RAM_SIZE-81920)return false;
 uint8_t lut[256];
 for(unsigned i=0;i<256;i++){
  unsigned c=(m.vid[i&15]&0x737)|((i&16)>>1)|((i&96)<<1)|((i&128)<<4);
  lut[i]=cockpit_colour(c);
 }
 for(unsigned y=0;y<240;y++){
  const volatile uint8_t *src=(volatile uint8_t*)m.ram+m.reg[0]+320*(y*256/240);
  // 16 guest pixels become 24 LCD pixels. Read each PSRAM byte once.
  for(unsigned w=0;w<60;w+=3,src+=16){
   uint32_t a=lut[src[0]]*17u | lut[src[1]]<<8 | lut[src[2]]*17u<<12 | lut[src[3]]<<20;
   uint32_t b=lut[src[4]]*17u | lut[src[5]]<<8 | lut[src[6]]*17u<<12 | lut[src[7]]<<20;
   uint32_t c=lut[src[8]]*17u | lut[src[9]]<<8 | lut[src[10]]*17u<<12 | lut[src[11]]<<20;
   uint32_t d=lut[src[12]]*17u | lut[src[13]]<<8 | lut[src[14]]*17u<<12 | lut[src[15]]<<20;
   fb[y][w]=a|(b<<24);
   fb[y][w+1]=(b>>8)|(c<<16);
   fb[y][w+2]=(c>>16)|(d<<8);
  }
  fb[y][60]=8;
 }
 return true;
}

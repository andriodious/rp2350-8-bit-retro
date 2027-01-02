#pragma once
// Only counters cross the network. No guest addresses are transmitted.


static unsigned seen_ecm,remote_pulse,previous_recovery,closing,remote_window;
static bool remote_pending;
static void weapon_tick(void){
 if(contact_hidden()||previous_recovery!=recoveries){
#ifdef LINK_SHIELD
  reset_guards();
#endif
  previous_recovery=recoveries;
  weapons.active=remote_window=closing=0;
  remote_pending=false;seen_ecm=opponent.ecm;
  return;
 }
 unsigned count=0,nearby=0,n=get(0x5adcc);
 for(int j=0;j<64&&n;j++,n=get(n)){
  unsigned p=get(n+8);
  if(p<0x6a000||p>0x7ff00||(p&3)||get(p+108)!=54||get(p+144)!=0x6ef14)continue;
  int life=(int32_t)get(p+116);
  if(life<0)continue;
  count++;
  int64_t d2=0;
  for(int k=0;k<3;k++){
   int64_t d=(int32_t)get(p+72+16*k)-(int64_t)(int32_t)get(0x6ef14+72+16*k);
   if(d>512||d< -512){d2=512*512;break;}
   d2+=d*d;
  }
  if(d2<220*220)nearby++;
 }
 if(count>weapons.active)weapons.launches+=count-weapons.active;
 if(count<weapons.active){
  unsigned lost=weapons.active-count;
  if(frame<remote_window)weapons.cleared+=lost;
  else if(closing&&frame>=remote_pulse)weapons.impacts+=lost<closing?lost:closing;
 }
 closing=nearby;weapons.active=count;
#ifdef LINK_SHIELD
 if(remaining(remote_guard,defender_until)&&count&&!ecm_end&&frame>=remote_window)remote_pending=true;
#endif
 if(remote_pending){
  remote_pending=false;
  if(count){
   weapons.received++;
   remote_window=frame+12;
   if(!ecm_end)key(&m,41,true);
   ecm_end=frame+8;
  }
 }
 if((pending_pad&64)&&!ecm_end){
  weapons.ecm++;remote_pulse=frame+12;
#ifdef LINK_SHIELD
  protect();
#endif
 }
}

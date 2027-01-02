// Native A3000 key pulses. Sample at radio rate, hold in guest frames.
static unsigned ecm_end,previous_pad=240,pending_pad,view_key,view_end,missile_key,missile_start;
static bool front_camera(void){return !get(0x5a910)&&!get(0x645d8);}
static void shoulder_input(unsigned buttons,bool active){
 if(active)pending_pad|=buttons&~previous_pad&240;
 previous_pad=active?buttons:240;
 if(!active){
  if(ecm_end){key(&m,41,false);ecm_end=0;}
  if(view_key)key(&m,view_key,false);
  if(missile_key)key(&m,missile_key,false);
  pending_pad=view_key=missile_key=missile_start=0;
 }
}
#if defined(LINK_CONTINUITY) && defined(LINK_CONTACT_MS) && LINK_CONTACT_MS > 650
static void linked_shoulders(unsigned buttons,bool eligible){
 if(eligible&&hold_contact){
  // Consume edges without queuing new actions or cancelling an existing target.
  previous_pad=buttons;pending_pad=0;
  return;
 }
 shoulder_input(buttons,eligible&&!isolated);
}
#endif
static void shoulder_frame(void){
 if(ecm_end&&frame>=ecm_end){key(&m,41,false);ecm_end=0;}
 if((pending_pad&64)&&!ecm_end){key(&m,41,true);ecm_end=frame+8;}
 if(view_key&&frame>=view_end){key(&m,view_key,false);view_key=0;}
 // HID 6 (R1) selects front, HID 8 (R2) selects rear. Front wins a chord.
 if(pending_pad&160){
  unsigned desired=(pending_pad&32)?1:2;
  if(view_key&&view_key!=desired){key(&m,view_key,false);view_key=0;}
  bool selected=desired==1?front_camera():get(0x5a910)==3&&get(0x645d8)==3;
  if(!selected&&!view_key){
   view_key=desired;view_end=frame+6;
   key(&m,view_key,true);
  }
 }
 if(view_key||!front_camera()){
  if(missile_key)key(&m,missile_key,false);
  missile_start=missile_key=0;
 }else if((pending_pad&16)&&!missile_start)missile_start=frame;
 pending_pad=0;
 if(missile_start){
  unsigned age=frame-missile_start;
  // Target, wait for a lock, then request one native launch.
#ifdef LINK_CONTINUITY
  // Preserve lock but defer a new launch key until fresh two-way contact.
  if(hold_contact&&age>=20&&missile_key!=84){missile_start=frame-19;return;}
#endif
  unsigned k=age<6?43:age<20?0:age<26?84:0;
  if(k!=missile_key){
   if(missile_key)key(&m,missile_key,false);
   if(k)key(&m,k,true);
   missile_key=k;
  }
  if(age>=26)missile_start=0;
 }
}

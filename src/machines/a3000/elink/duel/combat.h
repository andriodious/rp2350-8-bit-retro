// Host evaluates both pilots in A's frame. No guest pointers cross the link.
static int64_t duel_axis(const int32_t *a,const int32_t *b,int row){
 int64_t d=0;
 for(int i=0;i<3;i++)d+=(int64_t)a[4*row+i]*(b[4*i+3]-a[4*i+3]);
 return d/32768;
}
static bool duel_hit(const int32_t *a,const int32_t *b){
 int64_t x=duel_axis(a,b,0),y=duel_axis(a,b,1),z=duel_axis(a,b,2);
 return z>0&&z<6000&&x*x+y*y<=10000;
}
static void shared_frame(const int32_t *b){
 if(ROLE==21){
#ifdef LINK_ORDNANCE
  if(weapons.impacts!=counted_a){counted_a=weapons.impacts;points[0]=++world.hitB;}
  if(opponent.impacts!=counted_b){counted_b=opponent.impacts;points[1]=++world.hitA;}
#endif
  if(shots!=world.shotA&&duel_hit(pose,b))points[0]=++world.hitB;
  if(remote_shots!=world.shotB&&duel_hit(b,pose))points[1]=++world.hitA;
  world.shotA=shots;world.shotB=remote_shots;
 }
 unsigned hit=ROLE==21?world.hitA:world.hitB;
 if(hit!=previous_hit){
  unsigned delta=hit-previous_hit;
  previous_hit=hit;
  unsigned damage=delta>32?128:4*delta;
  unsigned addr=duel_axis(pose,b,2)>0?0x5a934:0x5a938,h=get(addr);
  put(addr,h>damage?h-damage:0);
  #ifdef LINK_FINISH
  // Only the leased two-bot test has a one-hit hull. Normal play retains guest health.
  if(training_hit){h=0;put(0x5a93c,damage);}
#endif
  if(h<damage){
   unsigned e=get(0x5a93c);
   if(e<=damage-h){
#if defined(DESKTOP_FINISH) || defined(LINK_FINISH)
    defeated=ROLE==21?1:2;
#endif
    knockouts++;fault=6;return;
   }
   put(0x5a93c,e-(damage-h));
  }
 }
}

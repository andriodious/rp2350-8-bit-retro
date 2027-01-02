// One A-authoritative training raider. Network data is numeric, never guest pointers.
typedef struct {
 int32_t matrix[12];
 unsigned generation,hp,target,hitA,hitB,kills,shotA,shotB;
} World;
static World world;
#ifdef LINK_SCORE
static unsigned points[2];
#endif
static unsigned knockouts,recoveries,shots,age_enemy;
static bool firing;
static int held;
static unsigned previous_hit;
typedef struct {Arm arm; Bus bus; uint8_t ram[RAM_SIZE];} Savepoint;
static Savepoint *checkpoint;
static void snapshot(void){
 checkpoint=(Savepoint*)((uint8_t*)m.ram+(5<<20));
 checkpoint->arm=cpu;checkpoint->bus=m;
 memcpy(checkpoint->ram,(void*)m.ram,RAM_SIZE);
}
static void finish_restore(void){
 cpu=checkpoint->arm;m=checkpoint->bus;
 rom_cache_init();link_is_live=0;fault=0;vs=m.vsync;
 held=0;firing=false;read_pose();recoveries++;
}
static void recover_guest(void){
 memcpy((void*)checkpoint->bus.ram,checkpoint->ram,RAM_SIZE);
 finish_restore();
}
#ifdef LINK_RALLY
static bool rally_aligned;
#endif
static void transform(int32_t *out,const int32_t *in){
 int64_t norm=0;
 for(int j=0;j<3;j++)norm+=(int64_t)origin[4+j]*origin[4+j];
 if(norm<900000000||norm>1200000000){fault=7;return;}
 for(int k=0;k<4;k++){
  int64_t v[3],dot=0;
  for(int j=0;j<3;j++){
   v[j]=k==3?(int64_t)in[4*j+3]-origin[4*j+3]:in[4*k+j];
   if(v[j]>10000000||v[j]<-10000000){fault=8;return;}
   dot+=v[j]*origin[4+j];
  }
  for(int j=0;j<3;j++){
   int64_t x=2*origin[4+j]*dot/norm-v[j];
#ifdef LINK_RALLY
   if(k==3&&rally_aligned)x+=origin[4*j+3]+3400LL*origin[8+j]/32768;
   else
#endif
   if(k==3)x+=origin[4*j+3]+(4150LL*origin[8+j]+450LL*origin[j])/32768;
   out[k==3?4*j+3:4*k+j]=x;
  }
 }
}
static void place(unsigned p,const int32_t *matrix){
 put(p+116,7);put(p+56,donor[14]|1u);
 for(int j=0;j<7;j++)put(p+j*4,0);
 for(int j=0;j<3;j++)for(int k=0;k<4;k++)
  put(p+60+4*(4*j+k),matrix[k==3?4*j+3:4*k+j]);
}
static unsigned remote_shots;
#ifdef LINK_DUEL
#include "../duel/combat.h"
#else
static int64_t bearing(const int32_t *pilot,int row){
 int64_t d=0;
 for(int j=0;j<3;j++)d+=(int64_t)pilot[row*4+j]*(world.matrix[4*j+3]-pilot[j*4+3]);
 return d/32768;
}
static int visible_hit(const int32_t *pilot){
 int64_t x=bearing(pilot,0),y=bearing(pilot,1),z=bearing(pilot,2);
 return z>0&&z<6000&&x*x+y*y<=10000;
}
static void host_frame(const int32_t *b){
 if(!world.generation||age_enemy>=900||!world.hp){
  world.generation++;world.target=world.generation%2?21:239;
  world.hp=5;age_enemy=0;
  const int32_t *pilot=world.target==21?pose:b;
  for(int j=0;j<3;j++){
   world.matrix[j]=-pilot[j];world.matrix[4+j]=pilot[4+j];world.matrix[8+j]=-pilot[8+j];
   world.matrix[4*j+3]=pilot[4*j+3]+(3000*pilot[8+j]+30*pilot[j])/32768;
  }
 }
 age_enemy++;
 const int32_t *target=world.target==21?pose:b;
 int64_t delta[3],scale=1;
 for(int j=0;j<3;j++){
  delta[j]=(int64_t)target[4*j+3]-world.matrix[4*j+3];
  int64_t mag=delta[j]<0?-delta[j]:delta[j];
  if(mag>scale)scale=mag;
 }
 for(int j=0;j<3;j++)
  world.matrix[4*j+3]+=(scale>1150?14:-11)*delta[j]/scale;
 if(age_enemy%75==0&&scale<3200){
  if(world.target==21)world.hitA++;else world.hitB++;
 }
 if(shots!=world.shotA&&visible_hit(pose)&&world.hp){
  world.hp--;
#ifdef LINK_SCORE
  points[0]++;
#endif
 }
 if(remote_shots!=world.shotB&&visible_hit(b)&&world.hp){
  world.hp--;
#ifdef LINK_SCORE
  points[1]++;
#endif
 }
 world.shotA=shots;world.shotB=remote_shots;
 if(!world.hp)world.kills++;
}
static void shared_frame(const int32_t *b){
 int32_t view[12]={0};
 if(ROLE==21)host_frame(b);
 if(!world.generation){place(0x6f010,b);return;}
 if(ROLE==21)memcpy(view,world.matrix,sizeof view);
 else transform(view,world.matrix);
 if(fault)return;
 place(0x6f010,view);
 unsigned hit=ROLE==21?world.hitA:world.hitB;
 if(hit!=previous_hit){
  previous_hit=hit;
  int64_t z=0;
  for(int j=0;j<3;j++)z+=(int64_t)pose[8+j]*(view[4*j+3]-pose[4*j+3]);
  unsigned addr=z>0?0x5a934:0x5a938,h=get(addr);
  put(addr,h>=4?h-4:0);
  if(h<4){unsigned e=get(0x5a93c);put(0x5a93c,e>4?e-4:1);}
 }
}

#endif

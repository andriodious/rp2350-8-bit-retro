#include <stdint.h>
#include <string.h>
#include "trial.h"
#ifdef LINK_FINISH
#include "../score/finish.h"
static unsigned lost_contacts;
static bool training_hit;
#endif
#include "drive.h"
#include "clock.h"
#ifdef LINK_SOUND
#include <stdatomic.h>
#ifdef LINK_D19
// The training image has no plugin audio producer.
extern atomic_uint arc_notes[3];
#endif
extern atomic_bool muted;
extern atomic_uint volume,played,audio_blocks;
extern bool audio_start(void);
extern void audio_set(int,int);
static bool audio_running;
#else
void audio_push(int a,unsigned b){}
#endif
int link_is_live;
#ifdef HOST_PAIR
static Bus m;
static Arm cpu;
#else
extern Bus m __asm__("machine");
extern Arm cpu;
#endif
static unsigned steps,tick,vs,frame,event,donor[55];
static int fault;
static int32_t origin[12],pose[12];
static const struct {int f,x,y,k;} events[]={
#include "events.inc"
};
static unsigned offset(unsigned a){
 unsigned s=m.shift;
 if(m.overlay||s<12||s>15||a>=0x80000||(a&3)||m.map[a>>s]<0){fault=3;return 0;}
 return (((unsigned)m.map[a>>s]<<s)|(a&((1u<<s)-1)))&(RAM_SIZE-1);
}
static unsigned get(unsigned a){unsigned off=offset(a);return fault?0:m.ram[off/4];}
static void put(unsigned a,unsigned v){
 unsigned off=offset(a);if(fault)return;
 code_write(&m,off,4);m.ram[off/4]=v;
}
static void start(uint8_t *mem){
 reset_bus(&m,&cpu,(u32*)mem,(u32*)(mem+RAM_SIZE),ROM_SIZE);
 if(!mount_floppy(mem+RAM_SIZE+ROM_SIZE)||drive_writable())fault=1;
 clock_set(1797508800u);clock_poll(&m);
}
static void read_pose(void){
 // Validate an entire new pose before publishing it or editing guest objects.
 int32_t next[12];
 for(int j=0;j<12;j++){
  next[j]=(int32_t)get(0x69560+60+j*4);
  if(fault)return;
  int limit=(j%4==3)?9000000:34000;
  if(link_is_live&&j%4!=3&&(next[j]<-limit||next[j]>limit)&&next[j]>=-65536&&next[j]<=65536)return;
  if(next[j]<-limit||next[j]>limit){fault=3;return;}
 }
 for(int j=0;j<12;j+=4){
  int64_t norm=0;
  for(int k=j;k<j+3;k++)norm+=(int64_t)next[k]*next[k];
  // VSYNC may interrupt a rotation midway. Hold the last complete transform.
  if(norm<800000000||norm>1400000000){if(!link_is_live)fault=3;return;}
 }
 memcpy(pose,next,sizeof pose);
}
#ifndef ROLE
#define ROLE 21
#endif
#ifdef LINK_ORDNANCE
#define WEAPON_TYPES
#include "../ordnance/types.h"
#endif
#include "../shared/world.h"
#ifdef LINK_HYPER
#include "../hyper/flight.h"
#endif
static void launch(void){
 if(steps<38000){
  if(steps==35000)m.live=1;
  if(steps>=35000&&steps%1000==0)trial(&m,(steps-35000)/1000);
  advance(&cpu,4000);steps++;vs=m.vsync;return;
 }
 unsigned i=tick++;
 if(!i){m.dx=46;m.dy=856;}
 if(i==600||i==760||i==900||i==1060)key(&m,112,i==600||i==900);
 if(i==28000){m.dx=922;m.dy=-854;}
 if(i==28900||i==29080)key(&m,112,i==28900);
 advance(&cpu,800);
 if(vs==m.vsync)return;
 vs=m.vsync;frame++;
 while(event<sizeof events/sizeof *events&&events[event].f==frame){
  int k=events[event].k;
  if(k<0){m.dx=events[event].x;m.dy=events[event].y;}
  else key(&m,k&127,k<128);
  event++;
 }
 if(frame==300){
  unsigned p=get(get(0x5adcc)+8);
  for(int j=0;j<55;j++)donor[j]=get(p+4*j);
  if(donor[27]!=17||donor[10]!=0x5f5d8||donor[11]!=0x5f390)fault=4;
 }
 if(frame==2180){
  read_pose();if(fault)return;memcpy(origin,pose,sizeof pose);
  if(get(0xa074)!=0xbb000139||get(0xc3e0)!=0x1b00144b||get(0x15e44)!=0xab005fd5||
   get(0x5adcc)!=0x6eefc||get(0x5add0)!=0x6eff8||get(0x6f000)!=0x6ef14||
   get(0x6effc)!=0x6eefc||get(0x6ef00)||get(0x6eff8)!=0x6f0f4||get(0x6f0fc)!=0x6f010||get(0x17800)!=0xe1a0c00d||
   get(0x17804)!=0xe92ddbf0||get(0x6f0f4)!=0x6f1f0)fault=5;
  if(!fault){
   // Suppress independent random encounters in this volatile guest only.
   put(0x17800,0xe1b0f00e);
   // Fit ECM in the volatile training guest only.
   if(!get(0x65344))put(0x65344,1);
   snapshot();
  }
 }
}
static void inject(const int32_t *remote){
 const unsigned p=0x6ef14,node=0x6eff8;
 if(!link_is_live){
#ifdef LINK_DUEL
  // Take only the first free node. Leave the second for native projectiles.
  for(int j=0;j<55;j++)put(p+j*4,donor[j]);
  put(0x5add0,0x6f0f4);put(0x6f0f8,0);
  put(node,0);put(node+4,0);put(0x5adcc,node);put(node+12,~0u);
#else
  for(int j=0;j<55;j++){put(p+j*4,donor[j]);put(0x6f010+j*4,donor[j]);}
  put(0x5add0,0x6f1f0);put(node,0x6f0f4);put(node+4,0);put(0x5adcc,node);
  put(0x6f0f4,0);put(0x6f0f8,node);
  put(node+12,~0u);put(0x6f100,~0u);
#endif
  link_is_live=1;
 }
 unsigned n=get(0x5adcc),mask=0;
 for(int j=0;j<64&&n;j++,n=get(n)){
  if(n==node&&get(n+8)==p&&get(p+108)==17)mask|=1;
  #ifndef LINK_DUEL
  if(n==0x6f0f4&&get(n+8)==0x6f010&&get(0x6f010+108)==17)mask|=2;
  #else
  mask|=2;
  #endif
 }
 if(fault)return;
#ifdef LOG_RECOVERY
 if(mask!=3)fprintf(stderr,"loss %d mask %u energy %u phase %u enemy %u player %u\n",frame,mask,get(0x5a93c),get(0x5a90c),get(0x6f010+108),get(0x6ef14+108));
#endif
 if(mask!=3){
#ifdef LINK_FINISH
 if(!isolated)lost_contacts++;
#endif
 if((int32_t)get(0x5a93c)<=0)knockouts++;fault=6;return;}
#ifdef LINK_HYPER
 if(contact_hidden()){
  // Keep guest list invariants while removing both combat objects from play.
  int32_t away[12];memcpy(away,pose,sizeof away);
  for(int j=0;j<3;j++)away[j*4+3]-=2*pose[8+j];
  place(p,away);
  for(int j=0;j<3;j++)away[j*4+3]+=pose[j];
#ifndef LINK_DUEL
  place(0x6f010,away);
#endif
  return;
 }
#endif
 int32_t b[12]={0}; transform(b,remote);if(fault)return;
 place(p,b);
#ifdef LINK_CONTINUITY
 if(isolated)return;
#endif
 shared_frame(b);
}
#include "../shoulder/controls.h"
#ifdef LINK_ORDNANCE
#include "../ordnance/weapons.h"
#endif

static void fly(const int32_t *peer,int x,int y,bool fire,int speed){
 if(!link_is_live)inject(peer);
 if(fault)return;
 advance(&cpu,800);
 if(m.vsync==vs)return;
 vs=m.vsync;frame++;read_pose();if(fault)return;inject(peer);
 #if defined(DESKTOP_FINISH) || defined(LINK_FINISH)
 if(defeated)return;
#endif
 if(fault==6){shoulder_input(0,false);recover_guest();inject(peer);}
 if(fault)return;
#ifdef LINK_ORDNANCE
 weapon_tick();
#endif
 shoulder_frame();
 if(view_key||!front_camera())fire=false;
 if(fire&&(!firing||frame%10==0))shots++;
 if(!m.dx&&!m.dy){m.dx=x;m.dy=y;}
 if(fire!=firing){key(&m,112,fire);firing=fire;}
 if(speed!=held){if(held)key(&m,held,false);if(speed)key(&m,speed,true);held=speed;}
}

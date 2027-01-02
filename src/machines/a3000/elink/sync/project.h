#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
typedef struct {int32_t ship[3],raider[3];} Bearing;
typedef struct {unsigned id,wave;Bearing view[2];} Sweep;
static Sweep sweep;
static inline void cross3(float *d,const float *a,const float *b){
 for(int i=0;i<3;i++)d[i]=a[(i+1)%3]*b[(i+2)%3]-a[(i+2)%3]*b[(i+1)%3];
}
static inline bool normalize3(float *v){
 float m=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
 if(!(m>0.001f))return false;
 for(int j=0;j<3;j++)v[j]/=m;
 return true;
}
// Game matrices sometimes contain partially updated rows. Construct a
// right-handed unit camera, keeping forward and removing roll-axis skew.
static bool project_pair(Bearing *out,const int32_t *me,const int32_t *other,const int32_t *npc){
 float axes[3][3],right[3];
 for(int j=0;j<3;j++){axes[2][j]=me[j+8];right[j]=me[j];}
 if(!normalize3(axes[2])||!normalize3(right))return false;
 cross3(axes[1],axes[2],right);
 if(!normalize3(axes[1]))return false;
 cross3(axes[0],axes[1],axes[2]);
 for(int k=0;k<3;k++){
  float p=0,e=0;
  for(int j=0;j<3;j++){
   unsigned i=j*4+3;
   p+=axes[k][j]*(other[i]-me[i]);
   if(npc)e+=axes[k][j]*(npc[i]-me[i]);
  }
  out->ship[k]=(int32_t)(p+(p<0?-.5f:.5f));
  out->raider[k]=(int32_t)(e+(e<0?-.5f:.5f));
 }
 return true;
}
static bool project_sweep(unsigned id,unsigned wave,const int32_t *a,const int32_t *b,const int32_t *npc){
 Sweep next={.id=id,.wave=wave};
 if(!project_pair(&next.view[0],a,b,npc)||!project_pair(&next.view[1],b,a,npc))return false;
 sweep=next;return true;
}
static void blip(uint8_t *img,const int32_t *v,uint8_t colour){
 // 320x256 Mode 13, nose up. Clip on an ellipse and retain a height stalk.
 float x=v[0]/128.f,z=-v[2]/512.f;
 float radius=x*x/(53*53)+z*z/(11*11);
 if(radius>1){float scale=1.f/sqrtf(radius);x*=scale;z*=scale;}
 int i=160+(int)(x+(x<0?-.5f:.5f)),base=221+(int)(z+(z<0?-.5f:.5f));
 int top=base+v[1]/512;
 if(top<209)top=209;
 if(top>234)top=234;
 for(int y=base;y!=top;y+=(top>base?1:-1))img[320*y+i]=colour;
 for(int y=top-1;y<=top+1;y++)for(int dx=-1;dx<=1;dx++)img[320*y+i+dx]=colour;
}
static void draw_scope(uint8_t *img,const Bearing *v){
 // Remove the guest's green contact pixels only within the instrument.
 // The compass to the right remains untouched.
 for(unsigned y=203;y<=238;y++)for(unsigned x=91;x<=229;x++){
  if(img[320*y+x]==96)img[320*y+x]=0;
 }
#ifndef LINK_DUEL
 blip(img,v->raider,255);
#endif
 blip(img,v->ship,96);
}

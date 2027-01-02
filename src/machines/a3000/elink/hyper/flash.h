#pragma once
#include "../lcd/font.h"
#include <string.h>
static void jump_overlay(unsigned char *img,uint16_t *lut,unsigned now,const int32_t *v){
 unsigned t=now-departure;
 // Choose the closest colours from the current palette, without changing it.
 int cyan=0,white=0,cm=9999,wm=9999;
 for(int i=0;i<256;i++){
  unsigned c=pin_order(lut[i]);int r=c>>11,g=(c>>6)&31,b=c&31;
  int d=r*r+(31-g)*(31-g)+(31-b)*(31-b);
  if(d<cm){cyan=i;cm=d;}
  d=(31-r)*(31-r)+(31-g)*(31-g)+(31-b)*(31-b);
  if(d<wm){white=i;wm=d;}
 }
 for(int y=203;y<=238;y++)for(int x=91;x<=229;x++)if(img[320*y+x]==96)img[320*y+x]=0;
 if(t<720){
  int x=160,y=100;
  bool visible=v[2]>0&&184.f*fabsf((float)v[0])<155.f*v[2]&&184.f*fabsf((float)v[1])<90.f*v[2];
  if(visible){x+=184.f*v[0]/v[2];y+=184.f*v[1]/v[2];}
  else{
   blip(img,v,t<140?white:cyan);
   // Offscreen departure stays on the instrument.
  }
  if(visible){
   int radius=3+t/12;
   for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
    if((unsigned)(x+i)>=320||(unsigned)(y+j)>=194)continue;
    int d=i*i+j*j;
    if(d>radius*radius)continue;
    if(t<110||d>=(radius-2)*(radius-2)){
     if(t<320||((unsigned)(i*113+j*53)&511)>t-320)
      img[320*(y+j)+x+i]=t<90?white:cyan;
    }
   }
   for(int n=0;n<24;n++){
    int dx=(n*47%97)-48,dy=(n*31%73)-36;
    for(int a=0;a<9-(int)t/90;a++){
     int u=x+dx*(int)(t/10+a)/32,w=y+dy*(int)(t/10+a)/32;
     if((unsigned)u<320&&(unsigned)w<194)img[w*320+u]=a?cyan:white;
    }
   }
  }
 }
 const char *msg=jump.phase==STAGED?"REGROUP / SYNC":
 jump.phase==COUNTDOWN?(now-count_start<1000?"REGROUP 3":now-count_start<2000?"REGROUP 2":"REGROUP 1"):
 jump.vote?"REGROUP / WAITING FOR PILOT":regroup_offer?"SOLO / MENU TO REGROUP":"LINK SEPARATED / SOLO FLIGHT";
 int left=160-3*(int)strlen(msg);
 for(int j=6;j<17;j++)memset(img+j*320+left-3,0,326-2*left);
 for(int n=0;msg[n];n++){
  const char *p=strchr(alphabet,msg[n]);if(!p)continue;
  for(int j=0;j<7;j++)for(int i=0;i<5;i++)
   if(glyphs[p-alphabet][j]&(16>>i))img[320*(8+j)+left+n*6+i]=cyan;
 }
}

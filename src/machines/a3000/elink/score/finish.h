#pragma once
#include "result.h"
#include "../lcd/font.h"
#include <string.h>
// Desktop lockstep peers exchange a defeat only on lethal attributed damage.
static LinkResult finish;
static unsigned defeated;
static bool finish_active;
static void finish_accept(unsigned event,unsigned lost,unsigned now){
 if(finish_active||!lost||lost>2)return;
 finish_active=result_start(&finish,event,lost,3-lost,now);
}
static void title_line(uint8_t *img,int y,const char *s,unsigned colour){
 int x=160-6*(int)strlen(s);
 for(;*s;s++,x+=12){
  const char *p=strchr(alphabet,*s);
  if(!p)continue;
  for(int j=0;j<14;j++)for(int k=0;k<10;k++)
   if(glyphs[p-alphabet][j/2]&(16>>(k/2)))img[(y+j)*320+x+k]=colour;
 }
}
static void spark(uint8_t *img,int x,int y,int r,int c){
 for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)
  if(i*i+j*j<=r*r&&(unsigned)(x+i)<320&&(unsigned)(y+j)<192)
   img[(y+j)*320+x+i]=c;
}
// Dedicated indexed viewport. Leave the instrument strip intact.
static void finish_draw(uint8_t *img,unsigned pilot,unsigned now,int cx,int cy){
 unsigned t=now-finish.started;
 if(!finish_active||t>=4000)return;
 memset(img,0,320*192);
 uint32_t seed=finish.event;
 for(int i=0;i<100;i++){
  seed=1664525u*seed+1013904223u;
  img[(seed>>8)%(320*192)]=1;
 }
 if(t<1000){
  if(pilot==finish.lost){cx=160;cy=96;}
  for(int i=0;i<154;i++){
   seed=1664525u*seed+1013904223u;
   int vx=(int)(seed&255)-128,vy=(int)((seed>>8)&255)-128;
   if(vx*vx+vy*vy>16000||t>540+(seed>>16)%460)continue;
   for(int k=4;k>=0;k--){
    int age=(int)t-14*k;if(age<0)continue;
    spark(img,cx+vx*age/1000,cy+vy*age/1000,k?0:1,k?2:t<350?5:3);
   }
  }
  if(t<540){
   int r=t<140?6+t/5:(540-t)/12;
   spark(img,cx,cy,r,2);spark(img,cx,cy,r*3/4,3);spark(img,cx,cy,r/2,5);
  }
 }else{
  char line[40];
  if(!result_text(&finish,pilot,now,line))return;
  if(pilot==finish.lost){
   title_line(img,72,"SHIP DESTROYED",3);
   title_line(img,104,strstr(line,"RESPAWN"),5);
  }else title_line(img,89,line,4);
 }
}

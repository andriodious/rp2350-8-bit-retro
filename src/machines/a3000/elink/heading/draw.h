static unsigned number(const uint8_t *p){
 return ((unsigned)p[0]<<24)|(p[1]<<16)|(p[2]<<8)|p[3];
}
static void ring(int x,int y,int a,int b,int c){
 for(int j=0;j<=b;j++){
  int w=a;
  while(w>0 && w*w*b*b>a*a*(b*b-j*j))w--;
  int prev=w;
  if(j)while(prev<a && (prev+1)*(prev+1)*b*b<=a*a*(b*b-(j-1)*(j-1)))prev++;
  for(int sign=-1;sign<=1;sign+=2){
   box(x+w,y+sign*j,prev-w+1,1,c);
   box(x-prev,y+sign*j,prev-w+1,1,c);
  }
 }
}
#include "arrow.h"
static void instruments(const Panel *s,int mode,int accent){
 const uint8_t *v=s->nav;
 char b[40];
 int c=s->tracked?v[16]:0;
 text(12,6,accent,ROLE==21?"CMDR A":"CMDR B",2);
 text(180,9,7,mode==8?"PAUSED":"LIVE",1);
 text(290,9,accent,ROLE==21?"TARGET B":"TARGET A",1);
 box(12,27,456,1,accent);
 // Physical pixels are twice as tall as the logical rows.
 ring(176,94,154,42,4);ring(176,94,77,21,4);
 box(22,94,309,1,4);box(176,52,1,85,4);
 for(int i=1;i<35;i++){
  box(176-2*i,94-i,2,1,1);box(176+2*i,94-i,2,1,1);
 }
 text(236,37,7,"FWD",1);text(148,143,7,"AFT",1);
 ring(404,75,54,27,2);
 for(int i=-12;i<=12;i++){box(404+4*i,75,2,1,2);box(404,75+2*i,2,1,2);}
 if(c){
  int x=26+256*v[10]+v[11],y=94+(int8_t)v[12],h=(int8_t)v[13];
  int u=404+(int8_t)v[14],w=75+(int8_t)v[15];
  if(h){
   box(x-1,h>0?y-h:y,2,h>0?h+1:1-h,7);
   box(x-4,y-h,9,1,7);
  }
  int dx=(int8_t)v[26],dy=(int8_t)v[27];
  arrow(x,y,dx,dy,c);
  arrow(406,138,dx,dy,c);
  int tilt=(int8_t)v[28],heading=256*v[31]+v[32];
  if(dx||dy)snprintf(b,sizeof b,"HDG %03d  EL %+d",heading,tilt);
  else snprintf(b,sizeof b,"VERTICAL %+d",tilt);
  text(12,39,accent,b,1);
  int speed=(int16_t)(256*v[29]+v[30]);
  if(mode==8)text(12,221,7,"PAUSED",1);
  else if(speed==-32768)text(12,221,7,"CLOSING --",1);
  else{
   snprintf(b,sizeof b,"CLOSING %+d U/S",speed);
   text(12,221,speed>0?2:speed<0?6:7,b,1);
  }
  if(x>=161&&x<=191&&y>=87&&y<=101){
   box(x-17,y-2,4,5,c);box(x+14,y-2,4,5,c);
  }
  box(u-5,w-2,11,5,c);
  if(c==3)box(u-3,w-1,7,3,0);
  text(350,112,c,c==3?"AFT":c==6?"AHEAD":"ABEAM",1);
  snprintf(b,sizeof b,"RANGE %u",number(v+18));text(14,158,7,b,1);
  snprintf(b,sizeof b,"RIM %u",number(v+22));text(254,158,accent,b,1);
 }else text(14,158,6,"WAITING FOR BEARING",1);
 for(int j=0;j<6;j++){
  box(176-2*j,91+j,3,1,7);box(176+2*j,91+j,3,1,7);
 }
 box(176,91,2,6,7);
 bar(175,"FRONT",s->front,26,accent,s->tracked);
 bar(188,"REAR",s->rear,26,accent,s->tracked);
 bar(201,"ENERGY",s->energy,104,2,s->tracked);
 if(!c)text(14,222,7,"MENU / TAP",1);
 snprintf(b,sizeof b,"%s   HITS %u",s->buttons&1?"FIRE":"    ",s->hits);
 text(270,222,accent,b,1);
}

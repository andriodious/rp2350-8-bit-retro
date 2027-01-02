#include "address.h"
static void commander(char *buf,int pilot,unsigned suffix){
 if(suffix&&suffix<=255)snprintf(buf,32,"CMDR %c / .%u",'A'+pilot,suffix);
 else snprintf(buf,32,"CMDR %c",'A'+pilot);
}
#include "actions.inc"
static void scores(const Panel *s){
 char b[64];
 box(18,95,444,1,7);
#ifdef LINK_DUEL
 text(18,103,7,"TWO PLAYER",1);text(302,103,7,"HITS",1);text(400,103,7,"LOST",1);
#else
 snprintf(b,sizeof b,"TEAM KILLS %u",s->team);text(18,103,7,b,1);
 text(302,103,7,"SCORE",1);text(400,103,7,"LOST",1);
#endif
 for(int i=0;i<2;i++){
  int y=118+i*15,c=i?6:3;
  commander(b,i,s->suffix[i]);text(18,y,c,b,1);
  snprintf(b,sizeof b,"%6u",s->points[i]);text(287,y,c,b,1);
  snprintf(b,sizeof b,"%6u",s->loss[i]);text(376,y,c,b,1);
 }
 actions(s);
#ifdef LINK_SOUND
 sound_strip();
#else
 snprintf(b,sizeof b,"FRONT %u   REAR %u   ENERGY %u",s->front,s->rear,s->energy);
 text(18,205,7,b,1);
#endif
}

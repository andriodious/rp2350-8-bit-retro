#include <stdbool.h>
extern void audio_get(bool *,unsigned *);
static void sound_strip(void){
 bool on;unsigned vol;char b[24];
 audio_get(&on,&vol);
 if(vol>100)vol=100;
 box(12,192,170,24,on?2:6);
 text(38,201,0,on?"SOUND ON":"SOUND OFF",1);
 snprintf(b,sizeof b,"VOLUME %u%%",vol);text(208,201,7,b,1);
 box(20,227,440,3,1);box(20,227,440*vol/100,3,on?2:6);
 box(15+440*vol/100,221,11,15,7);
}

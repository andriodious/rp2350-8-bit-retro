#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "panel.h"
#include "lcd/font.h"
static uint32_t (*canvas)[61];
static void box(int x,int y,int w,int h,int c){
    for(int j=y;j<y+h && j<240;j++)for(int i=x;i<x+w && i<480;i++){
        unsigned shift=(i&7)*4;
        uint32_t *p=&canvas[j][i/8];
        *p=(*p&~(15u<<shift))|((uint32_t)c<<shift);
    }
}
static void text(int x,int y,int color,const char *s,int scale){
    for(;*s;s++,x+=12*scale){
        const char *p=strchr(alphabet,*s);
        if(!p)continue;
        for(int j=0;j<7;j++)for(int i=0;i<5;i++)
            if(glyphs[p-alphabet][j]&(16>>i))box(x+2*i*scale,y+j*scale,2*scale,scale,color);
    }
}
static void bar(int y,const char *label,unsigned v,unsigned max,int c,int valid){
    char b[16];
    text(18,y,7,label,1);
    for(int i=0;i<20;i++)box(136+i*13,y,10,6,valid && i*max<v*20?c:1);
    snprintf(b,sizeof b,"%3u",v);
    text(414,y,valid?c:7,valid?b:" --",1);
}
#ifdef LINK_SCAN
#ifdef LINK_HEADING
#include "heading/draw.h"
#else
#include "scanner/draw.h"
#endif
#endif
#ifdef LINK_SCORE
#ifdef LINK_SOUND
#include "score/sound.inc"
#endif
#include "score/board.inc"
#endif
#ifdef LINK_STARTUP
#include "startup/status.inc"
#endif
void render(uint32_t fb[240][61],const Panel *s){
    canvas=fb;
    for(int j=0;j<240;j++){memset(fb[j],0,240);fb[j][60]=8;}
    char buf[64];
    int fresh=s->requests && s->age<2000;
#ifdef LINK_STATUS
    if(!fresh || (s->link&128)){
        int accent=ROLE==239?6:3;
        int mode=fresh?s->link&15:0;
        int status=!fresh || (s->link&64);
#ifdef LINK_SCAN
        if(!status && (mode==7||mode==8)){instruments(s,mode,accent);return;}
#endif
        box(0,0,480,2,accent);
        if(s->back){
            text(18,13,accent,"ELITE LINK",2);
            box(270,5,198,30,s->back==2?6:accent);
            text(286,16,0,s->back==2?"TAP TO CONFIRM":"BACK TO A3000",1);
        }else text(60,10,accent,"ELITE LINK",3);
#ifdef LINK_SCORE
        commander(buf,ROLE==239,station_suffix(s->wifi));
        text(18,42,7,buf,1);
#else
        text(18,42,7,ROLE==239?"CMDR B / .239":"CMDR A / .21",1);
#endif
        text(322,42,accent,status?"LINK STATUS":"INSTRUMENTS",1);
        box(18,56,444,1,accent);
        if(status){
            text(18,66,7,"WIFI",1);text(132,66,accent,s->wifi,1);
            text(18,80,7,"NIMBUS",1);text(132,80,!fresh?7:s->pad?2:6,!fresh?"--":s->pad?"CONNECTED":"WAITING",1);
        }else{
            snprintf(buf,sizeof buf,"HITS %u   X %d   Y %d",s->hits,s->x,s->y);
            text(18,66,accent,buf,1);
            text(18,80,7,s->buttons&1?"FIRING":s->buttons&16?"REPAIR":"FLIGHT CONTROLS",1);
        }
#ifdef LINK_SCORE
        if(status&&(mode==7||mode==8||mode==9)){scores(s);return;}
#endif
#ifdef LINK_STARTUP
        if(status&&startup_screen(s,mode,accent,fresh))return;
#endif
        bar(102,"FRONT",s->front,26,accent,fresh&&s->valid);
        bar(118,"REAR",s->rear,26,accent,fresh&&s->valid);
        bar(134,"ENERGY",s->energy,104,2,fresh&&s->valid);
        const char *labels[]={"WAITING FOR RELAY","LOAD COCKPITS","CONNECT PADS","FIRE TO START","READY / WAIT","PRESS FIRE TO JOIN","RELEASE FIRE","LIVE","PAUSED / X","CENTRE PAD"};
        const char *msg=mode<10?labels[mode]:"WAIT";
#ifdef LINK_NATIVE
        if(mode==0)msg="WAIT FOR PEER";
        if(mode==1){snprintf(buf,sizeof buf,"BOOT %u / 2180",s->tick);msg=buf;}
        if(mode==10){snprintf(buf,sizeof buf,"ERROR %u",s->tick);msg=s->tick==2?"CHECK SD CARD":buf;}
#endif
        if(!fresh&&s->requests)msg="LINK LOST";
        box(12,155,456,35,mode==5?6:1);
        text(240-12*strlen(msg),165,mode==5?0:7,msg,2);
#if defined(LINK_SOUND) && defined(LINK_SCORE)
        sound_strip();
#else
        text(24,198,accent,mode==5?(ROLE==239?"COMMANDER A IS READY":"COMMANDER B IS READY"):mode==4?"WAITING FOR OTHER COMMANDER":mode==7?"FLIGHT CONTINUES":"A3000 / TWO PLAYER",1);
        text(24,221,7,"TAP OR MENU / SWITCH VIEW",1);
        box(444,221,10,5,s->seconds%2?accent:1);
#endif
        return;
    }
#endif
    box(0,0,480,28,1);
    text(16,7,7,ROLE==239?"CMDR B":"CMDR A",2);
    text(230,11,3,ROLE==239?"ELITE LINK  /  .239":"ELITE LINK  /  .21",1);
    text(18,36,3,"WI-FI",1); text(128,36,7,s->wifi,1);
    text(18,49,3,"DESKTOP",1);
    text(128,49,fresh?2:6,fresh?"LIVE":s->requests?"STALE":"WAITING",1);
    snprintf(buf,sizeof buf,"RX %u",s->requests);
    text(290,49,7,buf,1);
    box(16,62,448,1,1);
    text(18,69,3,"AUTO PAD",1);
    snprintf(buf,sizeof buf,"X%4d  Y%4d",s->x,s->y);
    text(136,69,7,fresh?buf:"IDLE",1);
    const char *cmd=s->buttons&16?"REPAIR":s->buttons&32?"SHIELDS":s->buttons&1?"FIRE":s->buttons&2?"THRUST":s->buttons&8?"BRAKE":"COAST";
    if(fresh)text(354,69,6,cmd,1);
    text(18,82,3,"POWER",1);
    text(136,82,7,!fresh?"--":s->u>0?"LASERS":s->u<0?"SHIELDS":s->v>0?"ENGINES":s->v<0?"BALANCE":"NO CHANGE",1);
    snprintf(buf,sizeof buf,"HITS %u",s->hits);
    text(354,82,7,buf,1);
    bar(98,"FRONT",s->front,26,3,s->valid);
    bar(111,"REAR",s->rear,26,3,s->valid);
    bar(124,"ENERGY",s->energy,104,2,s->valid);
    bar(137,"CRUSH %",s->damage,36,6,s->valid);
    bar(150,"WEAR",s->wear,104,4,s->valid);
    box(16,163,448,1,1);
    text(18,171,7,!s->requests?"AWAITING TEST":s->scenario?"FLIGHT CHECK":"DOGFIGHT",1);
    unsigned limit=s->scenario?135:285;
    snprintf(buf,sizeof buf,"TICK %3u / %u",s->tick,limit);
    if(s->requests)text(280,171,7,buf,1);
    box(18,183,444,3,1);
    box(18,183,444*(s->tick>limit?limit:s->tick)/limit,3,3);
    text(18,194,s->result==1?2:s->result==2?4:6,s->result==1?"PASS":s->result==2?"FAIL":fresh?"RUNNING":s->requests?"LINK LOST":"STANDBY",2);
    snprintf(buf,sizeof buf,"RAM ONLY   /   NO SD   /   %us",s->seconds);
    buf[strlen(buf)-1]='S';
    text(18,222,3,buf,1);
    box(444,222,12,6,s->seconds%2?2:3);
}

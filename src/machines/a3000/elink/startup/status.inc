// Native panel state, independent of network and input handling.
static int startup_screen(const Panel *s,int mode,int accent,int fresh){
 if(mode>6 || (!fresh && s->requests))return 0;
 char line[40];
 unsigned frame=s->tick>2180?2180:s->tick;
 int boot=!s->requests||mode==1;
 const char *title=boot?"BOOTING ELITE":mode==0?"WAITING FOR PEER":"PEER CONNECTED";
 const char *prompt;
 if(boot){
  snprintf(line,sizeof line,"%u%%",frame*100/2180);
  prompt=line;
 }else if(!mode)prompt="START ELITE LINK ON THE OTHER PRESTO";
 else if(mode==4)prompt="READY / WAITING FOR OTHER COMMANDER";
 else if(mode==6)prompt="RELEASE FIRE";
 else if(!s->pad)prompt="CONNECT NIMBUS";
 else prompt="PRESS FIRE TO JOIN";
 box(18,98,444,1,accent);
 text(240-12*(int)strlen(title),112,boot||!mode?accent:2,title,2);
 if(boot){
  box(24,141,432,10,1);box(24,141,432*frame/2180,10,accent);
  text(240-12*(int)strlen(prompt),163,7,prompt,2);
  snprintf(line,sizeof line,"%u / 2180",frame);
  text(240-6*(int)strlen(line),191,7,line,1);
 }else{
  const char *detail=mode==5?(ROLE==239?"COMMANDER A IS READY":"COMMANDER B IS READY"):mode==4?"YOU ARE READY":mode?"BOTH PRESTOS ONLINE":"YOU CAN JOIN IN EITHER ORDER";
  text(240-6*(int)strlen(detail),141,7,detail,1);
  int scale=strlen(prompt)<=18?2:1;
  box(12,161,456,32,mode?accent:1);
  text(240-6*scale*(int)strlen(prompt),177-7*scale/2,mode?0:7,prompt,scale);
 }
 text(18,221,7,"A3000 / TWO PLAYER",1);
 box(444,221,10,5,s->seconds%2?accent:1);
 return 1;
}

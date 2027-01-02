#ifdef LINK_STARTUP
#define FLIGHT_LABEL "LINK ACTIVE / MENU FOR COCKPIT"
#else
#define FLIGHT_LABEL "LIVE / TAP ABOVE OR MENU TO RETURN"
#endif
static void actions(const Panel *s){
 char line[40];
 if(s->ended){
  snprintf(line,sizeof line,"CMDR %c ENDED LINK - RETURNING TO A3000",s->ended==1?'A':'B');
  text(18,153,6,line,1);
  text(18,173,7,s->ack?"BOTH STOPPED":"LOCAL STOP / PEER UNCONFIRMED",1);
  return;
 }
#ifdef LINK_HYPER
 if(s->solo&&!s->paused&&!s->confirm){
  text(18,147,3,s->solo>1?"REGROUPING":s->vote?"WAITING FOR OTHER PILOT":s->offer?"SOLO / LINK RESTORED":"HYPERSPACE / SOLO FLIGHT",1);
  box(12,161,222,25,s->offer?3:1);box(246,161,222,25,6);
  text(68,170,s->offer?0:7,s->vote?"READY":s->offer?"REGROUP":"WAIT",1);
  text(291,170,0,"END LINK",1);return;
 }
#endif
#ifdef LINK_RALLY
 if(!s->paused&&!s->confirm&&s->connected){
  text(18,147,3,s->team==1?"WAITING FOR OTHER PILOT":s->team==2?"REGROUP REQUESTED - TAP ACCEPT":FLIGHT_LABEL,1);
  box(12,161,144,25,3);box(168,161,144,25,7);box(324,161,144,25,6);
  text(60,170,0,"PAUSE",1);text(205,170,0,s->team==1?"CANCEL":s->team==2?"ACCEPT":"REGROUP",1);
  text(360,170,0,"END LINK",1);return;
 }
#endif
 if(s->confirm)strcpy(line,"END LINK AND RETURN BOTH TO A3000?");
 else if(!s->connected)strcpy(line,"LINK LOST / COMBAT PAUSED");
 else if(s->waiting)strcpy(line,"READY / WAITING FOR OTHER PILOT");
 else if(s->paused)snprintf(line,sizeof line,"PAUSED BY CMDR %c / BOTH RESUME",s->by==1?'A':'B');
 else strcpy(line,FLIGHT_LABEL);
 text(18,147,s->paused?6:2,line,1);
 box(12,161,222,25,3);box(246,161,222,25,6);
 text(68,170,0,s->confirm?"CANCEL":s->paused?(s->waiting?"READY":"RESUME"):"PAUSE",1);
 text(291,170,0,s->confirm?"CONFIRM END":"END LINK",1);
}

// Only automatically re-stage a simulated pilot. A player may remain parked.
static unsigned stall_resets,stall_pc,stall_phase;
static void progress_check(bool automatic,bool fresh,unsigned now){
 static int32_t previous[12];
 static unsigned since,baseline,prior_recoveries;
 static bool armed;
 if(!automatic||!fresh||!playing||fault){armed=false;return;}
#ifdef LINK_SYNC
 watch_draw(now);
#endif
 if(!armed||prior_recoveries!=recoveries||memcmp(previous,pose,sizeof previous)){
  memcpy(previous,pose,sizeof previous);since=now;baseline=frame;
  prior_recoveries=recoveries;armed=true;return;
 }
#ifdef LINK_SYNC
 // If drawing and steering both stop, capture the input state before restoring.
 if((now-since<4000||frame-baseline<16)&&
    (now-since<1600||now-draw_time<1500||frame-baseline<8||status_view))return;
 trace_stop(now);
#else
 if(now-since<4000||frame-baseline<16)return;
#endif
 stall_pc=cpu.r[15];stall_phase=get(0x5a90c);
 if(fault)return;
 stall_resets++;armed=false;
 recover_guest();
 inject(peer.pose);
}

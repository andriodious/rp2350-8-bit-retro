static unsigned guest_drawn;
static struct {unsigned pc,lr,mode,depth,stage,draw,ms,mouse,poll,head,tail,frame;} stall_trace;
static unsigned last_draw,draw_time;
static void watch_draw(unsigned now){
 if(guest_drawn!=last_draw){last_draw=guest_drawn;draw_time=now;}
}
static void trace_stop(unsigned now){
 stall_trace.pc=cpu.r[15];stall_trace.lr=cpu.r[14];stall_trace.mode=m.mode;
 stall_trace.depth=m.tail-m.head;stall_trace.stage=m.stage;
 stall_trace.draw=guest_drawn;stall_trace.ms=now-draw_time;
 stall_trace.mouse=m.mouse;stall_trace.poll=m.poll_steps;stall_trace.head=m.head;
 stall_trace.tail=m.tail;stall_trace.frame=frame;
}

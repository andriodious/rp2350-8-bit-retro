#include "clips.inc"
// Only the audio consumer advances the sample cursor. A new round can
// request the same effect twice, so use a mailbox cleared after pickup.
static atomic_uint pending_cue;
void link_cue(bool lost){
 atomic_store_explicit(&pending_cue,lost?2:1,memory_order_release);
}
static bool cue_next(int *out){
 static const int16_t *clip;
 static unsigned left;
 if(atomic_load_explicit(&pending_cue,memory_order_acquire)){
  unsigned id=atomic_exchange_explicit(&pending_cue,0,memory_order_acq_rel);
  clip=id==2?game_over:rolling;
  left=(id==2?sizeof game_over:sizeof rolling)/sizeof *clip;
 }
 if(!left)return false;
 *out=*clip++;left--;return true;
}

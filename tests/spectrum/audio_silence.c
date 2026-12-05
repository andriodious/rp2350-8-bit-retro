/* Exercise Spectrum's complete PWM driver using the established hardware mocks. */
#define AUDIO_SOURCE "../../../src/machines/spectrum/audio.c"
#define AUDIO_PCM_GAIN 1
#define C64_AUDIO_EXTREMA 1
#define HAS_AUDIO_CLOCK_FRACTION 0
#define sid_add_sample spectrum_add_sample
#define main c64_schedule_main_unused
#include "../c64/audio_host/audio_host.c"
#undef main

static void block(int sample, uint32_t *out) {
 for(unsigned i=0;i<B;i++)spectrum_add_sample(sample,sample);
 fill(out);
}
int main(void) {
 test_pcm();test_ring();test_init_and_irq();
 uint32_t out[B];
 /* Boot/no samples, zero PCM and positive/negative DC all end at pin-low. */
 const int silence[]={0,128,-24000,24000};
 for(unsigned s=0;s<sizeof(silence)/sizeof(*silence);s++) {
  reset_audio();audio_set(1,100);fill(out);
  for(unsigned i=0;i<B;i++)check_word(out[i],0);
  for(unsigned b=0;b<(IDLE_SAMPLES+RAMP_SAMPLES)/B+2;b++)block(silence[s],out);
  for(unsigned i=0;i<B;i++)check_word(out[i],0);
  assert(idle_pwm_gain==0);
  /* A beep wakes output; normal Spectrum gain resumes after the ramp. */
  for(unsigned b=0;b<RAMP_SAMPLES/B+1;b++) {
   for(unsigned i=0;i<B;i++)spectrum_add_sample(i&1?24000:-24000,i&1?24000:-24000);
   fill(out);
  }
  assert(idle_pwm_gain==RAMP_SAMPLES);
  block(24000,out);check_word(out[B-1],887);
  /* Missing producer data must not be misclassified as sustained silence. */
  unsigned q=quiet_samples;
  for(unsigned b=0;b<(IDLE_SAMPLES+RAMP_SAMPLES)/B+2;b++)fill(out);
  assert(quiet_samples==q&&idle_pwm_gain==RAMP_SAMPLES);
 }
 /* Short beeps are attenuated by the shared attack ramp, but are not erased. */
 reset_audio();audio_set(1,100);
 for(unsigned i=0;i<B;i++)spectrum_add_sample(i&1?24000:-24000,i&1?24000:-24000);
 fill(out);assert(out[B-1]!=0&&idle_pwm_gain==B);
 puts("PASS Spectrum: exhaustive PCM/volume, DMA, silence/DC, wake, mute, starvation and short beep");
 return 0;
}

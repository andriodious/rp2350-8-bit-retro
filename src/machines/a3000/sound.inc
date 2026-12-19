#ifdef AUDIO_OUT
void audio_push(int,unsigned);
#endif
// MEMC reloads the active range from the queued start and inclusive end.
// One VIDC frame is eight consecutive logarithmic bytes, mixed to mono.
// Decode each sign/exponent/mantissa byte once at compile time. The 512-byte
// table is in SRAM alongside the mixer so a sample never needs a flash read.
#define VIDC_PAIR(e,m) (((16+(m))<<(e))-16), -(((16+(m))<<(e))-16)
#define VIDC_FOUR(e,m) VIDC_PAIR(e,m),VIDC_PAIR(e,m+1),VIDC_PAIR(e,m+2),VIDC_PAIR(e,m+3)
#define VIDC_ROW(e) VIDC_FOUR(e,0),VIDC_FOUR(e,4),VIDC_FOUR(e,8),VIDC_FOUR(e,12)
#ifdef ARC_LCD
__attribute__((section(".data.vidc_pcm")))
#endif
static const int16_t vidc_pcm[256]={
    VIDC_ROW(0),VIDC_ROW(1),VIDC_ROW(2),VIDC_ROW(3),
    VIDC_ROW(4),VIDC_ROW(5),VIDC_ROW(6),VIDC_ROW(7)
};
#undef VIDC_ROW
#undef VIDC_FOUR
#undef VIDC_PAIR
static inline int linear(unsigned v){return vidc_pcm[v];}
static void reload_audio(Bus*b){
    if(b->queued){
        b->soundbase=b->reg[4];b->soundend=b->reg[5]+16;b->queued=0;
        b->ioc[32]|=2;b->reloads++;
    }
    b->soundpos=b->soundbase;
}
static void sound_step(Bus*b,unsigned dt){
    if(!(b->control&0x800)||!b->soundend)return;
    unsigned period=64*((b->vid[48]&255)+2);
    b->audio_time+=dt;
    if(b->audio_time<period)return;
    b->audio_time-=period;
    if(b->soundpos>=b->soundend)reload_audio(b);
    if(b->soundpos>=b->soundend||b->soundend>RAM_SIZE)return;
    volatile u32 *src=b->ram+b->soundpos/4;
    int mix=0;
    for(int i=0;i<2;i++){
        u32 w=src[i];
        if(w)for(int j=0;j<4;j++,w>>=8)mix+=linear(w&255);
    }
    b->soundpos+=8;b->samples++;
    if(mix)b->audible++;
    if(b->soundpos==b->soundend)reload_audio(b);
#ifdef AUDIO_OUT
    audio_push(mix,period);
#endif
}

#include "volume.h"
#include <stdatomic.h>
#include <stdbool.h>
atomic_bool muted,turbo_audio;
atomic_uint volume=DEFAULT_VOLUME;
void audio_set(int on,int percent){
    if(percent>=0)volume=percent>100?100:(unsigned)percent;
    if(on>=0)muted=!on;
}
#include <stdint.h>

#ifndef HOST_AUDIO
#include "board.h"
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#endif
// Keep the mixed signal at 16 bits until the final PWM conversion.
// At 266 MHz, 4 x 4256 clocks = one sample. Keep the original carrier
// available for A/B listening tests with the same CPU and note scheduler.
#ifdef A3000_PRECISE_PWM
enum { PWM_PERIOD=4256 };
#else
enum { PWM_PERIOD=2048 };
#endif
enum { CAPACITY=2048, MASK=CAPACITY-1, CENTRE=PWM_PERIOD/2, ONE=65536 };
static int16_t pcm[CAPACITY];
static atomic_uint head,tail;
// Producer-side snapshot. The depth diagnostic is only updated at hop
// boundaries and can be stale during silence, startup or a turbo drain.
bool audio_queue_ready(void){
    unsigned w=atomic_load_explicit(&tail,memory_order_relaxed);
    return w-atomic_load_explicit(&head,memory_order_acquire)>=CAPACITY/2;
}
static unsigned fraction;
unsigned drops;
atomic_uint stalls,played;
atomic_uint depth,step_q16;
static inline void enqueue_pcm(int level){
    if(level>14080)level=14080;
    if(level< -14080)level=-14080;
    unsigned w=atomic_load_explicit(&tail,memory_order_relaxed);
    if(w-atomic_load_explicit(&head,memory_order_acquire)<CAPACITY){
        pcm[w&MASK]=level;atomic_store_explicit(&tail,w+1,memory_order_release);
    }else drops++;
}
void audio_push(int value,unsigned period){
    static int sum;
    static unsigned accumulated;
    // Two 768-tick VIDC frames fill three 512-tick output bins. Preserve
    // the weighted sum across rate changes and clip only completed bins.
    if(period==768 && (accumulated==0 || accumulated==256)){
        if(!accumulated){
            enqueue_pcm(value);
            sum=value*256;accumulated=256;
        }else{
            enqueue_pcm((sum+value*256)/512);
            enqueue_pcm(value);
            sum=0;accumulated=0;
        }
        return;
    }
    while(period){
        unsigned n=512-accumulated;
        if(n>period)n=period;
        sum+=value*(int)n;accumulated+=n;period-=n;
        if(accumulated==512){
            int level=sum/512;
            enqueue_pcm(level);
            accumulated=0;sum=0;
        }
    }
}
// Like the C64, shut down the PWM carrier after ~93 ms of steady
// samples and ease the bias in/out over ~23 ms, here at 15,625 Hz.
// MEMC can stop DMA entirely. Allow a short underrun without pumping.
enum { IDLE_SAMPLES=1452, RAMP_SAMPLES=360, DMA_TIMEOUT=3906 };
atomic_uint pwm_gain;
static unsigned gate(int out,bool sample,bool playing){
    static unsigned gain,quiet=IDLE_SAMPLES,missing,last,mute_start,mute_gain;
    static bool was_playing;
    static int previous;
    if(!playing){
        if(was_playing){mute_start=last;mute_gain=last?RAMP_SAMPLES:0;}
        quiet=IDLE_SAMPLES;
        gain=0;
        if(mute_gain)mute_gain--;
    }else{
        if(sample){
            missing=0;
            if(out!=previous)quiet=0;
            else if(quiet<IDLE_SAMPLES)quiet++;
        }else if(missing<DMA_TIMEOUT && ++missing==DMA_TIMEOUT)quiet=IDLE_SAMPLES;
        if(quiet==IDLE_SAMPLES){if(gain)gain--;}
        else if(gain<RAMP_SAMPLES)gain++;
    }
    if(sample)previous=out;
    was_playing=playing;
    unsigned level=playing?(unsigned)(CENTRE+out):mute_start;
    atomic_store_explicit(&pwm_gain,gain,memory_order_relaxed);
    unsigned g=playing?gain:mute_gain;
    if(g!=RAMP_SAMPLES){
#ifdef A3000_PRECISE_PWM
        // Evaluate 3t^2 - 2t^3 with less rounding near zero, still in 32 bits.
        _Static_assert(RAMP_SAMPLES==360,"smoothstep scale");
        unsigned smooth=(g*g*(3*RAMP_SAMPLES-2*g)+500)/1000;
        level=(level*smooth+23328)/46656;
#else
        unsigned smooth=g*g*(3*RAMP_SAMPLES-2*g)/(RAMP_SAMPLES*RAMP_SAMPLES);
        level=level*smooth/RAMP_SAMPLES;
#endif
    }
    last=level;return level;
}
// Waveform-similarity overlap-add. Each hop plays at the original sample
// rate. Queue depth sets the distance between hops, independently of the
// selected waveform alignment. Only the DMA consumer reads this state.
enum { HOP=128, OVERLAP=64, SEARCH=96, NEED=HOP+OVERLAP+SEARCH };
static int16_t overlap[OVERLAP];
static unsigned align_wave(unsigned h){
    unsigned best=SEARCH/2,lowest=~0u;
    for(unsigned n=0;n<=SEARCH;n++){
        // Closest candidates first. Silence and a continuous waveform
        // usually match immediately. Distant candidates must improve it.
        unsigned offset=SEARCH/2+((n&1)?(n+1)/2:0u-n/2);
        int distance=(int)offset-SEARCH/2;
        unsigned cost=(unsigned)(distance*distance)/8;
        if(cost>=lowest)break;
        // Sparse comparisons bound execution time inside the refill IRQ.
        for(unsigned i=0;i<OVERLAP;i+=4){
            int d=pcm[(h+offset+i)&MASK]-overlap[i];
            cost+=(unsigned)(d<0?-d:d);
            if(cost>=lowest)break;
        }
        if(cost<lowest){lowest=cost;best=offset;}
    }
    return best;
}
#include "note_mix.h"
#ifdef A3000_ELITE_LINK
#include "elink/cues/player.h"
#endif
static unsigned audio_sample(int music){
    static bool running,have_overlap;
    static unsigned phase,start,advance_by;
    static int level,rate=ONE*3/4;
    unsigned h=atomic_load_explicit(&head,memory_order_relaxed);
    unsigned w=atomic_load_explicit(&tail,memory_order_acquire),used=w-h;
    // Discard accelerated PCM on the consumer core, using the normal mute ramp.
    if(atomic_load_explicit(&turbo_audio,memory_order_relaxed)){
        running=have_overlap=false;phase=fraction=level=0;
        atomic_store_explicit(&head,w,memory_order_release);
        return gate(0,false,false);
    }
    if(!running && used>=640){
        running=true;phase=0;rate=ONE*3/4;have_overlap=false;
    }
    bool sample=running && used;
    if(sample && (phase || used>=NEED)){
        if(!phase){
            // At 40% speed retain ~560 samples, rising to ~1000 at 1x.
            int target=((int)used-NEED)*ONE/768;
            if(target<ONE/8)target=ONE/8;
            if(target>ONE*5/4)target=ONE*5/4;
            int change=(target-rate)/6;
            if(change>ONE/24)change=ONE/24;
            if(change< -ONE/24)change= -ONE/24;
            rate+=change;
            if(used<NEED+96 && rate>ONE/4)rate=ONE/4;
            fraction+=(unsigned)rate*HOP;
            advance_by=fraction>>16;fraction&=65535;
            // A sudden slowdown can leave too little for the next overlap,
            // causing a premature switch to draining at full speed. Keep one
            // window when possible. Always advance at least the minimum rate
            // so a genuinely stopped source still drains.
            unsigned safe=used-NEED;
            if(safe<HOP/8)safe=HOP/8;
            if(advance_by>safe)advance_by=safe;
            if(used>1408)advance_by+=(used-1408)/2;
            depth=used;step_q16=rate;
            start=h+(have_overlap?align_wave(h):0);
        }
        int next=pcm[(start+phase)&MASK];
        if(phase<OVERLAP){
            if(have_overlap)next=(overlap[phase]*(int)(OVERLAP-phase)+next*(int)phase)/OVERLAP;
            overlap[phase]=pcm[(start+HOP+phase)&MASK];
        }
        level=next;
        if(++phase==HOP){
            phase=0;have_overlap=true;
            atomic_store_explicit(&head,h+advance_by,memory_order_release);
        }
    }else if(sample){
        // Drain the final partial hop instead of looping on a stopped DMA.
        level=pcm[h&MASK];have_overlap=false;
        atomic_store_explicit(&head,h+1,memory_order_release);
    }else{
        if(running){stalls++;running=false;}
        level=level*7/8;
    }
    // Preserve the analogue gain and midpoint at either PWM period.
    unsigned vol=atomic_load_explicit(&volume,memory_order_relaxed);
    int mix=level+music;
#ifdef A3000_ELITE_LINK
    extern unsigned link_role;
    int effect;
    if(link_role&&cue_next(&effect)){mix=effect/2;sample=true;}
#endif
    if(mix>14080)mix=14080;
    if(mix< -14080)mix=-14080;
#ifdef A3000_PRECISE_PWM
    // 4256/2048 = 133/64. Round once, symmetrically about half duty.
    int out=(mix*(int)vol*133+(mix<0?-51200:51200))/102400;
#else
    int out=(mix*(int)vol+(mix<0?-800:800))/1600;
#endif
    bool playing=!atomic_load_explicit(&muted,memory_order_relaxed) && vol;
    // Only the playback core writes this diagnostic counter.
    static unsigned audible;
    if(playing&&out)atomic_store_explicit(&played,++audible,memory_order_relaxed);
    return gate(out,sample || music!=0,playing);
}
#ifdef HOST_AUDIO
atomic_uint arc_notes[3];
static unsigned audio_next(void){return audio_sample(0);}
#endif
static void audio_block(uint16_t *dst,unsigned count){
    if(notes_begin()){
        for(unsigned j=0;j<count;j++)dst[j]=audio_sample(notes_mix());
    }else{
        for(unsigned j=0;j<count;j++)dst[j]=audio_sample(0);
    }
}
#ifndef HOST_AUDIO
#include "hardware/dma.h"
#include "hardware/clocks.h"
#include "hardware/irq.h"

// As in common/sound.c, each DMA channel rewinds its own read address.
// A halfword peripheral write is replicated to both PWM channels, including
// the Presto's B output. The LCD has higher priority and uses DMA IRQ 2.
enum { BLOCK=64, RING_BITS=7, SAMPLE_HZ=15625 };
_Static_assert(BLOCK*sizeof(uint16_t)==(1u<<RING_BITS),"DMA ring size");
static uint16_t buffers[2][BLOCK] __attribute__((aligned(1u<<RING_BITS)));
static unsigned channels[2];
atomic_uint audio_us,audio_late,audio_blocks;
unsigned audio_core;
static void refill_irq(void){
    static unsigned last,total,late,blocks;
    unsigned start=time_us_32();
    bool missed=last && start-last>64*BLOCK*3/2;
    last=start;
    for(unsigned i=0;i<2;i++){
        unsigned ch=channels[i];
        if(!dma_irqn_get_channel_status(1,ch))continue;
        dma_irqn_acknowledge_channel(1,ch);
        // A flash lockout can leave both IRQs pending. Never refill a
        // playing buffer, or start a refill just before a chain transfer.
        if(dma_channel_is_busy(ch) || dma_hw->ch[channels[i^1]].transfer_count<BLOCK/4){
            missed=true;
            continue;
        }
        audio_block(buffers[i],BLOCK);
        atomic_thread_fence(memory_order_release);
        if(dma_channel_is_busy(ch))missed=true;
        blocks++;
    }
    if(missed)audio_late=++late;
    total+=time_us_32()-start;
    atomic_store_explicit(&audio_us,total,memory_order_relaxed);
    atomic_store_explicit(&audio_blocks,blocks,memory_order_relaxed);
}
bool audio_start(void){
    unsigned pin=BOARD_AUDIO_PWM_PIN,slice=pwm_gpio_to_slice_num(pin);
    unsigned divisor=clock_get_hz(clk_sys)/SAMPLE_HZ;
    if(!divisor || divisor>65535)return false;
    int timer=dma_claim_unused_timer(false);
    if(timer<0)return false;
    for(unsigned i=0;i<2;i++){
        int ch=dma_claim_unused_channel(false);
        if(ch<0){
            if(i)dma_channel_unclaim(channels[0]);
            dma_timer_unclaim(timer);
            return false;
        }
        channels[i]=ch;
    }
    pwm_config cfg=pwm_get_default_config();
    pwm_config_set_wrap(&cfg,PWM_PERIOD-1);
    pwm_init(slice,&cfg,true);
    pwm_set_gpio_level(pin,0);
    gpio_set_function(pin,GPIO_FUNC_PWM);
#ifndef A3000_PRECISE_PWM
    dma_timer_set_fraction(timer,1,divisor);
#endif
    for(unsigned i=0;i<2;i++){
        unsigned ch=channels[i];
        dma_channel_config config=dma_channel_get_default_config(ch);
        channel_config_set_transfer_data_size(&config,DMA_SIZE_16);
        channel_config_set_read_increment(&config,true);
        channel_config_set_write_increment(&config,false);
        channel_config_set_ring(&config,false,RING_BITS);
        channel_config_set_dreq(&config,dma_get_timer_dreq(timer));
        channel_config_set_chain_to(&config,channels[i^1]);
        dma_channel_configure(ch,&config,&pwm_hw->slice[slice].cc,buffers[i],BLOCK,false);
        dma_irqn_acknowledge_channel(1,ch);
        dma_irqn_set_channel_enabled(1,ch,true);
    }
    audio_core=get_core_num();
    irq_set_exclusive_handler(DMA_IRQ_1,refill_irq);
    irq_set_priority(DMA_IRQ_1,0x80);
    irq_set_enabled(DMA_IRQ_1,true);
#ifdef A3000_PRECISE_PWM
    // Phase the DMA requests away from the PWM wrap. The channels
    // remain idle until both 64-sample buffers and the IRQ are ready.
    pwm_set_counter(slice,CENTRE);
    dma_timer_set_fraction(timer,1,divisor);
#endif
    dma_channel_start(channels[0]);
    return true;
}
#endif

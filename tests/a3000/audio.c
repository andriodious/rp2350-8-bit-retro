#include <assert.h>
#include <stdio.h>
#define HOST_AUDIO
#include <audio.c>
#include "bus.h"
#include "sound.inc"
#include "plugin_audio.h"
static void test_plugin_audio(void){
    plugin_audio_request(75,0);
    plugin_audio_poll(true,74999);
    assert(turbo_audio);
    plugin_audio_poll(true,75000);
    assert(!turbo_audio);
    plugin_audio_request(65535,0);
    plugin_audio_request(0,1);
    assert(!turbo_audio);
    uint32_t t=0xfffffff0u;
    plugin_audio_request(1000,t);
    assert(turbo_audio && !accelerated && !muted && volume==25);
    plugin_audio_poll(true,t+999999);
    assert(turbo_audio);
    plugin_audio_request(1000,t+999999);
    plugin_audio_turbo(true);
    plugin_audio_turbo(false);
    plugin_audio_poll(true,t+1999998);
    assert(turbo_audio);
    audio_set(0,37);
    plugin_audio_poll(true,t+1999999);
    assert(!turbo_audio && muted && volume==37);
    audio_set(1,25);
    plugin_audio_request(1000,0);
    plugin_audio_turbo(true);
    plugin_audio_poll(true,1000000);
    assert(turbo_audio && !mute_duration_us);
    plugin_audio_turbo(false);
    assert(!turbo_audio);
    plugin_audio_request(1000,0);
    plugin_audio_poll(false,1);
    assert(!turbo_audio && !mute_duration_us);
    puts("Plugin timed mute, timer wrap, retrigger, user settings, turbo and cancellation passed");
}
int main(void){
    test_plugin_audio();
    assert(volume==25&&!muted);
    audio_set(0,25);assert(muted&&volume==25);
    audio_set(-1,37);assert(muted&&volume==37);
    audio_set(1,-1);assert(!muted&&volume==37);
    audio_set(1,25);
    for(int i=0;i<2000;i++)assert(audio_next()==0);
    for(int i=0;i<RAMP_SAMPLES;i++)gate(i&1?100:-100,true,true);
    assert(gate(100,true,true)==CENTRE+100);
    for(int i=0;i<500;i++)assert(gate(0,false,true)==CENTRE);
    for(int i=0;i<IDLE_SAMPLES+RAMP_SAMPLES;i++)gate(0,true,true);
    assert(!gate(0,true,true));
    for(int i=0;i<RAMP_SAMPLES;i++)gate(100,true,true);
    assert(gate(100,true,true)==CENTRE+100);
    unsigned last=CENTRE+100;
    for(int i=0;i<RAMP_SAMPLES;i++){
        unsigned next=gate(0,true,false);assert(next<=last);last=next;
    }
    assert(!last);
    for(int i=0;i<RAMP_SAMPLES;i++)gate(-100,true,true);
    assert(gate(-100,true,true)==CENTRE-100);
    for(int i=0;i<DMA_TIMEOUT+RAMP_SAMPLES;i++)gate(0,false,true);
    assert(!gate(0,false,true));
    for(unsigned v=0;v<256;v++){
        int value=((16+(int)((v>>1)&15))<<(v>>5))-16;
        assert(linear(v)==(v&1?-value:value));
    }
    // Compare the fast 3:2 conversion to a tick-by-tick integrator,
    // including clipping, negative rounding and rate changes.
    unsigned ticks=0,written=0;
    int sum=0;
    for(int i=0;i<500;i++){
        unsigned period=i%13?768:64*(2+i%15);
        int value=(i*937)%63000-31500;
        audio_push(value,period);
        for(unsigned j=0;j<period;j++){
            sum+=value;
            if(++ticks==512){
                int level=sum/512;
                if(level>14080)level=14080;
                if(level< -14080)level=-14080;
                assert(pcm[written++]==level);
                ticks=0;sum=0;
            }
        }
        assert(atomic_load(&tail)==written);
    }
    // Model 64-sample DMA refills, with producer bursts alternating
    // between roughly 40% and full speed. Include a mute and restart.
    head=tail=0;
    unsigned last_step=0;
    for(unsigned block=0;block<4000;block++){
        unsigned input=(block/250)&1?26:64;
        if(block==1000)audio_set(0,25);
        if(block==1100)audio_set(1,25);
        for(unsigned j=0;j<input;j++)enqueue_pcm(j&1?12000:-12000);
        for(unsigned j=0;j<64;j++){
            unsigned value=audio_next();
            assert(value<2048);
            if(block>=1006 && block<1100)assert(value==0);
        }
        if(block>64){
            assert(tail-head>128 && tail-head<1280);
            int change=(int)step_q16-(int)last_step;
            assert(change>-ONE/20 && change<ONE/20);
        }
        last_step=step_q16;
    }
    assert(!stalls && !drops && played);
    for(unsigned i=0;i<12000;i++)audio_next();
    assert(stalls==1 && !audio_next());
    // A 32-sample wave must still produce two cycles per DMA block
    // even with only 26 source samples arriving per 64 output samples.
    unsigned crossings=0,prior=0,ordinal=0;
    for(unsigned block=0;block<600;block++){
        for(unsigned i=0;i<26;i++)enqueue_pcm(ordinal++&16?12000:-12000);
        for(unsigned i=0;i<64;i++){
            unsigned next=audio_next();
            if(block>=100 && next>CENTRE && prior<=CENTRE)crossings++;
            prior=next;
        }
    }
    assert(crossings>=998 && crossings<=1002 && stalls==1 && !drops);
    unsigned user_volume=volume;
    turbo_audio=true;
    for(unsigned i=0;i<1000;i++){
        for(unsigned j=0;j<4;j++)enqueue_pcm(8000);
        unsigned v=audio_next();
        if(i>=RAMP_SAMPLES)assert(!v);
    }
    assert(!drops && tail==head && !muted && volume==user_volume);
    turbo_audio=false;
    for(unsigned i=0;i<1800;i++){
        enqueue_pcm(i&16?9000:-9000);
        audio_next();
    }
    assert(pwm_gain==RAMP_SAMPLES && !drops);
    puts("Turbo fade, queue drain and normal audio recovery passed");
    puts("Pitch preservation at 41% speed passed");
    puts("Variable-rate playback, bounded rate changes and mute passed");
    puts("VIDC lookup and sample-rate conversion passed");
    puts("PWM startup, active gain, underrun, idle, resume, mute and DMA stop passed");
}

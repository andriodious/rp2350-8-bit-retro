#include <assert.h>
#include <stdio.h>
#define HOST_AUDIO
#include <audio.c>
int main(void){
    uint16_t block[64];
    unsigned min=2048,max=0,crossings=0,last=0;
    arc_notes[0]=440|(1000u<<11)|(80u<<23);
    for(int b=0;b<350;b++){
        audio_block(block,64);
        for(unsigned i=0;i<64;i++){
            assert(block[i]<2048);
            if(b>9 && b<240){
                if(last<1024 && block[i]>=1024)crossings++;
                if(block[i]<min)min=block[i];
                if(block[i]>max)max=block[i];
            }
            last=block[i];
        }
    }
    printf("Tone crossings %u, PWM %u..%u\n",crossings,min,max);
    assert(crossings>=413 && crossings<=416 && min<1024 && max>1024 && !last);
    for(int i=0;i<3;i++)arc_notes[i]=(147u+i*200u)|(2000u<<11)|(100u<<23);
    for(int b=0;b<40;b++)audio_block(block,64);
    assert(pwm_gain==RAMP_SAMPLES);
    turbo_audio=true;
    for(int b=0;b<8;b++)audio_block(block,64);
    assert(!block[63]);
    for(int i=0;i<3;i++)arc_notes[i]=0;
    for(int b=0;b<10;b++)audio_block(block,64);
    assert(!notes_begin());
}

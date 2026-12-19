// SPDX-License-Identifier: GPL-3.0-only
// 15,625 Hz output. Sample mailboxes once per 64-sample DMA block.
extern atomic_uint arc_notes[3];
typedef struct { unsigned word,phase,step,left,peak; int gain; } PipeVoice;
static PipeVoice pipes[3];
static bool notes_begin(void){
    bool active=false;
    for(unsigned i=0;i<3;i++){
        PipeVoice *v=pipes+i;
        unsigned w=atomic_load_explicit(&arc_notes[i],memory_order_relaxed);
        if(w!=v->word){
            v->word=w;
            v->left=(((w>>11)&4095)*125+4)/8;
            if(w){
                v->step=(w&2047)*274878u;
                v->peak=((w>>23)&127)*32;
            }
        }
        active|=v->left || v->gain;
    }
    return active;
}
// Parabolic sine approximation and a quieter second harmonic.
static inline int pipe_wave(unsigned phase){
    int x=(int)(phase>>16)-32768;
    return (x*(32768-(x<0?-x:x)))>>14;
}
static int notes_mix(void){
    int sum=0;
    for(unsigned i=0;i<3;i++){
        PipeVoice *v=pipes+i;
        if(!v->left && !v->gain)continue;
        int target=v->left?(int)v->peak:0;
        if(v->left)v->left--;
        int delta=target-v->gain;
        v->gain+=delta>9?9:delta< -6?-6:delta;
        v->phase+=v->step;
        int wave=pipe_wave(v->phase)+(pipe_wave(v->phase*2)>>2);
        sum+=(wave*v->gain)>>14;
    }
    return sum;
}

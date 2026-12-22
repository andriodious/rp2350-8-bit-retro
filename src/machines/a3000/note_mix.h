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
// Set to 0 for a level-matched comparison against the R50b oscillator.
#ifndef A3000_SMOOTH_NOTES
#define A3000_SMOOTH_NOTES 1
#endif
#if A3000_SMOOTH_NOTES
// Keep the parabolic oscillator's first two Fourier coefficients. Each
// entry is round(-2^14 * 32/pi^3 * (sin(t) + sin(2t)/4)), t = 2*pi*i/256.
// Duplicate the first point at the end so interpolation wraps without a branch.
// The DMA refill interrupt must be able to read this even during flash writes.
#if defined(__ARM_ARCH_8M_MAIN__)
__attribute__((section(".time_critical.arc_note_curve"),aligned(4)))
#endif
static const int16_t arc_note_curve[257]={
    0,-622,-1244,-1864,-2482,-3097,-3708,-4315,
    -4917,-5512,-6101,-6683,-7257,-7822,-8378,-8924,
    -9460,-9984,-10497,-10998,-11486,-11960,-12421,-12868,
    -13300,-13717,-14118,-14504,-14873,-15226,-15562,-15882,
    -16184,-16469,-16736,-16985,-17217,-17431,-17627,-17805,
    -17965,-18107,-18232,-18338,-18427,-18499,-18553,-18591,
    -18611,-18615,-18602,-18574,-18530,-18470,-18395,-18306,
    -18202,-18084,-17953,-17809,-17652,-17484,-17303,-17111,
    -16909,-16697,-16474,-16243,-16003,-15755,-15499,-15236,
    -14966,-14691,-14410,-14123,-13832,-13537,-13239,-12937,
    -12633,-12326,-12018,-11708,-11398,-11087,-10775,-10464,
    -10154,-9844,-9536,-9230,-8925,-8622,-8322,-8024,
    -7729,-7437,-7149,-6863,-6581,-6302,-6027,-5756,
    -5489,-5225,-4965,-4709,-4456,-4207,-3962,-3720,
    -3482,-3247,-3015,-2786,-2560,-2337,-2116,-1897,
    -1681,-1467,-1254,-1043,-833,-624,-415,-208,
    0,208,415,624,833,1043,1254,1467,
    1681,1897,2116,2337,2560,2786,3015,3247,
    3482,3720,3962,4207,4456,4709,4965,5225,
    5489,5756,6027,6302,6581,6863,7149,7437,
    7729,8024,8322,8622,8925,9230,9536,9844,
    10154,10464,10775,11087,11398,11708,12018,12326,
    12633,12937,13239,13537,13832,14123,14410,14691,
    14966,15236,15499,15755,16003,16243,16474,16697,
    16909,17111,17303,17484,17652,17809,17953,18084,
    18202,18306,18395,18470,18530,18574,18602,18615,
    18611,18591,18553,18499,18427,18338,18232,18107,
    17965,17805,17627,17431,17217,16985,16736,16469,
    16184,15882,15562,15226,14873,14504,14118,13717,
    13300,12868,12421,11960,11486,10998,10497,9984,
    9460,8924,8378,7822,7257,6683,6101,5512,
    4917,4315,3708,3097,2482,1864,1244,622,
    0,
};
static inline int pipe_wave(unsigned phase){
    unsigned i=phase>>24;
    int fraction=(phase>>16)&255;
    int a=arc_note_curve[i],b=arc_note_curve[i+1];
    return a+(((b-a)*fraction+128)>>8);
}
#else
// Parabolic sine approximation and a quieter second harmonic.
static inline int pipe_wave(unsigned phase){
    int x=(int)(phase>>16)-32768;
    return (x*(32768-(x<0?-x:x)))>>14;
}
#endif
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
#if A3000_SMOOTH_NOTES
        // Three voices at full gain fit in a signed 32-bit accumulator.
        sum+=pipe_wave(v->phase)*v->gain;
#else
        int wave=pipe_wave(v->phase)+(pipe_wave(v->phase*2)>>2);
        sum+=(wave*v->gain)>>14;
#endif
    }
#if A3000_SMOOTH_NOTES
    // Round once after summing. Avoid a negative DC offset at low gain.
    return (sum+(sum<0?-8192:8192))/16384;
#else
    return sum;
#endif
}

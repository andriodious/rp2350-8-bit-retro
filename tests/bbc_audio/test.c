// Host model for src/common/sound.c. No RP2350, radio or audio hardware required.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef unsigned uint;
#define __not_in_flash_func(x) x
#define __dmb() ((void)0)
enum { BOARD_AUDIO_PWM_PIN=43, GPIO_FUNC_PWM=4, GPIO_OUT=1, GPIO_OVERRIDE_NORMAL=0,
       GPIO_OVERRIDE_LOW=2, DMA_IRQ_1=1, DMA_SIZE_16=1, clk_sys=0,
       DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB=13, DMA_CH0_CTRL_TRIG_CHAIN_TO_BITS=15<<13 };
static uint32_t now;
uint32_t time_us_32(void) { return now; }
uint64_t time_us_64(void) { return ++now; }
void sleep_ms(uint ms) { now += ms * 1000; }
void watchdog_update(void) {}
uint clock_get_hz(uint clk) { assert(clk==clk_sys); return 250000000; }
static uint override;
void gpio_set_outover(uint p,uint v) { assert(p==43); override=v; }
void gpio_set_function(uint p,uint f) { assert(p==43 && f==GPIO_FUNC_PWM); override=0; }
void gpio_init(uint p) { assert(p==43); }
void gpio_set_dir(uint p,uint d) { assert(p==43 && d==GPIO_OUT); }
void gpio_put(uint p,uint v) { assert(p==43 && !v); }
typedef struct { uint wrap; } pwm_config;
static struct { struct { uint cc; } slice[12]; } pwm, *pwm_hw=&pwm;
uint pwm_gpio_to_slice_num(uint p) { assert(p==43); return 9; }
pwm_config pwm_get_default_config(void) { return (pwm_config){0}; }
void pwm_config_set_clkdiv(pwm_config *c,float v) { (void)c; assert(v>=1); }
void pwm_config_set_wrap(pwm_config *c,uint v) { c->wrap=v; }
void pwm_init(uint s,pwm_config *c,bool on) { assert(s==9 && on && c->wrap); pwm.slice[s].cc=0; }
void pwm_set_enabled(uint s,bool on) { assert(s==9 && !on); }
void pwm_set_gpio_level(uint p,uint v) { assert(p==43); pwm.slice[9].cc=v; }
void pwm_set_wrap(uint s,uint v) { assert(s==9 && v); }
typedef struct { uint bits,chain; } dma_channel_config;
static struct { struct { uint al1_ctrl; } ch[2]; uint abort; } dma, *dma_hw=&dma;
static struct { uintptr_t base,addr,mask; uint count; bool pending; } ch[2];
static uint active, claimed;
static void (*irq)(void);
void tight_loop_contents(void) { dma.abort=0; }
int dma_claim_unused_timer(bool required) { assert(required); return 0; }
int dma_claim_unused_channel(bool required) { assert(required && claimed<2); return claimed++; }
void dma_timer_set_fraction(uint t,uint n,uint d) { assert(!t && n==1 && (d==2000 || d==4000 || d==8000)); }
uint dma_get_timer_dreq(uint t) { assert(!t); return 59; }
dma_channel_config dma_channel_get_default_config(uint b) { return (dma_channel_config){0,b}; }
void channel_config_set_transfer_data_size(dma_channel_config *c,uint v) { assert(c && v==DMA_SIZE_16); }
void channel_config_set_read_increment(dma_channel_config *c,bool v) { assert(c && v); }
void channel_config_set_write_increment(dma_channel_config *c,bool v) { assert(c && !v); }
void channel_config_set_ring(dma_channel_config *c,bool write,uint bits) { assert(!write && bits==9); c->bits=bits; }
void channel_config_set_chain_to(dma_channel_config *c,uint b) { c->chain=b; }
void channel_config_set_dreq(dma_channel_config *c,uint d) { assert(c && d==59); }
void dma_channel_configure(uint b,dma_channel_config *c,volatile void *out,const void *in,uint n,bool trigger) {
    assert(b<2 && out==&pwm.slice[9].cc && n==256 && !trigger && c->chain==(b^1));
    ch[b].base=ch[b].addr=(uintptr_t)in;
    ch[b].mask=c->bits ? ((uintptr_t)1<<c->bits)-1 : UINTPTR_MAX;
    ch[b].count=n;
    dma.ch[b].al1_ctrl=c->chain<<13;
}
void dma_irqn_set_channel_enabled(uint i,uint b,bool v) { assert(i==1 && b<2); (void)v; }
void irq_set_exclusive_handler(uint i,void (*fn)(void)) { assert(i==1); irq=fn; }
void irq_set_enabled(uint i,bool v) { assert(i==1 && v); }
// A software trigger or a chain reloads TRANS_COUNT, even after a partial
// transfer was aborted by the manual tone test. READ_ADDR is independent.
void dma_channel_start(uint b) {
    active=b;
    ch[b].count=256;
}
bool dma_channel_is_busy(uint b) { return active==b; }
bool dma_irqn_get_channel_status(uint i,uint b) { assert(i==1); return ch[b].pending; }
void dma_irqn_acknowledge_channel(uint i,uint b) { assert(i==1); ch[b].pending=false; }
void dma_channel_set_read_addr(uint b,const void *p,bool trigger) { assert(!trigger); ch[b].addr=(uintptr_t)p; }

#include "driver.c"

static uint outside, wrong_buffer;
static uint sample(bool service) {
    uint b=active;
    uintptr_t a=ch[b].addr, mask=ch[b].mask;
    if (a<ch[b].base || a>=ch[b].base+512) wrong_buffer++;
    // Model unrelated memory with a nonzero sentinel. Never dereference past the array.
    if (a<ch[0].base || a>=ch[1].base+512) {
        outside++;
        pwm.slice[9].cc=999;
    } else {
        pwm.slice[9].cc=*(uint16_t *)a;
    }
    ch[b].addr=(a & ~mask) | ((a+2) & mask);
    now+=4*s_sn_ticks;
    if (!--ch[b].count) {
        ch[b].pending=true;
        dma_channel_start((dma.ch[b].al1_ctrl>>13)&15);
        if (service) irq();
    }
    return override==GPIO_OVERRIDE_LOW ? 0 : pwm.slice[9].cc;
}

int main(int argc,char **argv) {
    assert(argc==3);
    FILE *raw=fopen(argv[2],"wb");
    assert(raw);
    bool fixed=!strcmp(argv[1],"fixed");
    static uint32_t events[RING];
    audio_set_ring(events);
    audio_init();
    assert(ch[0].base+512==ch[1].base);
    if (fixed) {
        assert(override==GPIO_OVERRIDE_LOW);
        for (uint b=0;b<2;b++) assert(ch[b].mask==511 && !(ch[b].base&511));
    }
    audio_set(1,70);
    assert(override==GPIO_OVERRIDE_NORMAL);
    // Drive the actual SN76489 and filter, comparing normal audio across builds.
    uint hash=2166136261u, audible=0;
    for (uint i=0;i<250000;i++) {
        if (i%2500==0) {
            audio_frame(now*2,false);
            audio_sn_write(now*2,0x85);
            audio_sn_write(now*2,0x10);
            audio_sn_write(now*2,0x90 | ((i/2500)%16));
        }
        uint v=sample(true);
        assert(fwrite(&v,sizeof v,1,raw)==1);
        hash=(hash^v)*16777619u;
        audible+=(v!=0);
    }
    assert(!fclose(raw));
    assert(audible && !wrong_buffer);
    printf("Playback: 250000 samples, %u nonzero, hash %08x\n",audible,hash);
    audio_set(0,-1);
    if (fixed) assert(override==GPIO_OVERRIDE_LOW);
    for (uint i=0;i<1024;i++) sample(true);
    // Start the flash lockout at every possible position in both halves.
    const uint pauses[]={1000,2000,4000,8192,45000,50000,100000};
    for (uint j=0;j<sizeof pauses/sizeof pauses[0];j++) {
        uint min=UINT32_MAX,max=0;
        for (uint phase=0;phase<512;phase++) {
            active=phase/256;
            for (uint b=0;b<2;b++) {
                uint offset=b==active ? phase%256 : 0;
                ch[b].addr=ch[b].base+offset*2;
                ch[b].count=256-offset;
                ch[b].pending=false;
            }
            outside=wrong_buffer=0;
            for (uint i=0;i<pauses[j]/8;i++) {
                uint v=sample(false);
                if (fixed) assert(!v && !wrong_buffer);
            }
            if (outside<min) min=outside;
            if (outside>max) max=outside;
            if (fixed) {
                uintptr_t pos=ch[active].addr;
                s_buffer[active][0]=99;
                irq();
                assert(ch[active].addr==pos && s_buffer[active][0]==99);
                for (uint k=0;k<1024;k++) assert(!sample(true));
                assert(!wrong_buffer && !s_buffer[active][0]);
            }
        }
        if (!fixed && pauses[j]>=8192) assert(min>0);
        printf("%u us, 512 phases: %u..%u reads outside the pair\n",pauses[j],min,max);
    }
    if (!fixed) return 0;
    audio_status_mute(true);
    audio_set(1,15);
    assert(override==GPIO_OVERRIDE_LOW);
    audio_status_mute(false);
    assert(override==GPIO_OVERRIDE_NORMAL);
    audio_status_mute(true);
    audio_set(0,-1);
    audio_set(-1,50);
    audio_status_mute(false);
    assert(override==GPIO_OVERRIDE_LOW);
    audio_test("tone 440 5");
    assert(override==GPIO_OVERRIDE_LOW);
    audio_set(1,-1);
    audio_test("tone 440 5");
    assert(override==GPIO_OVERRIDE_NORMAL);
    puts("PASS: user mute, menu mute, volume, resume and explicit tone restart");
    // Exercise active playback with IRQs blocked, then mute mid-buffer.
    // The two patterns must repeat exactly without ever becoming audible while off.
    for (unsigned rate=125;rate>=31;rate/=2) {
        char args[32];
        snprintf(args,sizeof args,"rate %u",rate);
        audio_command(args);
        for (uint b=0;b<2;b++)
            for (uint i=0;i<256;i++) s_buffer[b][i]=1+i+b*256;
        for (uint i=0;i<16384;i++) {
            if (i==8193) audio_set(0,-1);
            assert(sample(false)==(i<8193 ? 1+(i%512) : 0));
        }
        assert(!wrong_buffer);
        irq();
        for (uint i=0;i<1024;i++) assert(!sample(true));
        audio_set(1,-1);
    }
    puts("PASS: enabled DMA loops and immediate mid-buffer mute at all three sample rates");
}

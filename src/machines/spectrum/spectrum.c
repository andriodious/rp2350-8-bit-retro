#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "spectrum.h"
#include "tape.h"
#include <strings.h>
static spectrum_tape_t tape;
static unsigned web_joystick, controller_joystick;
#if PRESTO_MOUSE_ROUTER
#include "mouse_input.h"
static unsigned mouse_joystick, mouse_horizontal, mouse_vertical;
static void mouse_clear(void){mouse_joystick=mouse_horizontal=mouse_vertical=0;}
#else
#define mouse_joystick 0
#define mouse_clear() ((void)0)
#endif
static uint8_t *tape_store;
static uint32_t tape_capacity, autoload_us;
static unsigned autoload_step;
static const char *media_error;
#define ZX_EAR_INPUT(s) (tape.mounted ? tape.level : (((s)->last_fe_out & 24)!=0))
static uint8_t *external_memory;
static uint8_t address_space[65536];
#define hot_rom address_space
#define hot_ram (*(uint8_t (*)[3][16384])(address_space+16384))
// All CPU accesses, including P3 fused reads, use the chips page table.
// The 48K backing array remains contiguous for SNA and Z80 import.
#define ZX_BANKED_PRESTO
#define ZX_INLINE_TICK static inline __attribute__((always_inline))
static void (*line_sink)(unsigned,const spectrum_line_t *);
#ifdef PICO_ON_DEVICE
static spectrum_line_t lines[1];
#define LINE_INDEX(y) 0
#else
static spectrum_line_t lines[256];
#define LINE_INDEX(y) (y)
#endif
void spectrum_set_line_sink(void (*sink)(unsigned,const spectrum_line_t *)){line_sink=sink;}
#define ZX_CAPTURE_SCANLINE(s,y) do { \
 spectrum_line_t *l=&lines[LINE_INDEX(y)];l->border=(s)->border_color;l->blink=((s)->blink_counter&16)!=0; \
 if((y)>=32 && (y)<224){unsigned yy=(y)-32; \
 unsigned off=((yy&192)<<5)|((yy&7)<<8)|((yy&56)<<2); \
 memcpy(l->bits,(s)->ram[(s)->display_ram_bank]+off,32); \
 memcpy(l->attrs,(s)->ram[(s)->display_ram_bank]+0x1800+(yy/8)*32,32); } \
 if(line_sink)line_sink(y,l); \
} while(0)
#if defined(PICO_ON_DEVICE) && defined(SPECTRUM_TICK_PROFILE)
#include "pico/time.h"
static uint32_t profile_ticks=509,profile_last,profile_samples,profile_us[4];
static bool profile_active;
static inline void profile_tick(unsigned stage){
 if(stage==0){profile_active=(--profile_ticks)==0;if(profile_active){profile_ticks=509;profile_last=time_us_32();profile_samples++;}}
 else if(profile_active){uint32_t t=time_us_32();profile_us[stage-1]+=t-profile_last;profile_last=t;}
}
#define ZX_PROFILE(stage) profile_tick(stage)
#endif
// The 256 KiB region ends before the drive staging buffer. In 128K mode
// keep banks 5, 2 and 0 in SRAM. The other five banks live in PSRAM.
// Remap pointers only, so e.g. paging bank 5 at C000 aliases 4000.
static void assign_banks(uint8_t **ram, bool banked) {
 static const uint8_t order[8]={5,2,0,1,3,4,6,7};
 for(unsigned i=0;i<8;i++)
  ram[banked?order[i]:i]=i<3 ? hot_ram[i] : external_memory+131072+(i-3)*16384;
}
#define ZX_EXTERNAL_MEMORY(s) do { \
 (s)->rom[0]=hot_rom; (s)->rom[1]=external_memory+229440; \
 (s)->fb=external_memory; (s)->junk=external_memory+213056; \
 assign_banks((s)->ram,(s)->type==ZX_TYPE_128); \
} while(0)
#define mem_init zx_mem_init
#define CHIPS_IMPL
#include "chips/chips_common.h"
#define Z80_TICK_ATTR static __attribute__((always_inline)) inline
#define ZX_NO_DEBUG
// ULA drives INT only. Disable this if adding contention or an NMI device.
#ifndef SPECTRUM_GENERIC_Z80
#define Z80_INT_ONLY
#if !defined(SPECTRUM_TICK_PROFILE) && !defined(ZX_NO_BATCH)
#define Z80_DEFER_PINS
#endif
#endif
#include "chips/z80.h"

#define ZX_AUDIO_COLD_SAMPLE
#define BEEPER_TICK_ATTR static inline __attribute__((always_inline))
#ifdef SPECTRUM_AUDIO_PROFILE
#ifdef PICO_ON_DEVICE
#include "pico/time.h"
#else
// Native validation supplies a deterministic timer; no hardware timer is needed.
extern uint32_t spectrum_test_time_us(void);
#define time_us_32 spectrum_test_time_us
#endif
static spectrum_audio_work_t audio_work[2];
static uint32_t audio_start[2], audio_until_sample[2] = {127, 127};
static bool audio_measuring[2];
static inline void audio_work_begin(unsigned kind) {
    spectrum_audio_work_t *p = &audio_work[kind];
    ++p->events;
    audio_measuring[kind] = (--audio_until_sample[kind] == 0);
    if (audio_measuring[kind]) {
        audio_until_sample[kind] = 127;
        ++p->samples;
        uint32_t t = time_us_32();
        uint32_t now = time_us_32();
        p->timer_baseline_us += now - t;
        audio_start[kind] = time_us_32();
    }
}
static inline void audio_work_end(unsigned kind) {
    if (audio_measuring[kind]) audio_work[kind].measured_us += time_us_32() - audio_start[kind];
}
#define BEEPER_HISTORY_BEGIN() audio_work_begin(0)
#define BEEPER_HISTORY_END() audio_work_end(0)
#endif
#define BEEPER_LAZY_HISTORY
#define BEEPER_BINARY_FIXED_GAIN
#include "chips/beeper.h"
#include "chips/ay38910.h"
#include "chips/mem.h"
#include "chips/kbd.h"
#include "chips/clk.h"
#include "systems/zx.h"
extern const uint8_t spectrum_rom[];
static zx_t zx;
static uint32_t total_frames;
static void audio_cb(const float *s,int n,void *user){
 (void)user;
#ifdef SPECTRUM_AUDIO_PROFILE
 audio_work_begin(1);
#endif
 spectrum_audio(s,n);
#ifdef SPECTRUM_AUDIO_PROFILE
 audio_work_end(1);
#endif
}
void spectrum_audio_work_get(spectrum_audio_work_t out[2]) {
#ifdef SPECTRUM_AUDIO_PROFILE
 memcpy(out, audio_work, sizeof audio_work);
#else
 memset(out, 0, 2*sizeof *out);
#endif
}
#ifdef SPECTRUM_ROM128
extern const uint8_t spectrum_rom128[32768];
#define ROM0 spectrum_rom128
#define ROM1 (spectrum_rom128+16384)
#else
// Development fallback for RAM-resident snapshots. No original 128K ROM.
#define ROM0 spectrum_rom
#define ROM1 spectrum_rom
#endif
static const uint8_t *sd48,*sd128;
static bool valid_bank(const uint8_t *bank){
 for(unsigned i=1;i<16384;i++)if(bank[i]!=bank[0])return true;
 return false;
}
static unsigned preferred_kb=48;
unsigned spectrum_preferred_kb(void){return preferred_kb;}
bool spectrum_has_128_rom(void){
 if(sd128)return true;
#ifdef SPECTRUM_ROM128
 return true;
#else
 return false;
#endif
}
bool spectrum_is_128(void){return zx.type==ZX_TYPE_128;}
unsigned spectrum_paging(void){return zx.last_mem_config;}
// OpenSE accepts the typed LOAD sequence used by the tape transport.
static const uint8_t *rom48(void){return sd48 && !tape.mounted ? sd48 : spectrum_rom;}
const char *spectrum_rom_source(void){
 if(!spectrum_is_128())return rom48()==sd48?"SD":"OpenSE";
 return sd128?"SD":spectrum_has_128_rom()?"Built-in":"OpenSE";
}
static void init_model(bool banked){
 zx_desc_t d={.type=banked?ZX_TYPE_128:ZX_TYPE_48K,.joystick_type=ZX_JOYSTICKTYPE_KEMPSTON,
  .audio={.callback={.func=audio_cb},.num_samples=128,.sample_rate=44100,.beeper_volume=0.5f},
  .roms={.zx48k={.ptr=(void*)rom48(),.size=16384},
         .zx128_0={.ptr=(void*)(sd128?sd128:ROM0),.size=16384},.zx128_1={.ptr=(void*)(sd128?sd128+16384:ROM1),.size=16384}}};
 zx_init(&zx,&d);
}
void spectrum_probe_roms(uint8_t *storage,bool (*read_bank)(const char *,uint8_t *)){
 uint8_t *lo=storage+16384,*hi=lo+16384;
 sd48=read_bank("/roms/spectrum/48.rom",storage) && valid_bank(storage)?storage:NULL;
 sd128=read_bank("/roms/spectrum/128-0.rom",lo) && valid_bank(lo) &&
       read_bank("/roms/spectrum/128-1.rom",hi) && valid_bank(hi) &&
       memcmp(lo,hi,16384)!=0?lo:NULL;
 init_model(false);
}
static void reset_model(bool banked){
 // Restoring a 128K snapshot must not inherit oscillator phase from a previous file.
 if(banked || spectrum_is_128())init_model(banked);
 else if(sd48)memcpy(hot_rom,rom48(),16384);
 zx_reset(&zx);
 web_joystick=controller_joystick=0;mouse_clear();
 memset(zx.physical_keys,0,sizeof zx.physical_keys);
}
void spectrum_init(uint8_t *external){
 sd48=sd128=NULL;preferred_kb=48;external_memory=external;memset(&tape,0,sizeof tape);autoload_us=0;media_error=NULL;
 memset(hot_ram,0,sizeof hot_ram);
 memset(external,0,131072+5*16384);
 init_model(false);total_frames=0;
}
// Explicit session preference. Media loaders only change the active model.
bool spectrum_start_basic(unsigned kb){
 if((kb!=48 && kb!=128) || !external_memory)return false;
 memset(&tape,0,sizeof tape);
 autoload_us=autoload_step=total_frames=0;
 media_error=NULL;
 init_model(kb==128);
 for(unsigned b=0;b<(kb==128?8u:3u);b++)memset(zx.ram[b],0,16384);
 zx_reset(&zx);
 web_joystick=controller_joystick=0;mouse_clear();
 memset(zx.physical_keys,0,sizeof zx.physical_keys);
 preferred_kb=kb;
 return true;
}
// Reset the emulated Spectrum to its ROM, without reloading the built-in snapshot.
void spectrum_reset(void){
 autoload_us=0;autoload_step=0;media_error=NULL;
 if(tape.mounted)spectrum_tape_rewind(&tape);
 tape.playing=false;
 for(unsigned b=0;b<(spectrum_is_128()?8u:3u);b++)memset(zx.ram[b],0,16384);
 reset_model(spectrum_is_128());
}
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
bool spectrum_load_sna(const uint8_t *p,uint32_t n){
 // Validate before replacing any live state. A 128K SNA stores the
 // resume PC separately, followed by 7FFD and the TR-DOS paging flag.
 if(!p || (n!=49179 && n!=131103 && n!=147487) || p[25]>2 || p[26]>7)return false;
 uint16_t sp=word(p+23),pc;
 bool banked=n!=49179;
 unsigned top=0;
 if(banked){
  top=p[49181]&7;
  bool alias=top==2 || top==5;
  if(p[49182] || n!=(alias?147487u:131103u))return false;
  if(alias && memcmp(p+27+(top==5?0:16384),p+27+32768,16384))return false;
  pc=word(p+49179);
 }else{
  if(sp<0x4000 || sp>0xfffe)return false;
  pc=word(p+27+sp-0x4000);
  sp=(uint16_t)(sp+2);
 }
 memset(&tape,0,sizeof tape);autoload_us=0;
 reset_model(banked);
 if(banked){
  memcpy(zx.ram[5],p+27,16384);
  memcpy(zx.ram[2],p+27+16384,16384);
  memcpy(zx.ram[top],p+27+32768,16384);
  const uint8_t *next=p+49183;
  for(unsigned b=0;b<8;b++)if(b!=2 && b!=5 && b!=top){
   memcpy(zx.ram[b],next,16384);
   next+=16384;
  }
  _zx_update_memory_map_zx128(&zx,p[49181]);
 }else memcpy(address_space+16384,p+27,49152);
 z80_t *c=&zx.cpu;
 c->i=p[0];c->hl2=word(p+1);c->de2=word(p+3);c->bc2=word(p+5);c->af2=word(p+7);
 c->hl=word(p+9);c->de=word(p+11);c->bc=word(p+13);c->iy=word(p+15);c->ix=word(p+17);
 c->iff1=c->iff2=(p[19]&4)!=0;c->r=p[20];c->af=word(p+21);c->sp=sp;c->im=p[25];
 zx.border_color=p[26];zx.pins=z80_prefetch(c,pc);memset(zx.physical_keys,0,8);
 return true;
}
// Tape playback splits execution only at signal edges, never adding a per-tick
// callback to the normal CPU loop. Pulses are measured in emulated T-states.
static uint8_t autoload_keys[8];
static void autoload_tick(unsigned us){
 if(!autoload_us)return;
 if(us<autoload_us){autoload_us-=us;return;}
 autoload_us=100000;memset(autoload_keys,0,8);
 // OpenSE BASIC uses typed keywords, unlike the original single-key ROM.
 switch(autoload_step++){
 case 0:autoload_keys[6]=1<<1;break; // L
 case 2:autoload_keys[5]=1<<1;break; // O
 case 4:autoload_keys[1]=1;break; // A
 case 6:autoload_keys[1]=1<<2;break; // D
 case 8:autoload_keys[7]=1;break; // space
 case 10:case 12:autoload_keys[7]=1<<1;autoload_keys[5]=1;break; // Symbol Shift + P
 case 14:autoload_keys[6]=1;break; // Enter
 case 16:autoload_us=0;spectrum_tape_play(&tape);break;
 default:break;
 }
}
// Exactly 311 x 228 T-states per 128K frame. Avoid losing fractions at
// every frontend poll. Snapshot mode has no simultaneous tape transport.
void spectrum_frame_slice(unsigned i){
 if(!spectrum_is_128()){spectrum_exec(i==19?968:1000);return;}
 unsigned begin=i*70908u/20, end=(i+1)*70908u/20;
 uint8_t b=zx.blink_counter;
 zx_exec_ticks(&zx,end-begin);
 kbd_update(&zx.kbd,i==19?992:1000);
 total_frames+=(uint8_t)(zx.blink_counter-b);
}
void spectrum_exec(unsigned us){
 uint8_t b=zx.blink_counter;autoload_tick(us);
 if(autoload_us && autoload_step){
  // Overlay automatic typing only while the CPU scans the matrix.
  uint8_t held[8];
  memcpy(held,zx.physical_keys,sizeof held);
  for(unsigned row=0;row<8;row++)zx.physical_keys[row]|=autoload_keys[row];
  zx_exec(&zx,us);
  memcpy(zx.physical_keys,held,sizeof held);
 }
 else if(!tape.playing)zx_exec(&zx,us);
 else{
  uint32_t ticks=clk_us_to_ticks(zx.freq_hz,us);
  while(ticks){
   if(!tape.playing){zx_exec_ticks(&zx,ticks);break;}
   uint32_t n=ticks<tape.remaining?ticks:tape.remaining;
   zx_exec_ticks(&zx,n);ticks-=n;tape.remaining-=n;
   if(!tape.remaining)spectrum_tape_next(&tape);
  }
  kbd_update(&zx.kbd,us);
 }
 total_frames+=(uint8_t)(zx.blink_counter-b);
}
static void update_joystick(void){unsigned d=web_joystick|controller_joystick|mouse_joystick;zx_joystick(&zx,((d&1)?8:0)|((d&2)?4:0)|((d&4)?2:0)|((d&8)?1:0)|((d&16)?16:0));}
#if PRESTO_MOUSE_ROUTER
void machine_mouse(MouseSample s,bool active){
 unsigned last=mouse_joystick;
 if(!active)mouse_clear();
 else {
  if(s.x){mouse_horizontal=2;mouse_joystick=(mouse_joystick&~12u)|(s.x>0?8:4);}
  else if(mouse_horizontal&&!--mouse_horizontal)mouse_joystick&=~12u;
  if(s.y){mouse_vertical=2;mouse_joystick=(mouse_joystick&~3u)|(s.y>0?2:1);}
  else if(mouse_vertical&&!--mouse_vertical)mouse_joystick&=~3u;
  mouse_joystick=(mouse_joystick&15)|((s.buttons&1)<<4);
 }
 if(last!=mouse_joystick)update_joystick();
}
#endif
void spectrum_key(unsigned code,bool down){if(code>=129&&code<=133){unsigned bit=1u<<(code-129);if(down)web_joystick|=bit;else web_joystick&=~bit;update_joystick();return;}if(code<40){uint8_t mask=1u<<(code%5);if(down)zx.physical_keys[code/5]|=mask;else zx.physical_keys[code/5]&=~mask;}}
const uint8_t *spectrum_pixels(void){return zx.fb;}
uint32_t spectrum_frames(void){return total_frames;}
uint16_t spectrum_pc(void){return zx.cpu.pc;}

void spectrum_joystick(unsigned d,bool fire){controller_joystick=(d&15)|(fire?16:0);update_joystick();}

// Render only the captured immutable record; never read live emulated RAM.
void spectrum_render_record(const spectrum_line_t *l,unsigned y,uint8_t out[320]){
 memset(out,l->border,320);
 if(y<32||y>=224)return;
 for(unsigned x=0;x<32;x++){
  unsigned a=l->attrs[x],fg=(a&7)|((a&64)>>3),bg=((a>>3)&7)|((a&64)>>3);
  if((a&128)&&l->blink){unsigned t=fg;fg=bg;bg=t;}
  for(unsigned bit=0;bit<8;bit++)out[32+x*8+bit]=(l->bits[x]&(128>>bit))?fg:bg;
 }
}
void spectrum_profile_get(uint32_t out[5]){
#if defined(PICO_ON_DEVICE) && defined(SPECTRUM_TICK_PROFILE)
 out[0]=profile_samples;for(int i=0;i<4;i++)out[i+1]=profile_us[i];
#else
 memset(out,0,5*sizeof *out);
#endif
}

void spectrum_render_line(unsigned y,uint8_t out[320]){spectrum_render_record(&lines[LINE_INDEX(y)],y,out);}

void spectrum_media_storage(uint8_t *p,uint32_t n){tape_store=p;tape_capacity=n;}
const char *spectrum_media_error(void){return media_error?media_error:"Invalid Spectrum image";}
const char *spectrum_tape_state(void){return tape.error?"error":!tape.mounted?"none":autoload_us?"starting":tape.playing?"playing":tape.pos==tape.size&&!tape.remaining&&!tape.phase?"finished":"stopped";}
uint32_t spectrum_tape_block(void){return tape.block;}
uint32_t spectrum_tape_blocks(void){return tape.blocks;}
const char *spectrum_tape_error(void){return tape.error?tape.error:"";}
bool spectrum_tape_command(const char *cmd){
 if(!tape.mounted)return false;
 if(!strcmp(cmd,"stop")){tape.playing=false;autoload_us=0;}
 else if(!strcmp(cmd,"rewind")){spectrum_tape_rewind(&tape);autoload_us=0;}
 else if(!strcmp(cmd,"play")){autoload_us=0;spectrum_tape_play(&tape);}
 else if(!strcmp(cmd,"load")){
  spectrum_tape_rewind(&tape);reset_model(false);memset(zx.physical_keys,0,8);
  autoload_step=0;autoload_us=1500000;
 }else return false;
 return true;
}

#include "snapshot.inc"

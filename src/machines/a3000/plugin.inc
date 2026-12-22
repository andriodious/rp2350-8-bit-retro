// SPDX-License-Identifier: GPL-3.0-only
#include "app.h"
#include "a3000_plugin.h"
#ifdef A3000_LIVE_LOG
#include "pl_live.h"
#endif
static bool arc_read_byte(uint32_t addr,uint8_t *out){
    if(!out || addr>=0x02000000u || machine.overlay)return false;
    unsigned shift=machine.shift;
    if(shift<12 || shift>15)return false;
    int page=machine.map[addr>>shift];
    if(page<0 || page>=128)return false;
    if(!(cpu.psr&3) && machine.perms[page]>=2 && !(machine.control&4096))return false;
    unsigned off=((unsigned)page<<shift)|(addr&((1u<<shift)-1));
    *out=((volatile uint8_t *)machine.ram)[off&(RAM_SIZE-1)];
    return true;
}
extern void arc_plugin_key(int row,int col,bool down);
extern bool arc_plugin_button(unsigned code,bool down);
#include "plugin_audio.h"
void __attribute__((noinline,section(".flashdata.arc_plugin"))) arc_audio_mute_ms(uint16_t ms){
    plugin_audio_request(ms,time_us_32());
}
// Single writer, one atomic mailbox per voice. The audio IRQ owns all DSP state.
atomic_uint arc_notes[3];
static void arc_note(unsigned v,unsigned hz,unsigned ms,unsigned gain){
    if(v>=3)return;
    unsigned word=0;
    if(hz && ms && gain){
        if(hz<65 || hz>2000 || ms>4000 || gain>100)return;
        unsigned toggle=(atomic_load_explicit(&arc_notes[v],memory_order_relaxed)^0x80000000u)&0x80000000u;
        word=toggle | hz | (ms<<11) | (gain<<23);
    }
    atomic_store_explicit(&arc_notes[v],word,memory_order_relaxed);
}
void arc_notes_off(void){
    for(unsigned i=0;i<3;i++)arc_note(i,0,0,0);
}
static bool arc_mouse(int dx,int dy){
    if(!machine.live || machine.dx || machine.dy || dx<-63 || dx>63 || dy<-63 || dy>63)return false;
    machine.dx=dx;machine.dy=dy;return true;
}
static void save_window(bool on){commander_begin(on && (elite_crc||disc_crc==0x156d7bd6)&&drive_writable());}
static struct a3000_io plugin_io={
    .base={.version=MACHINE_HOOK_VERSION,.model=MACHINE_MODEL_A3000,
           .mos=311,.ram_size=RAM_SIZE,.key=arc_plugin_key},
    .size=sizeof(struct a3000_io),.read_byte=arc_read_byte, .mouse=arc_mouse,.button=arc_plugin_button,.save_window=save_window,
    .audio_mute_ms=arc_audio_mute_ms,.note=arc_note,
#ifdef A3000_PILOTLOG
    .pilotlog_fresh=pilotlog_boot_fresh,
#endif
};
// A turbo request expires at the next guest frame unless renewed.
static bool arc_boost;
bool arc_turbo_get(void){return arc_boost;}
void arc_turbo_set(bool on){arc_boost=on;}
static unsigned plugin_vsync,plugin_us,plugin_calls;
static void __attribute__((noinline,section(".flashdata.arc_plugin"))) plugin_frame(void){
    arc_boost=false;
    plugin_vsync=machine.vsync;
    machine.elite_media=disc_crc==0x156d7bd6u||elite_crc==0x156d7bd6u;
    bool running=app_active();
    if(mute_duration_us)plugin_audio_poll(running,time_us_32());
    if(!running)return;
#ifdef A3000_SD_PROMPT
    // Both paced and turbo dispatch paths come through this gate. Leave
    // arc_boost cleared and never resubmit an already accepted Save.
    if(sd_pilot_waiting())return;
#endif
    plugin_io.x=pointer_x(&machine)+109;
    plugin_io.y=pointer_y(&machine);
    plugin_io.mode13=machine.vid[56]==0xe000007c;
    plugin_io.jameson_file=jameson_file;plugin_io.jameson_reads=jameson_reads;
    plugin_io.save_seq=commander_seq;
    plugin_io.elite_build=elite_crc;plugin_io.writable=drive_writable();
    if(!plugin_io.mode13){plugin_io.x=machine.ram[0x805b4/4];plugin_io.y=machine.ram[0x805b8/4];}
    plugin_io.disc_crc=disc_crc;
    plugin_io.pc=cpu.r[15];
    plugin_io.psr=cpu.psr;
    unsigned start=time_us_32();
#ifdef A3000_LIVE_LOG
    plugin_io.local_files=pl_live_frame(true);
#endif
    app_frame(&plugin_io.base);
#ifdef A3000_LIVE_LOG
    plugin_io.local_files=pl_live_frame(false);
#endif
    plugin_us+=time_us_32()-start;
    plugin_calls++;
}

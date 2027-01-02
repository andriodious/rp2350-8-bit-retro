#include "volume.h"
#include "platform.h"
#include "controller.h"
#include "machine_if.h"
#include "presto_bluetooth.h"
#include "clock.h"
#include "boot_button.h"
#include "hardware/watchdog.h"
#if PRESTO_USB_LAB
#include "hardware/structs/watchdog.h"
static unsigned lab_reset_reason, lab_wdt_expired;
#endif
const char *machine_name(void){return "a3000";}
unsigned speed_pct;
bool live;

// SPDX-License-Identifier: GPL-3.0-only
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdatomic.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/vreg.h"
#include "hardware/clocks.h"
#include "board.h"
#if BT_MOUSE_BLE
#include "arc_bt_memory.h"
#endif
#include "bus.h"
#include "drive.h"
#include "sd_persist.h"
#include "sd_request.h"
static unsigned adf,disc_crc,elite_crc;
#include "trial.h"
#include "net_if.h"
#include "system.h"
#include "hardware/structs/qmi.h"
#include "arc_logo.h"
#include "tusb.h"
#include "font.h"
#include "pico/bootrom.h"
#include "hardware/structs/pads_qspi.h"
#include "hardware/structs/xip_ctrl.h"
extern unsigned probe_div,probe_data[3][5],probe_timing[3];
static unsigned old_clk,old_data,old_ctrl;

#include "poll.h"
// Scanout reads rows 0..255 while running. Pausing retires the trace
// before the status renderer borrows rows 240..479.
static union {
    uint32_t pixels[480][BOARD_DISPLAY_ROW_WORDS];
    struct { union { uint32_t guest[256][BOARD_DISPLAY_ROW_WORDS];
        struct { uint32_t pairs[256]; uint16_t palette[256]; uint32_t queue[32][241]; uint32_t top[2][14][241]; uint16_t colours[2][256]; } link_cache;
    }; PollPoint points[PERIOD+1]; } run;
} screen_store;
#define fb screen_store.pixels
_Static_assert(sizeof screen_store.run.link_cache <= sizeof screen_store.run.guest,"Link overlay");
uint32_t (*const link_top)[14][241]=screen_store.run.link_cache.top;
uint16_t (*const link_colours)[256]=screen_store.run.link_cache.colours;
uint32_t (*const link_queue)[241]=screen_store.run.link_cache.queue;
uint32_t *const link_pairs=screen_store.run.link_cache.pairs;
uint16_t *const link_palette=screen_store.run.link_cache.palette;
#ifdef A3000_LIVE_LOG
#define DIAG_VERSION "R52a-HD2-18RC4"
#else
#define DIAG_VERSION "R52a-HD2-18RC4-SD"
#endif
PollPoint *arc_poll_buffer(void){return screen_store.run.points;}
static const uint16_t *rows[481];
static atomic_uint ready;
#ifdef A3000_HANG_TRAP
#include "hang_trap.h"
uint32_t sg_stack[64] __attribute__((aligned(8)));
static atomic_bool arm_panel_trap;
#define DIAG_REPORT ht_usb_summary()
#define XIP_FIELDS "xip_acc=%u xip_hit=%u "
#define XIP_ARGS xip_acc,xip_hit,
#else
#define DIAG_REPORT ""
#define XIP_FIELDS ""
#define XIP_ARGS
#endif
#include "display.inc"
// The Mode 13 extension is unused until after CPU self-test.
#define BOOT_SCRATCH
#include "testcases.h"
#include "startup.inc"
// Use the platform's Wi-Fi gate and Bluetooth arbitration, including offline
// retries. Only the presentation differs while the A3000 owns scanout.
static void boot_connections(void){
    net_boot_poll();
    presto_bluetooth_boot_poll();
    static unsigned last;
    unsigned now=time_us_32();
    if(last && now-last<100000u)return;
    last=now;
    char wifi[32];
    net_boot_status(wifi,sizeof wifi);
    boot_status_rows(wifi,presto_bluetooth_boot_status(),presto_keyboard_boot_status(),
                     presto_mouse_boot_status(),net_boot_has_address());
}
// SD staging is over before the panel switches to the guest.
uint8_t *boot_sector_buffer(void){return (uint8_t*)&shared_video;}
Bus machine; /* Exclusive cold Link and standard mode share this guest. */
extern atomic_uint audio_us,audio_late,audio_blocks;
extern unsigned audio_core;
extern bool audio_queue_ready(void);
static unsigned guest_us,render_us,desktop_crc,packed_crc,vid_crc;
extern unsigned drops;extern atomic_uint pwm_gain,stalls,played,depth,step_q16;
extern unsigned sd_result;
unsigned read_sd_rom(uint8_t *);
static u32 __attribute__((noinline,section(".flashdata.boot_crc"))) crc32(const uint8_t *p,unsigned n){
    u32 crc=~0u;
    while(n--){
        crc^=*p++;
        for(int j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);
    }
    return ~crc;
}
static void __attribute__((noinline,section(".flashdata.desktop_signature")))
desktop_signature(const uint8_t *ram){
    if(machine.reg[0]<=RAM_SIZE-81920 && machine.vid[56]==0xe000007a){
        desktop_crc=crc32(ram+machine.reg[0],81920);
        packed_crc=crc32((const uint8_t*)fb,256*sizeof fb[0]);
        vid_crc=crc32((const uint8_t*)machine.vid,16*sizeof machine.vid[0]);
    }
}

static void service(void){
    tud_task();
#if PRESTO_USB_LAB
    if(live)return;
#endif
    while(tud_cdc_available())(void)tud_cdc_read_char();
}
static unsigned next_log,boot_us,proof,paced_us;
static boot_button_t boot;
static bool pressed(void){
    return boot_button_press(&boot,!gpio_get(BOARD_BOOT_BUTTON_PIN),to_ms_since_boot(get_absolute_time()));
}
static void storage_poll(void){service();net_poll();}
static bool insert_media(const char *name,bool boot){
    machine.learning=machine.poll_phase=0;
#ifdef A3000_PILOTLOG
    if(!(boot ? boot_replace_adf(name,storage_poll) : replace_adf(name,storage_poll)))return false;
#else
    (void)boot;
    if(!replace_adf(name,storage_poll))return false;
#endif
    adf=1;disc_crc=crc32(disc,819200);
    // FileCore updates the map, directory and commander. Identify the game
    // separately by its unchanged application area, never by the filename.
    elite_crc=crc32(disc+0x1000,0x47c00)==0xcf2e49e1u?0x156d7bd6u:0;
    return true;
}
bool insert_sd(const char *name){return insert_media(name,false);}
#if defined(A3000_PILOTLOG) && defined(A3000_SD_PROMPT)
static bool sd_boot_dialog(void);
#endif
#include "boot_media.inc"
#include "elite_boot.inc"
#include "ui.inc"
#include "sd_dialog.inc"
#ifdef A3000_PILOTLOG
static bool __attribute__((noinline,section(".flashdata.sd_setup"))) sd_boot_dialog(void){
    // Use the menu palette for this exceptional boot path. The diagnostic
    // artwork in rows 400..440 is regenerated before scanout returns to it.
    atomic_store(&boot_view,2);
    sd_prompt_frame();
    atomic_store(&boot_view,0);
    while(sd_modal_active){
        service();net_boot_poll();watchdog_update();
        sd_prompt_frame();
        sleep_ms(5);
    }
    atomic_store(&boot_view,2);
    prepare_boot_logo();
    atomic_store(&boot_view,1);
    return sd_setup_approved();
}
#endif
static bool down_web[128];
static unsigned release_at;
void release_web(void){
    for(unsigned k=0;k<128;k++)if(down_web[k]){machine_key(k,false);down_web[k]=false;}
    release_at=0;
}
bool web_key(unsigned code,bool down){
    int k=code<104?(int)code:-1;
    if(!live || (sd_modal_active && down) || k<0 || machine.tail-machine.head>=100)return false;
    if(down_web[k]!=down){machine_key(k,down);down_web[k]=down;}
    release_at=time_us_32()+3000000;return true;
}
bool web_pointer(unsigned x,unsigned y,unsigned k){
    if(!live||sd_modal_active||x>=480||y>=256||k>3)return false;
    aim(x,y,k?111+k:0);return true;
}
#include "render.inc"
#include "plugin.inc"
#include "plugin_screen.inc"
static unsigned apps_start,apps_us,config_crc,drive_us,drive_steps,launch_steps;
// Only the due check runs on the hot path. Format the report from flash.
static void __attribute__((noinline,section(".flashdata.a3000_report")))
emit_usb(const char *state,unsigned crc,unsigned sd,unsigned screen){
    extern unsigned arc_sd_stats[8];
#if BT_MOUSE_BLE
    // An early POST failure can occur before PSRAM is usable.
    if(!board_psram() || board_psram_size() < (8u<<20)){
        tud_cdc_write_str("A3000 PRESTO USB " DIAG_VERSION " ");
        tud_cdc_write_str(state);tud_cdc_write_str("\r\n");tud_cdc_write_flush();return;
    }
    char *msg=(char *)board_psram()+ARC_USB_OFFSET;
    const size_t msg_size=ARC_USB_BYTES;
    // Only collect this in the existing 1.5 s USB report. hid/reports refer
    // to keyboard and joystick. No BLE address or key material goes to USB.
    bluetooth_setup_state_t bm;
    presto_mouse_setup_state(&bm);
#define BM_FIELDS "bmouse=%u,%u,%u,%u,%u,%u,%u "
#define BM_ARGS (unsigned)bm.ble,(unsigned)bm.connected,(unsigned)bm.remembered,(unsigned)bm.saving,(unsigned)bm.save_error,bm.reports,bm.error,

#else
#define BM_FIELDS ""
#define BM_ARGS
    static char msg[1900];
    const size_t msg_size=sizeof msg;
#endif
    extern void arc_net_counters(unsigned *);
    unsigned net[7];arc_net_counters(net);
#ifdef A3000_HANG_TRAP
    // Shared saturating counters include flash and noncacheable accesses.
    // Sample only at USB report time. Software totals wrap like host_us
    // so a skipped packet does not lose an interval. Discard the first
    // sample after connecting. Independent register reads have slight skew.
    static unsigned xip_acc,xip_hit;
    unsigned accesses=xip_ctrl_hw->ctr_acc,hits=xip_ctrl_hw->ctr_hit;
    xip_ctrl_hw->ctr_acc=0;
    xip_ctrl_hw->ctr_hit=0;
    xip_acc+=accesses;xip_hit+=hits;
#endif
    Bus *b=&machine;
    // Keep the infrequently used diagnostic format out of interpreter SRAM.
    static const char fmt[] __attribute__((section(".flashdata.a3000_usb"))) =
        "A3000 PRESTO USB " DIAG_VERSION " SYS=%u psram_div=%u state=%s sd=%u sd_result=%u source=%s nvreads=%u nvwrites=%u crc=%08x\r\n"
        "steps=%u slots=%u pc=%08x psr=%08x high=%08x overlay=%u rom=%u RAM=%u/%u logical=%u\r\n"
        "MEMC=%u CAM=%u VIDC=%u IOC=%u/%u last=%08x:%08x faults=%u first=%08x traps=%u vector=%u at=%08x\r\n"
        "vstart=%08x vend=%08x control=%08x frame_crc=%08x desktop_crc=%08x packed_crc=%08x vid_crc=%08x phase=1 idle_steps=%u stop=%u boot_checks=%u\r\nboot_us=%u decodes=%u slow=%u input_mode=%u keys=%u mouse=%u ack=%u proof=%08x hid=%u reports=%u err=%u pointer=%d,%d lcd=%u config_crc=%08x apps_us=%u drive_us=%u drive_steps=%u launch_steps=%u batched=%u scan=%u frames=%u rows=%u moves=%u adf=%u disc_crc=%08x disc_reads=%u disc_errors=%u probes=%u mode13=%u wait_steps=%u ram_steps=%u indexed=%u thumb=%u alu=%u motion=%u columns=%u fills=%u slopes=%u unpack=%u bget=%u poll_steps=%u poll_period=%u key_steps=%u os=%u,%u fingers=%u taps=%u missed=%u bonds=%u pwm=%u gain=%u vol=%u muted=%u snd=%u nz=%u out=%u drop=%u stall=%u depth=%u rate=%u paced_us=%u wifi=%u ntp=%u speed=%u host_us=%u guest_us=%u render_us=%u scan_us=%u audio_core=%u audio_us=%u dma_blocks=%u dma_late=%u plugin_calls=%u plugin_us=%u jr=%u seq=%u sdtime=%u,%u,%u,%u,%u,%u sdpatch=%u,%u net=%u,%u,%u,%u,%u,%u,%u " BM_FIELDS XIP_FIELDS "%s\r\nEND A3000\r\n";
    int n=snprintf(msg,msg_size,fmt,
        clock_get_hz(clk_sys),probe_div,state,sd,sd_result,sd&&!sd_result?"SD":"NONE",b->nvreads,b->nvwrites,crc,b->ticks,b->slots,cpu.r[15],cpu.psr,b->high,b->overlay,b->romreads,b->ramreads,b->ramwrites,b->logical,
        b->memwrites,b->camwrites,b->vidwrites,b->ioread,b->iowrite,b->lastaddr,b->lastval,b->unmapped,b->firstfault,cpu.exceptions,b->firstvec,b->firstfaultpc,
        b->reg[1],b->reg[2],b->vid[56],screen,desktop_crc,packed_crc,vid_crc,b->idle_steps,b->reason,b->high==HIGH+0x1ac&&b->camwrites&&b->logical&&b->vidwrites&&!b->unmapped,boot_us,stats.decodes,stats.slow,b->mode,b->keys,b->mouse,b->acks,proof,connected,reports,err,pointer_x(b),pointer_y(b),atomic_load(&display_request),config_crc,apps_us,drive_us,drive_steps,launch_steps,b->batched,b->scansteps,frames,rendered,moves,adf,disc_crc,drive_reads,drive_errors,b->probes,atomic_load(&game_mode),b->wait_steps,b->ram_steps,b->indexed_steps,b->thumb_steps,b->alu_steps,b->motion_steps,b->column_steps,b->fill_steps,b->slope_steps,b->unpack_steps,b->bget_steps,b->poll_steps,b->poll_period,b->key_steps,b->live?os_x():0,b->live?os_y():0,peak,clicks,missed,remembered,audio_ok,pwm_gain,volume,(unsigned)muted,b->samples,b->audible,played,drops,stalls,depth,step_q16,paced_us,net_boot_has_address(),clock_synced(),speed_pct, time_us_32(),guest_us,render_us,atomic_load(&scan_us),audio_core,atomic_load(&audio_us),atomic_load(&audio_blocks),atomic_load(&audio_late),plugin_calls,plugin_us,jameson_reads,commander_seq,arc_sd_stats[0],arc_sd_stats[1],arc_sd_stats[2],arc_sd_stats[3],arc_sd_stats[4],arc_sd_stats[5],arc_sd_stats[6],arc_sd_stats[7],net[0],net[1],net[2],net[3],net[4],net[5],net[6],BM_ARGS XIP_ARGS DIAG_REPORT);
#undef BM_FIELDS
#undef BM_ARGS
    if(n>0 && n<(int)msg_size && tud_cdc_write_available()>=(unsigned)n){
        tud_cdc_write(msg,n);tud_cdc_write_flush();
    }
}

// Core 0 records the same 1.5 s boundaries even when CDC is absent.
// Format only on demand. A full ring fits the A3000 HTTP reply buffer.
#include "api.h"
enum { HISTORY=120 };
typedef struct { unsigned us,steps,reads,mode; } ProfilePoint;
#if BT_MOUSE_BLE
_Static_assert(sizeof(ProfilePoint)*HISTORY<=ARC_PROFILE_BYTES,"Profile storage");
#define history ((ProfilePoint *)(board_psram()+ARC_PROFILE_OFFSET))
#else
static ProfilePoint history[HISTORY];
#endif
static unsigned hist_next,hist_count;
void arc_profile(api_req_t *r){
    api_reply(r,200,"{\"version\":\"" DIAG_VERSION "\",\"mhz\":%u,\"disc_crc\":\"%08x\","
        "\"faults\":%u,\"elite_clips\":%u,\"disc_errors\":%u,\"drop\":%u,\"stall\":%u,\"dma_late\":%u,"
        "\"hd4\":{\"mounted\":%s,\"recovered\":%u,\"writable\":%s,\"reads\":%u,\"writes\":%u,\"errors\":%u},"
        "\"columns\":[\"host_us\",\"steps\",\"disc_reads\",\"mode13\"],\"samples\":[",
        clock_get_hz(clk_sys)/1000000u,disc_crc,machine.unmapped,machine.elite_clips,drive_errors,
        drops,stalls,atomic_load(&audio_late),hd_capacity()?"true":"false",hd_recoveries,hd_writable()?"true":"false",
        hd_reads,hd_writes,hd_errors);
    if(!r->json || !r->out)return;
    size_t pos=strlen(r->out);
    for(unsigned i=0;i<hist_count;i++){
        unsigned j=(hist_next+HISTORY-hist_count+i)%HISTORY;
        int n=snprintf(r->out+pos,r->size-pos,"%s[%u,%u,%u,%u]",i?",":"",
            history[j].us,history[j].steps,history[j].reads,history[j].mode);
        if(n<0 || (size_t)n+3>r->size-pos){api_error(r,500,"Profile too large");return;}
        pos+=n;
    }
    if(pos+3>r->size){api_error(r,500,"Profile too large");return;}
    memcpy(r->out+pos,"]}",3);
}

#if PRESTO_USB_LAB
#include "usb_lab.inc"
#endif
static void log_usb(const char *state,unsigned crc,unsigned sd,unsigned screen){
    unsigned now=time_us_32();
    if((int32_t)(now-next_log)<0)return;
    next_log=now+1500000;
    if(live){
        history[hist_next].us=now;
        history[hist_next].steps=machine.ticks;
        history[hist_next].reads=drive_reads;
        history[hist_next].mode=!!atomic_load(&game_mode);
        hist_next=(hist_next+1)%HISTORY;
        if(hist_count<HISTORY)hist_count++;
    }
    if(!tud_cdc_connected())return;
    emit_usb(state,crc,sd,screen);
}

static void wait_here(const char *s,unsigned crc,unsigned sd,unsigned screen){
    line(230,"BOOT FOR BBC MASTER",2);
    for(;;){
        service();log_usb(s,crc,sd,screen);
        if(pressed() && system_choose("master"))net_restart(false);
    }
}
static void __no_inline_not_in_flash_func(slow_flash_timing)(void)
{
    const uint clkdiv = 3;
    const uint rxdelay = 2;
    hw_write_masked(&qmi_hw->m[0].timing,
                    ((clkdiv << QMI_M0_TIMING_CLKDIV_LSB) & QMI_M0_TIMING_CLKDIV_BITS) |
                    ((rxdelay << QMI_M0_TIMING_RXDELAY_LSB) & QMI_M0_TIMING_RXDELAY_BITS),
                    QMI_M0_TIMING_CLKDIV_BITS | QMI_M0_TIMING_RXDELAY_BITS);
}

// Keep clock and PSRAM setup in SRAM. Once XIP is stable, the one-time
// ROM, media and desktop checks can run from flash.
static __attribute__((noinline,section(".flashdata.a3000_boot")))
void start_desktop(uint8_t *ram,size_t bytes,unsigned *crc_out,unsigned *sd_out,unsigned *screen_out){
    unsigned error=selftest();
    bool ok=bytes>=(8u<<20)&&ram&&!error&&diagnostic(&machine,&cpu,(u32*)ram);

    tusb_rhport_init_t init={.role=TUSB_ROLE_DEVICE,.speed=TUSB_SPEED_AUTO};
    tusb_init(0,&init);
    if(!ok){info_screen();line(216,"BOOT SELFTEST FAILED",4);wait_here("SELFTEST_FAILED",0,0,0);}
    uint8_t *rom=ram+RAM_SIZE;
    // Plugin RAM is above the ROM, guest RAM and both disc banks.
    plugin_io.base.ram=ram;
    app_load(MACHINE_MODEL_A3000,NULL,NULL);
    if(plugin_picture()){
        // Show the plugin artwork on its own, only when provided.
        unsigned shown=time_us_32();
        while(time_us_32()-shown<1000000u)service();
    }
    info_screen();
    line(76,"DIAGNOSTIC ROM PASSED",2);
    line(114,"DHCP IP ADDRESS",7);
    line(216,"STARTING NETWORK...",7);
    net_init();boot_connections();
    arc_media_progress(false,0,ROM_SIZE);
    unsigned sd=read_sd_rom(rom),size=sd,crc=0;
    if(size==ROM_SIZE){
        line(216,"CHECKING ROM",7);
        crc=crc32(rom,size);
    }
    if(!boot_rom_valid(size,crc))wait_here("SD_ERROR",crc,sd,0);
    for(unsigned i=0;i<RAM_SIZE;i+=4096){memset(ram+i,0,4096);service();}
    line(216,"CHECKING ADF...",7);
    boot_floppy();
    bool hard_disc=hd_boot();
    line(99,"",7);
    reset_bus(&machine,&cpu,(u32*)ram,(u32*)rom,size);
    boot_connections();
    presto_preferences_restore();
    line(76,"RISC OS 3.11 / 2 MB",2);
    line(216,"",7);
    unsigned screen=0,start=time_us_32();
    for(unsigned batch=0;batch<START_STEPS/1000000 && !machine.reason;batch++){
        for(unsigned i=0;i<1000000 && !machine.reason;i+=4000){
            advance(&cpu,4000);
            service();
            boot_connections();
            if(!(i%100000)){
                clock_poll(&machine);
                if(pressed() && system_choose("master"))net_restart(false);
            }
            log_usb("BOOTING",crc,sd,screen);
        }
        if(batch==0)line(216,"STARTING RISC OS...",7);
        if(batch==65)line(216,"LOADING ROM MODULES...",7);
        if(batch==115)line(216,adf?"OPENING DESKTOP...":"OPENING DESKTOP",7);
        boot_progress(batch+1,cpu.r[15],machine.reg[0]);
    }
    boot_us=time_us_32()-start;
    screen=crc32(ram,81920);
    bool match=machine.high==HIGH+0x1ac && machine.mode==3 &&
        machine.vid[56]==0xe000007a && !machine.unmapped && machine.camwrites && machine.logical && !machine.reason;
    if(!match){line(216,"DESKTOP CHECK FAILED",4);wait_here("TRACE_STOP",crc,sd,screen);}
    machine.live=1;
    if(adf){
        unsigned begin=machine.ticks;
        apps_start=time_us_32();
        bool opened=open_boot_floppy(hard_disc);
        drive_us=time_us_32()-apps_start;
        drive_steps=machine.ticks-begin;
        if(opened)boot_elite();
        launch_steps=machine.ticks-begin-drive_steps;
        apps_us=time_us_32()-apps_start;
    }
    if(machine.reason||machine.unmapped){
        line(216,"DRIVE 0 FAILED",4);
        wait_here("DISC_FAIL",crc,sd,screen);
    }
    *crc_out=crc;*sd_out=sd;*screen_out=screen;
}

// Ordinary cold boot runs only after flash timing and PSRAM setup.
// Keep the steady-state loop and the LCD and audio IRQ paths in SRAM.
static void __attribute__((noinline,section(".flashdata.standard_start")))
standard_start(uint8_t *ram,size_t bytes,unsigned *crc,unsigned *sd,unsigned *screen){
    for(unsigned i=0;i<480;i++){
        rows[i]=(const uint16_t*)fb[i];
        fb[i][60]=BOARD_DISPLAY_ROW_END;
    }
    gpio_init(BOARD_BOOT_BUTTON_PIN);gpio_pull_up(BOARD_BOOT_BUTTON_PIN);pressed();
    atomic_store(&boot_view,2); // Blank until self-test and plugin validation finish.
    board_leds_init();
    prepare_palette();
    multicore_launch_core1(panel);
    while(!atomic_load(&ready))tight_loop_contents();
    if(atomic_load(&display_request)!=2){info_screen();line(216,"DISPLAY FAILED",4);wait_here("LCD_FAIL",0,0,0);}
    start_desktop(ram,bytes,crc,sd,screen);
    atomic_store(&boot_view,false);
    desktop(ram);live=true;
    desktop_signature(ram);
    machine.desktop_idle=1;
#ifdef A3000_HANG_TRAP
    // Start after ROM, media and the desktop checks have finished.
    ht_init_core0();
    atomic_store(&arm_panel_trap,true);
#endif
}

int main(void){
#if PRESTO_USB_LAB
    lab_reset_reason = watchdog_hw->reason;
    lab_wdt_expired = watchdog_enable_caused_reboot();
#endif
    vreg_set_voltage(VREG_VOLTAGE_1_25);
    sleep_ms(10);
    slow_flash_timing();
#ifdef A3000_TEST_266
    // Same voltage and flash divider as the 250 MHz control.
    if(!set_sys_clock_khz(266000,false)) set_sys_clock_khz(250000,true);
#else
    set_sys_clock_khz(250000,true);
#endif
    old_clk=pads_qspi_hw->io[0];old_data=pads_qspi_hw->io[1];old_ctrl=xip_ctrl_hw->ctrl;


    pads_qspi_hw->io[0]=(2u<<PADS_QSPI_GPIO_QSPI_SCLK_DRIVE_LSB)|PADS_QSPI_GPIO_QSPI_SCLK_SLEWFAST_BITS;
    for(unsigned i=1;i<=4;i++)hw_clear_bits(&pads_qspi_hw->io[i],PADS_QSPI_GPIO_QSPI_SD0_SCHMITT_BITS);
    size_t bytes=board_psram_init();
#ifdef A3000_ELITE_LINK
    extern void link_select(size_t);
    link_select(bytes);
#endif
    uint8_t *ram=board_psram();
    unsigned crc,sd,screen;
    standard_start(ram,bytes,&crc,&sd,&screen);
    unsigned refresh=0,poll=0,pace_poll=0;
    unsigned deadline=time_us_32(),meter=deadline,ticks=machine.ticks;
    while(!machine.reason){
        unsigned before_poll=machine.poll_steps, before_idle=machine.idle_steps;
        unsigned before_wait=machine.wait_steps;
        if(!osd_open){
            unsigned start=time_us_32();
            advance(&cpu,800);
            guest_us+=time_us_32()-start;
            pointer_step();
        }
        // Also pace active OS_Byte waits outside Mode 13. Cover short IRQ
        // handlers for one frame without throttling ordinary desktop loading.
        // Accelerated ROM waits can produce PCM faster than the DMA consumes
        // it. Pace these waits once the queue reaches half capacity. Keep the
        // existing one-frame hold across IRQs. Mode 13 already has a clock.
        if(machine.poll_steps!=before_poll || machine.idle_steps!=before_idle ||
           (machine.wait_steps!=before_wait && machine.vid[56]!=0xe000007c &&
            !arc_boost && audio_ok && audio_queue_ready()))pace_poll=200;
        else if(pace_poll)pace_poll--;
        unsigned now=time_us_32();
        // Keep flash-resident USB and radio code off the 10 kHz instruction path.
        static unsigned serviced;
        if(now-serviced>=500){
#ifdef A3000_HANG_TRAP
            ht_beat0++;
#endif
            serviced=now;service();net_poll();radio_poll();
#if PRESTO_USB_LAB
            lab_poll();
#endif
            log_usb("LIVE",crc,sd,screen);
            now=time_us_32();
        }
        // Keep display and transport on wall time, pilot input on guest vsync.
        // Rebase the deadline continuously while uncapped, including timer wrap.
        if(osd_open){arc_boost=false;plugin_audio_poll(false,0);}
        static bool was_open;
        if(osd_open!=was_open){was_open=osd_open;if(osd_open)arc_notes_off();}
        if(arc_boost && machine.vsync!=plugin_vsync)plugin_frame();
        if(arc_boost && sd_persist_pending())arc_boost=false;
        bool quiet=arc_boost||sd_modal_active;
        if(quiet!=accelerated){
            plugin_audio_turbo(quiet);
            now=deadline=time_us_32();
        }
        if(!arc_boost && !osd_open && (pace_poll || machine.vid[56]==0xe000007c)){
            deadline+=100;
            int32_t lead=(int32_t)(deadline-now);
            if(lead>0){
                paced_us+=lead;
                while((int32_t)(deadline-time_us_32())>0)tight_loop_contents();
                now=time_us_32();
            }else if(lead< -20000)deadline=now-20000;
        }else deadline=now;
        if(now-poll>=5000){
            if(!osd_open && machine.vsync!=plugin_vsync)plugin_frame();
            if(!sd_modal_active)sd_persist_frame();
            net_frame();
            if(!installing){
                if(sd_request_state()!=SD_PROMPT_IDLE && boot_status_visible())boot_status_interrupt();
                if(!sd_prompt_frame())boot_status_frame();
            }
            poll=now;
            if(release_at && (int32_t)(now-release_at)>=0)release_web();
        }
        if(now-meter>=1000000){
            speed_pct=((uint64_t)(machine.ticks-ticks)*100+4*(now-meter))/(8ull*(now-meter));
            meter=now;ticks=machine.ticks;clock_poll(&machine);
        }
        if(now-refresh>=16667){
            if(!osd_open){
                unsigned start=time_us_32();
                desktop(ram);
                render_us+=time_us_32()-start;
            }
            board_leds_frame(0);refresh=now;
        }
        if(osd_open){deadline=meter=now;ticks=machine.ticks;sleep_us(200);}
    }
    live=false;line(216,"TRACE STOPPED",4);wait_here("TRACE_STOP",crc,sd,screen);
}

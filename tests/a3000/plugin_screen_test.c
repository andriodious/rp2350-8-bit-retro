// Native test of the A3000 panel drawing code, without display hardware.
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "font.h"
#include "machine_hook.h"
#define BOARD_DISPLAY_ROW_WORDS 61
#define BOARD_DISPLAY_ROW_END 8
#define BOARD_STATUS_BYTES (512*1024)
#define DIAG_VERSION "TEST"
#define clock_get_hz(c) 266000000u
typedef uint32_t u32;
static uint32_t fb[480][61],scratch[BOARD_STATUS_BYTES/4];
static bool live=true,osd_open;
static atomic_uint boot_view=1;
static uint8_t *board_psram(void){return (uint8_t*)scratch;}
static unsigned board_psram_size(void){return sizeof scratch;}
static void arc_present(const uint32_t *p){
    osd_open=p!=NULL;
    if(p)memcpy(fb[240],p,240*sizeof fb[0]);
}
static uint8_t px[480*256/2];
static struct machine_boot_image image={480,256,px};
static const struct machine_boot_image *app_boot_image(void){return &image;}
#ifdef __APPLE__
#define __attribute__(a)
#endif
#include "startup.inc"
static atomic_uint display_request=2;
static const uint16_t *rows[481],*rgb_rows[481];
static bool parked,deny;
static unsigned time_us_32(void){static unsigned t;return t+=1000;}
static void tight_loop_contents(void);
static bool board_display_switch_nula(bool rgb,const uint16_t *const *table){
    assert(osd_open && !table[480]);
    for(unsigned y=0;y<480;y++){
        unsigned src=rgb?y*256/480:240+y/2;
        assert(table[y]==(const uint16_t*)fb[src]);
        if(!rgb)assert(fb[src][60]==8);
    }
    return !deny;
}
#include "install_display.inc"
static void tight_loop_contents(void){
    if(!parked)panel_switch(atomic_load(&display_request));
}
static unsigned polls;
static void service(void){}
static void boot_connections(void){polls++;}
#include "plugin_screen.inc"
int main(void){
    for(unsigned y=0;y<480;y++)rgb_rows[y]=(const uint16_t*)fb[y*256/480];
    parked=true;
    machine_install_screen("TIMEOUT",0);
    assert(!installing && !osd_open && display_request==PANEL_RGB);
    parked=false;deny=true;
    machine_install_screen("REFUSED",0);
    assert(!installing && !osd_open && display_request==PANEL_RGB);
    deny=false;
    memset(px,0xba,sizeof px);
    for(unsigned i=0;i<480;i++)fb[i][60]=8;
    image.w=320;assert(!plugin_picture() && boot_view==1);
    image.w=480;assert(plugin_picture() && boot_view==2);
    for(unsigned y=0;y<208;y++)for(unsigned i=0;i<60;i++)assert(fb[y][i]==0x32323232);
    arc_media_progress(false,2048,2048);
    assert(!polls && fb[231][1]==0 && fb[99][0]==0x32323232);
    info_screen();
    assert(boot_view==1 && fb[231][1]==0 && fb[0][0]==0);
    uint32_t header[7][61];memcpy(header,fb[63],sizeof header);
    arc_media_progress(false,2048,2048);
    assert(((uint8_t*)fb[89])[152]==0x22 && ((uint8_t*)fb[89])[153]==0x11);
    arc_media_progress(true,800,800);
    assert(((uint8_t*)fb[89])[229]==0x22 && polls==2);
    assert(!memcmp(header,fb[63],sizeof header));
    boot_view=0;
    arc_media_progress(true,1,800);
    assert(polls==2 && ((uint8_t*)fb[89])[229]==0x22);
    machine_install_screen("RECEIVING PLUGIN",0);
    assert(osd_open && display_request==PANEL_PACKED);
    parked=true;
    for(unsigned p=0;p<=1000;p++){
        machine_install_screen("WRITING FLASH",p);
        unsigned count=0;
        for(unsigned x=0;x<480;x++){
            unsigned col=(fb[240+231][x/8]>>(4*(x%8)))&15;
            assert(col==(x<8||x>=472?0:x>=10 && x<10+460*p/1000?3:1));
            count+=col==3;
        }
        assert(count==460*p/1000);
    }
    parked=false;
    machine_install_screen(NULL,-1);
    assert(display_request==PANEL_RGB);
    assert(!osd_open && !installing);
    for(unsigned i=0;i<480;i++)assert(fb[i][60]==8);
    puts("All 1001 gauge positions, row markers, palette masking and overlay dismissal passed");
}

// SPDX-License-Identifier: GPL-3.0-only
// Native harness for the production A3000 menu. Use a synthetic guest
// framebuffer and PSRAM canaries, with no Pico SDK or SD card required.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>
#include "board_config.h"
#include "font.h"

static uint32_t fb[480][BOARD_DISPLAY_ROW_WORDS], guest[256][BOARD_DISPLAY_ROW_WORDS];
static uint32_t ram[BOARD_STATUS_BYTES/4+128];
static uint8_t *board_psram(void){return (uint8_t *)ram;}
static size_t board_psram_size(void){return sizeof ram;}
static struct {int learning,poll_phase;} machine;
static bool osd_open;
static unsigned fingers;
static atomic_uint overlay,game_mode,sprite_index;
static bool menu_frame,nula_menu;
enum { NULA_SOURCE_ROWS=256, BOOT_LOGO_ROW=400,BOOT_LOGO_WIDTH=77,BOOT_LOGO_HEIGHT=41 };
static unsigned boot_frame,desk_frame;
static uint32_t palette[3][256];
static const uint16_t *rgb_rows[481];
typedef struct {
    int x,y;
    unsigned height;
    bool game;
    uint16_t colour[4];
    uint8_t bits[32][8];
} VidcCursor;
static VidcCursor sprites[2];
static void prepare_boot_logo(void){}
#define expand_game(...) assert(false)
#include "status_source.inc"
#ifndef SD_DIALOG_TEST
#include "sd_prompt.inc"
#endif

static void prepare_fixture(void){
    prepare_palette();
    memset(ram,0xa5,sizeof ram);
    for(unsigned r=0;r<256;r++)for(unsigned i=0;i<BOARD_DISPLAY_ROW_WORDS;i++)
        fb[r][i]=guest[r][i]=r*65537u+i;
}

#ifndef SD_DIALOG_TEST
static void capture(const char *name,unsigned state,unsigned focus){
    sd_prompt_show(state,focus);
    assert(osd_open && atomic_load(&overlay));
    menu_frame=nula_menu=atomic_load(&overlay);
    assert(!memcmp(fb,guest,240*sizeof(SdRow)));
    size_t first=sizeof ram-BOARD_STATUS_BYTES;
    const uint8_t *ps=board_psram();
    assert(!memcmp(ps+first,guest[240],16*sizeof(SdRow)));
    assert(!memcmp(ps+first+240*sizeof(SdRow),fb[240],240*sizeof(SdRow)));
    for(size_t i=0;i<sizeof ram;i++){
        if(i>=first && i<first+16*sizeof(SdRow))continue;
        if(i>=first+240*sizeof(SdRow) && i<first+480*sizeof(SdRow))continue;
        assert(ps[i]==0xa5);
    }
    FILE *out=fopen(name,"wb");
    assert(out);
    for(unsigned y=0;y<480;y++){
        unsigned r=nula_source_row(y);
        uint32_t pixels[240];
        assert(r==y/2 && fb[240+r][60]==BOARD_DISPLAY_ROW_END);
        assert(scan_row(r,pixels)==1);
        for(unsigned x=0;x<60;x++)assert(!(fb[240+r][x]&0x88888888));
        assert(fwrite(pixels,1,sizeof pixels,out)==sizeof pixels);
    }
    assert(fclose(out)==0);
}
int main(void){
    prepare_fixture();
    for(unsigned y=0;y<=480;y++)for(unsigned x=0;x<=480;x++){
        unsigned expected=SD_PROMPT_NONE;
        if(y>=320 && y<376){
            if(x>=52 && x<228)expected=SD_PROMPT_OKAY;
            if(x>=252 && x<428)expected=SD_PROMPT_CANCEL;
        }
        assert(sd_prompt_hit(x,y)==expected);
    }
    assert(sd_prompt_hit(UINT32_MAX,UINT32_MAX)==SD_PROMPT_NONE);
    capture("SD-Insert.rgb565",SD_PROMPT_INSERT,SD_PROMPT_NONE);
    capture("SD-Okay.rgb565",SD_PROMPT_INSERT,SD_PROMPT_OKAY);
    capture("SD-Checking.rgb565",SD_PROMPT_CHECKING,SD_PROMPT_NONE);
    capture("SD-Missing.rgb565",SD_PROMPT_MISSING,SD_PROMPT_NONE);
    capture("SD-Mismatch.rgb565",SD_PROMPT_WRONG,SD_PROMPT_NONE);
    capture("SD-Error.rgb565",SD_PROMPT_ERROR,SD_PROMPT_NONE);
    capture("SD-Cancel.rgb565",SD_PROMPT_INSERT,SD_PROMPT_CANCEL);
    capture("SD-Setup.rgb565",SD_PROMPT_INSERT|SD_PROMPT_SETUP,SD_PROMPT_NONE);
    arc_present(NULL);
    assert(!osd_open && !atomic_load(&overlay));
    assert(!memcmp(guest,fb,sizeof guest));
    puts("PASS 8 status captures, PSRAM bounds, LCD markers, hit tests, 256 guest rows restored");
    return 0;
}
#endif

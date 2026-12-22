// SPDX-License-Identifier: GPL-3.0-only
// A3000 write retry overlay. Coordinates are physical touch/LCD pixels.
// The menu uses 240 doubled rows with two 4-bit pixels per byte.
#include "sd_request.h"

enum { SD_PROMPT_NONE, SD_PROMPT_OKAY, SD_PROMPT_CANCEL };
enum { SD_PROMPT_SETUP=0x80 };
enum {
    SD_LEFT=52, SD_RIGHT=252, SD_TOP=320, SD_WIDTH=176, SD_HEIGHT=56,
    SD_BLACK=0, SD_CYAN=3, SD_GOLD=6, SD_WHITE=7
};
typedef uint32_t SdRow[BOARD_DISPLAY_ROW_WORDS];
#if defined(__arm__)
#define SD_UI __attribute__((section(".flashdata.sd_prompt")))
#define SD_LABELS __attribute__((section(".flashdata.sd_labels")))
#else
#define SD_UI
#define SD_LABELS
#endif

static unsigned SD_UI __attribute__((noinline)) sd_prompt_hit(unsigned x,unsigned y){
    if(y-SD_TOP<SD_HEIGHT){
        if(x-SD_LEFT<SD_WIDTH)return SD_PROMPT_OKAY;
        if(x-SD_RIGHT<SD_WIDTH)return SD_PROMPT_CANCEL;
    }
    return SD_PROMPT_NONE;
}

// All boxes are aligned to 2x2 cells. Never overwrite the scanline marker.
static void SD_UI sd_box(SdRow *p,unsigned x,unsigned y,unsigned w,unsigned h,unsigned ink){
    for(unsigned row=y/2;row<(y+h)/2;row++)
        memset((uint8_t *)p[row]+x/2,ink*17u,w/2);
}

static void SD_UI sd_line(SdRow *p,unsigned y,const char *label,unsigned ink){
    panel_text(p,240-6*strlen(label),y/2,label,ink);
}

// Use the same glyphs in double size for the title and touch targets.
static void SD_UI sd_title(SdRow *p,unsigned centre,unsigned y,const char *label,unsigned ink){
    unsigned x=centre-12*strlen(label)+2;
    for(;*label;label++,x+=24){
        const char *g=strchr(alphabet,*label);
        if(!g)continue;
        for(unsigned j=0;j<7;j++)for(unsigned i=0;i<5;i++)
            if(glyphs[g-alphabet][j]&(16>>i))sd_box(p,x+4*i,y+4*j,4,4,ink);
    }
}

static void SD_UI sd_button(SdRow *p,unsigned x,unsigned focus,unsigned action){
    bool primary=action==SD_PROMPT_OKAY;
    if(focus==action){
        sd_box(p,x-8,SD_TOP-8,SD_WIDTH+16,SD_HEIGHT+16,SD_GOLD);
        sd_box(p,x-4,SD_TOP-4,SD_WIDTH+8,SD_HEIGHT+8,SD_BLACK);
    }
    sd_box(p,x,SD_TOP,SD_WIDTH,SD_HEIGHT,primary?SD_CYAN:SD_WHITE);
    if(!primary)sd_box(p,x+4,SD_TOP+4,SD_WIDTH-8,SD_HEIGHT-8,SD_BLACK);
    sd_title(p,x+SD_WIDTH/2,SD_TOP+(SD_HEIGHT-28)/2,primary?"OKAY":"CANCEL",
             primary?SD_BLACK:SD_WHITE);
}

static void SD_UI __attribute__((noinline)) sd_prompt_show(unsigned state,unsigned focus){
    // Keep the lookup table and the complete renderer in XIP. Otherwise the
    // compiler can hoist a switch table and inline the prompt into hot SRAM.
    static const char *const labels[][2] SD_LABELS={
        [SD_PROMPT_INSERT]={"INSERT SD CARD","USE THE ORIGINAL CARD."},
        [SD_PROMPT_MISSING]={"NO CARD FOUND","PUSH THE SD CARD FULLY IN."},
        [SD_PROMPT_WRONG]={"DISC MISMATCH","USE THE ORIGINAL CARD AND DISC."},
        [SD_PROMPT_ERROR]={"SD CARD ERROR","CHECK THE CARD IS WRITABLE."},
        [SD_PROMPT_CHECKING]={"CHECKING CARD","PLEASE LEAVE THE CARD IN."}
    };
    bool setup=(state&SD_PROMPT_SETUP)!=0;
    state&=~SD_PROMPT_SETUP;
    if(state>=sizeof labels/sizeof labels[0] || !labels[state][0])return;
    // arc_present keeps the underlying 16 guest rows at the start of the
    // status reservation. Stage here, exactly where the normal menu does.
    _Static_assert(BOARD_STATUS_BYTES>=480*sizeof(SdRow),"A3000 status reservation");
    SdRow *stage=(void *)(board_psram()+board_psram_size()-BOARD_STATUS_BYTES+240*sizeof(SdRow));
    memset(stage,0,240*sizeof(SdRow));
    for(unsigned r=0;r<240;r++)stage[r][BOARD_DISPLAY_ROW_WORDS-1]=BOARD_DISPLAY_ROW_END;

    // The busy screen has no active controls. Centre the shorter group.
    bool busy=state==SD_PROMPT_CHECKING;
    SdRow *p=stage+(busy?36:0);
    const char *heading=setup?(busy?"SETUP IN PROGRESS":"SETUP PAUSED")
                             :(busy?"SAVE IN PROGRESS":"SAVE PAUSED");
    unsigned rule=168-6*strlen(heading);
    sd_box(p,52,52,rule,2,SD_CYAN);
    sd_line(p,46,heading,SD_CYAN);
    sd_box(p,428-rule,52,rule,2,SD_CYAN);

    // SD card silhouette with a clipped corner, contacts and label.
    sd_box(p,208,92,64,80,SD_CYAN);
    sd_box(p,212,96,56,72,SD_BLACK);
    for(unsigned step=0;step<4;step++){
        sd_box(p,208,92+4*step,16-4*step,4,SD_BLACK);
        sd_box(p,224-4*step,92+4*step,4,4,SD_CYAN);
    }
    for(unsigned i=0;i<5;i++)sd_box(p,226+8*i,102,4,16,SD_GOLD);
    sd_box(p,218,132,44,4,SD_CYAN);
    sd_box(p,218,142,44,4,SD_CYAN);
    sd_box(p,218,152,26,4,SD_CYAN);

    sd_title(p,240,202,labels[state][0],SD_WHITE);
    sd_line(p,252,labels[state][1],SD_WHITE);
    if(busy){
        sd_line(p,278,"DO NOT SWITCH OFF.",SD_GOLD);
    }else{
        sd_line(p,278,setup?"TAP OKAY TO RETRY SETUP.":"TAP OKAY TO SAVE AND RESUME.",SD_WHITE);
        sd_button(p,SD_LEFT,focus,SD_PROMPT_OKAY);
        sd_button(p,SD_RIGHT,focus,SD_PROMPT_CANCEL);
        sd_line(p,398,setup?"CANCEL OPENS THE DESKTOP.":"CANCEL KEEPS THE SAVE IN RAM ONLY.",SD_GOLD);
        sd_line(p,422,setup?"SETUP WILL RETRY AT NEXT BOOT.":"PRESS BOOT TO RETRY.",SD_WHITE);
    }
    arc_present(&stage[0][0]);
}
#undef SD_UI
#undef SD_LABELS

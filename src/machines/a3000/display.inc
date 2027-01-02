#include "presto_nula_display.h"
static atomic_uint display_request,overlay;
static const uint16_t *rgb_rows[481];
static uint32_t palette[3][256];
static uint16_t pin_rgb(unsigned v){
    unsigned r=v&15,g=(v>>4)&15,b=(v>>8)&15;
    uint32_t w=(((r*31/15)<<11)|((g*63/15)<<5)|(b*31/15))<<16;
    __asm("rbit %0, %1":"+r"(w));return w;
}
// Before the menu owns rows 240..479, keep the scaled RGB565 logo
// above the poll trace. No flash reads or resampling in the row IRQ.
enum { BOOT_LOGO_ROW=400, BOOT_LOGO_WIDTH=77, BOOT_LOGO_HEIGHT=41 };
_Static_assert(BOOT_LOGO_ROW*sizeof fb[0]>=sizeof screen_store.run,"poll overlap");
_Static_assert(BOOT_LOGO_ROW+BOOT_LOGO_HEIGHT<=480,"logo rows");
_Static_assert(BOOT_LOGO_WIDTH*2<=240,"preserve DMA row marker");
static void prepare_boot_logo(void){
    for(unsigned y=0;y<BOOT_LOGO_HEIGHT;y++){
        const uint16_t *src=arc_logo[y*55/BOOT_LOGO_HEIGHT];
        uint16_t row[BOOT_LOGO_WIDTH];
        for(unsigned x=0;x<BOOT_LOGO_WIDTH;x++)row[x]=src[x*96/BOOT_LOGO_WIDTH];
        memcpy(fb[BOOT_LOGO_ROW+y],row,sizeof row);
    }
}
static void __attribute__((noinline,section(".flashdata.prepare_palette"))) prepare_palette(void){
    prepare_boot_logo();
    static const unsigned colours[3][16]={
        {0xfff,0xddd,0xbbb,0x999,0x777,0x555,0x333,0x000,0x940,0x0ee,0x0c0,0x00d,0xbee,0x085,0x0bf,0xfb0},
        {0x000,0x121,0x4f5,0xfff,0x11c,0x999,0xaaa,0xeee},
        {0x000,0xf00,0x0f0,0xff0,0x00f,0xf0f,0x0ff,0xfff}
    };
    for(unsigned c=0;c<3;c++)for(unsigned i=0;i<256;i++)
        palette[c][i]=(uint32_t)pin_rgb(colours[c][i>>4])<<16|pin_rgb(colours[c][i&15]);
    for(unsigned y=0;y<480;y++)rgb_rows[y]=(const uint16_t*)fb[y*256/480];
}
// Once core 1 has retired the boot view, its LUT becomes the second
// desktop bank. Core 0 never writes the active bank or a pending one.
static atomic_uint desk_request,desk_ack=2;
static unsigned desk_frame;
static void update_desktop_palette(const uint32_t *vid){
    static uint32_t previous[16];
    static bool valid;
    if(valid && !memcmp(previous,vid,sizeof previous))return;
    unsigned bank=atomic_load(&desk_request);
    if(atomic_load(&desk_ack)!=bank)return;
    bank^=1;
    uint16_t colours[16];
    for(unsigned i=0;i<16;i++)colours[i]=pin_rgb(vid[i]);
    for(unsigned i=0;i<256;i++)
        palette[bank][i]=((uint32_t)colours[i>>4]<<16)|colours[i&15];
    memcpy(previous,vid,sizeof previous);
    valid=true;
    atomic_store(&desk_request,bank);
}
// Mode 13 needs 80 more index bytes per row than the packed desktop.
static union { uint32_t pixels[256][20],test[2048]; } shared_video;
#define extra_pixels shared_video.pixels
static atomic_uint game_mode;
// Core 0 publishes an immutable cursor between core 1 scanline interrupts.
typedef struct {
    int x,y;
    uint8_t height;
    bool game;
    uint16_t colour[4];
    uint8_t bits[32][8];
} VidcCursor;
static VidcCursor sprites[2];
static atomic_uint sprite_index;
static void publish_cursor(bool game,const uint8_t *ram,unsigned base,int x,int y,int h,const uint32_t *vid){
    unsigned next=atomic_load(&sprite_index)^1;
    VidcCursor *s=&sprites[next];
    // In Mode 13 the VIDC horizontal cursor start at the left edge is 125.
    s->game=game;
    s->x=game?x+109:x-21;s->y=y;
    s->height=h>32?32:h>0?h:0;
    if(base>RAM_SIZE-8*s->height)s->height=0;
    if(s->height){
        memcpy(s->bits,ram+base,8*s->height);
        for(int k=1;k<=3;k++)s->colour[k]=pin_rgb(vid[16+k]);
    }
    atomic_store(&sprite_index,next);
}
static uint16_t game_lut[256];
static void update_game_palette(const uint32_t *vid){
    for(unsigned i=0;i<256;i++){
        unsigned colour=(vid[i&15]&0x737)|((i&16)>>1)|((i&96)<<1)|((i&128)<<4);
        game_lut[i]=pin_rgb(colour);
    }
}
static inline void expand_game(const uint32_t*src,uint32_t*out,unsigned count){
    for(unsigned i=0;i<count;i++){
        uint32_t w=*src++;
        uint32_t a=game_lut[w&255],b=game_lut[(w>>8)&255];
        uint32_t c=game_lut[(w>>16)&255],d=game_lut[w>>24];
        *out++=a|(b<<16);*out++=b|(c<<16);*out++=d|(d<<16);
    }
}
static atomic_uint boot_view=1; // 0 guest, 1 diagnostic, 2 plugin
// Keep the reader and the DMA table on the same geometry for the entire frame.
static bool menu_frame;
static unsigned boot_frame=1;
bool arc_latch_menu(void){
#ifdef A3000_ELITE_LINK
    extern unsigned link_role;
    extern bool link_latch_menu(void);
    if(link_role)return link_latch_menu();
#endif
    menu_frame=atomic_load(&overlay)!=0;
    boot_frame=atomic_load(&boot_view);
    if(!boot_frame){
        desk_frame=atomic_load(&desk_request);
        atomic_store(&desk_ack,desk_frame);
    }
    return menu_frame || boot_frame;
}
#if PRESTO_USB_LAB
// No out-of-line calls permitted in the LCD IRQ during flash writes.
static inline __attribute__((always_inline)) int compose_row(unsigned y,void *dst,
        unsigned boot_frame,bool menu_frame,unsigned desk_frame){
#else
static inline int scan_row(unsigned y,void*dst){
#endif
    if(boot_frame){
        const uint32_t *boot_lut=palette[boot_frame];
        const uint32_t *line=fb[y];
        uint32_t *out=dst;
        for(unsigned i=0;i<60;i++){
            uint32_t w=line[i];
            for(unsigned k=0;k<4;k++,w>>=8)*out++=boot_lut[w&255];
        }
        if(boot_frame==1 && y>=10 && y<10+BOOT_LOGO_HEIGHT){
            // Keep the IRQ in SRAM. A bulk memcpy here calls XIP code.
            const uint32_t *logo=fb[BOOT_LOGO_ROW+y-10];
            volatile uint32_t *to=(uint32_t*)dst+8;
            for(unsigned i=0;i<BOOT_LOGO_WIDTH/2;i++)to[i]=logo[i];
            ((uint16_t*)dst)[16+BOOT_LOGO_WIDTH-1]=(uint16_t)logo[BOOT_LOGO_WIDTH/2];
        }
        return 1;
    }
    const uint32_t *src;
    unsigned ui=0;
    if(menu_frame){src=fb[240+y];ui=2;}

    else src=fb[y];
    uint32_t *out=dst,*lut=palette[ui?ui:desk_frame];
    if(!ui&&atomic_load(&game_mode)){
        expand_game(src,out,60);expand_game(extra_pixels[y],out+180,20);
        const VidcCursor *s=&sprites[atomic_load(&sprite_index)];
        unsigned row=y-s->y;
        if(s->game && row<s->height){
            for(int i=0;i<32;i++){
                int x=s->x+i;
                unsigned k=(s->bits[row][i/4]>>((i%4)*2))&3;
                if(!k||(unsigned)x>=320)continue;
                // Match expand_game's repeated second and fourth pixels.
                unsigned px=x*3/2;
                ((uint16_t*)dst)[px]=s->colour[k];
                if(x&1)((uint16_t*)dst)[px+1]=s->colour[k];
            }
        }
        return 1;
    }
    for(int i=0;i<60;i++){
        uint32_t w=src[i];
        *out++=lut[w&255];*out++=lut[w>>8&255];
        *out++=lut[w>>16&255];*out++=lut[w>>24];
    }
    // A VIDC cursor has three independent colours. Apply them after
    // expanding desktop pixels, so no desktop palette slot is borrowed.
    if(!ui){
        const VidcCursor *s=&sprites[atomic_load(&sprite_index)];
        unsigned row=y-s->y;
        if(!s->game && row<s->height){
            for(int i=0;i<32;i++){
                int x=s->x+i;
                unsigned k=(s->bits[row][i/4]>>((i%4)*2))&3;
                if(k && (unsigned)x<640)((uint16_t*)dst)[x*3/4]=s->colour[k];
            }
        }
    }
    return 1;
}
// Core 1 owns LCD IRQs. Time row conversion separately from DMA setup.
// Publish the audio IRQ setup through the existing ready handshake.
static atomic_uint scan_us;
extern bool audio_start(void);
static bool audio_ok;
int arc_scan(unsigned y,void *dst){
    static unsigned total;
    unsigned start=time_us_32();
#if PRESTO_USB_LAB
    int result=compose_row(y,dst,boot_frame,menu_frame,desk_frame);
#else
    int result=scan_row(y,dst);
#endif
    total+=time_us_32()-start;
    atomic_store_explicit(&scan_us,total,memory_order_relaxed);
    return result;
}
#include "install_display.inc"
#include "settings_display.inc"
static void panel(void){
    multicore_lockout_victim_init();
    board_display_init(rows);
    board_display_nula_reader(arc_scan);
    atomic_store(&display_request,board_display_switch_nula(true,rgb_rows)?2:3);
    audio_ok=audio_start();
    atomic_store(&ready,1);
#ifdef A3000_HANG_TRAP
    while(!atomic_load(&arm_panel_trap)){
        if(atomic_load_explicit(&display_request,memory_order_relaxed)==TO_FLASH)panel_flash();
        if(board_leds_due())board_leds_update();else tight_loop_contents();
    }
    ht_init_core1();
#endif
    for(;;){
#ifdef A3000_HANG_TRAP
        ht_beat1++;
#endif
        unsigned request=atomic_load_explicit(&display_request,memory_order_relaxed);
        if(request==TO_PACKED || request==TO_RGB)panel_switch(request);
        else if(request==TO_FLASH)panel_flash();
        if(board_leds_due())board_leds_update();else tight_loop_contents();
    }
}

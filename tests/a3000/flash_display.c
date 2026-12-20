// Exercise both halves of the real core handoff with independent host threads.
// Only SDK peripherals and physical flash operations are replaced.
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdatomic.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <time.h>
#include <stdio.h>
#include "mem.h"
#include "controller_store.h"
typedef unsigned uint;
#define MACHINE_A3000 1
#define PICO_OK 0
#define FLASH_SECTOR_SIZE 4096
enum {TIMING_V_DISPLAY=493,TIMING_V_FRONT=589,BOARD_DISPLAY_HEIGHT=480,
      timing_dma=0,lcd_dma=1,lcd_dma2=2,RAM_SIZE=2097152,parallel_sm=1};
static _Thread_local int core;
static _Thread_local bool irq_off;
static atomic_bool running=true;
#define __no_inline_not_in_flash_func(f) f
#define __dsb() atomic_thread_fence(memory_order_seq_cst)
#define __isb() atomic_thread_fence(memory_order_seq_cst)
#define NULA_SCAN_WORDS 241
#define NULA_SCAN_ROWS 8
#define NULA_SOURCE_ROWS 256
#define NULA_FRAME_ROWS (nula_menu?240u:256u)
static uint32_t fb[480][61],timing_table[589*4],nula_scan_pixels[8][241];
static uint16_t arc_logo[55][96];
static const uint16_t *rows[481],*scan_table[481],*const *row_table;
static struct {struct {uintptr_t read_addr;} ch[3];} dma,*dma_hw=&dma;
static struct {uint32_t irq;} pio,*lcd_pio=&pio;
static volatile uint32_t frame_count=UINT32_MAX-3,frame_time_us,last_isr_us;
static unsigned display_offset_us=3200;
static bool display_initialized=true,rgbe_ok=true,nula_rgb565=true,nula_menu;
static int nula_completed;
static const unsigned display_owner_core=1;
static unsigned scenario,menu_saves,other_saves;
static atomic_bool in_service;
static unsigned get_core_num(void){return core;}
static bool __get_current_exception(void){return false;}
static uint32_t time_us_32(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint32_t)((uint64_t)t.tv_sec*1000000+t.tv_nsec/1000);
}
#include "reader.inc"
#include "address.inc"
static int (*nula_reader)(unsigned,void*)=arc_scan;
static bool row_irq,normal_irq;
static void hw_clear_bits(uint32_t *reg,uint bits){assert(irq_off);*reg&=~bits;}
static bool dma_irqn_get_channel_status(int n,int ch){
    assert(n==2&&ch==lcd_dma2&&core==1&&(irq_off||normal_irq));
    return row_irq;
}
static void dma_irqn_acknowledge_channel(int n,int ch){
    assert(n==2&&ch==lcd_dma2&&core==1&&(irq_off||normal_irq));row_irq=false;
}
static void tight_loop_contents(void){
    if(core && !irq_off){
        ++frame_count;
        unsigned line=scenario==1?430:scenario==2?585:scenario==3?493:510;
        dma.ch[0].read_addr=(uintptr_t)&timing_table[line*4];
        dma.ch[2].read_addr=(uintptr_t)&row_table[scenario==4?480:481];
    }
    sched_yield();
}
static uint save_and_disable_interrupts(void){
    assert(!irq_off);irq_off=true;if(core)in_service=true;return 1;
}
static void restore_interrupts(uint v){assert(v==1&&irq_off);if(core)in_service=false;irq_off=false;}
static bool dma_channel_is_busy(int n){assert(n==lcd_dma);return scenario==5;}
static bool pio_sm_is_tx_fifo_empty(void *p,int sm){assert(p==lcd_pio&&sm==parallel_sm);return scenario!=6;}
static bool board_display_switch_nula(bool rgb,const uint16_t *const *table){
    (void)rgb;(void)table;assert(0);return false;
}
#ifdef __APPLE__
#define __attribute__(x)
#endif
#include "presto_flash_display.inc"
#define __not_in_flash_func(f) f
static uint32_t nula_copy_row[NULA_SCAN_WORDS];
static void nula_read_source(unsigned y,uint32_t *out){arc_scan(y,out);out[240]=0;}
#include "refill.inc"
#include "install_display.inc"
#include "settings_display.inc"
static void *owner(void *unused){
    (void)unused;core=1;
    while(atomic_load(&running)){
        if(atomic_load(&display_request)==TO_FLASH)panel_flash();
        else sched_yield();
    }
    return NULL;
}
static uint8_t fake[MEM_FLASH_REGIONS*4096] __attribute__((aligned(4)));
static bool fail,early;
static unsigned writes;
static struct {uint32_t offset,len;const uint8_t *data;} s_w;
static uint32_t s_writes;
static void write_sector(void *unused){
    (void)unused;assert(!core);
    if(!early && display_request!=PANEL_PACKED){
        assert(display_request==FLASH_READY && irq_off && in_service);
        assert(nula_rgb565 && row_table==scan_table);
        if(overlay&&!boot_view)menu_saves++;else other_saves++;
    }
    writes++;
    assert(s_w.offset+4096<=sizeof fake);
    memset(fake+s_w.offset,255,4096);
    if(s_w.len)memcpy(fake+s_w.offset,s_w.data,s_w.len);
}
static bool multicore_lockout_victim_is_initialized(uint n){assert(n==1);return !early;}
static int flash_safe_execute(void (*cb)(void *),void *a,uint t){
    assert(t==1000 && display_request==PANEL_PACKED);if(fail)return 1;
    cb(a);return PICO_OK;
}
bool mem_flash_region(int region,uint32_t *off,uint32_t *size){
    *off=region*4096;*size=4096;return true;
}
const uint8_t *mem_flash_ptr(uint32_t off){return fake+off;}
#include "sector.inc"
static bool write_one(unsigned area){return mem_flash_write_sector(area*4096,"data",4);}
// Compare the full live DMA ring with independently addressed reference
// rows while the flash service owns the panel. Include coalesced DMA events.
static void frames(unsigned mode){
    core=1;irq_off=true;
    overlay=mode==0;boot_view=mode>=3?mode-2:0;game_mode=mode==2;
    nula_menu=arc_latch_menu();
    static uint32_t expected[480][241];
    for(unsigned y=0;y<480;y++){
        unsigned src=nula_menu?y/2:y*256/480;
        arc_scan(src,expected[y]);
        scan_table[y]=(const uint16_t*)nula_scan_pixels[src%8];
    }
    memset(nula_scan_pixels,0xda,sizeof nula_scan_pixels);
    // First 100 frames run entirely under flash service. Then release at
    // every possible scanline, with the normal production IRQ taking over.
    for(unsigned f=0;f<580;f++){
        uint32_t prev=frame_count;
        row_irq=true;pio.irq=2;
        board_display_flash_poll();
        assert(!row_irq&&!pio.irq&&frame_count==prev+1);
        for(unsigned y=0;y<480;y++){
            assert(!memcmp(row_table[y],expected[y],sizeof expected[y]));
            dma.ch[lcd_dma2].read_addr=(uintptr_t)&row_table[y+2];
            row_irq=true;
            if(f>=100 && y==f-100){normal_irq=true;irq_off=false;}
            if((y+f)%4==0 || y==479){
                if(normal_irq)nula_refill_body();else board_display_flash_poll();
            }
        }
        assert(!row_irq && nula_completed==(int)NULA_FRAME_ROWS-1);
        normal_irq=false;irq_off=true;
    }
    irq_off=false;core=0;
}
int main(void){
    row_table=scan_table;
    prepare_palette();
    for(unsigned k=0;k<256;k++)game_lut[k]=(k*587u)&65535;
    for(unsigned y=0;y<256;y++)for(unsigned x=0;x<20;x++)extra_pixels[y][x]=y+x;
    for(unsigned y=0;y<480;y++){
        fb[y][60]=8;
        for(unsigned x=0;x<60;x++)fb[y][x]=(0x11223344u+y*137u+x*941u)&0x77777777u;
        rgb_rows[y]=(uint16_t*)fb[y*256/480];
    }
    for(unsigned i=0;i<5;i++)frames(i);
    static uint32_t original[480][61];
    memcpy(original,fb,sizeof fb);
    memset(fake,255,sizeof fake);
    early=true;assert(write_one(MEM_FLASH_SYSTEM));early=false;
    display_request=PANEL_RGB;
    assert(!write_one(MEM_FLASH_WIFI)&&writes==1&&display_request==PANEL_RGB);
    pthread_t th;assert(!pthread_create(&th,NULL,owner,NULL));
    for(scenario=1;scenario<=6;scenario++){
        bool ok=write_one(MEM_FLASH_WIFI);
        assert(ok==(scenario==3)&&!in_service&&display_request==PANEL_RGB);
    }
    scenario=0;
    assert(writes==2);
    for(unsigned i=0;i<2000;i++){
        overlay=i&1;boot_view=i%7==0;scenario=(i%13==0)?5:0;
        assert(write_one(i%MEM_FLASH_REGIONS)==!scenario);
        assert(display_request==PANEL_RGB&&nula_rgb565&&!in_service&&row_table==scan_table);
    }
    scenario=0;assert(menu_saves+other_saves==2001-154);
    assert(!memcmp(original,fb,sizeof fb));
    fail=false;boot_view=0;overlay=1;
    controller_store_init();
    uint8_t p[5]={0,27,0,40,0},q[5],addr[6]={1},key[16]={4},map[KEYBOARD_MAP_BYTES]={7};
    int32_t cfg[19]={2,0,0,15};
    controller_store_set_preferences(4,p);assert(controller_store_flush());
    unsigned before=writes;
    controller_store_set_preferences(4,p);assert(controller_store_flush()&&writes==before);
    controller_store_set_bond(addr,key,4);assert(controller_store_flush());
    keyboard_store_set_bond(addr,key,3);assert(controller_store_flush());
    controller_store_set_config(4,cfg);assert(controller_store_flush());
    keyboard_store_set_map(4,map);assert(controller_store_flush());
    assert(writes==before+4);
    p[0]=1;controller_store_set_preferences(4,p);overlay=0;
    scenario=5;assert(!controller_store_flush()&&controller_store_pending()&&!in_service);
    scenario=0;assert(controller_store_flush());controller_store_init();
    assert(controller_store_get_preferences(4,q)&&!memcmp(p,q,5));
    atomic_store(&running,false);pthread_join(th,NULL);
    display_request=PANEL_PACKED;overlay=1;row_table=rows;nula_rgb565=false;
    fail=true;assert(!write_one(MEM_FLASH_SYSTEM));fail=false;
    assert(write_one(MEM_FLASH_SYSTEM)&&display_request==PANEL_PACKED);
    printf("PASS 2900 frames / 1392000 LCD rows, %u menu and %u other RGB writes, deadline failures, installer, deduplication and reload.\n",menu_saves,other_saves);
}

#include "pointer.inc"
#include "boot_banner.h"
#include <stdlib.h>

void arc_gesture(unsigned n,unsigned x,unsigned y,bool tap){
    if(fingers||tap)gesture(n,x,y*256/480,time_us_32());
}

// The overlay borrows the last 16 guest rows while the ARM is paused.
// Preserve them in the common status reservation below the staging image.
void arc_present(const uint32_t *pixels){
    uint8_t *save=board_psram()+board_psram_size()-BOARD_STATUS_BYTES;
    machine.learning=machine.poll_phase=0;
    if(pixels){
        if(!osd_open)memcpy(save,fb[240],16*sizeof fb[0]);
        memcpy(fb[240],pixels,240*sizeof fb[0]);
    }else if(osd_open){
        memcpy(fb[240],save,16*sizeof fb[0]);
    }
    fingers=0;
    osd_open=pixels!=NULL;
    atomic_store(&overlay,osd_open);
}
bool board_sd_load_disc(const char *name,bool start_title){
    (void)start_title;
    return insert_sd(name);
}
void audio_get(bool *on,unsigned *level){*on=!muted;*level=volume;}
void api_touch_keys(const char *s){
    if(!strcmp(s,"b")){if(sd_persist_sync())net_restart(false);return;}
    // The IOC queue spaces matrix transitions by emulated time.
    while(*s){
        bool down=*s++=='d';
        char *end;
        unsigned long code=strtoul(s,&end,16);
        if(end==s||code>103)return;
        panel_key(code,down);
        s=end;
        while(*s==' ')s++;
    }
}

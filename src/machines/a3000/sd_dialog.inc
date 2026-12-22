// SPDX-License-Identifier: GPL-3.0-only
// The UI runs on core zero at the existing 5 ms service tick. UI coordinates
// are physical pixels. Never feed an acknowledgement through to RISC OS.
#include "sd_prompt.inc"
static bool sd_modal_active;
static inline void sd_draw(unsigned state,unsigned selected){
#ifdef A3000_PILOTLOG
    if(sd_request_setup())state|=SD_PROMPT_SETUP;
#endif
    sd_prompt_show(state,selected);
}
static bool __attribute__((noinline,section(".flashdata.sd_dialog")))
sd_prompt_frame(void){
    static uint8_t selected,contact,focus;
    static bool armed,touching,checking;
    static uint32_t check_at;
    enum sd_prompt_state state=sd_request_state();
    if(state==SD_PROMPT_IDLE && !sd_modal_active)return false;
    menu_edge=false;
    if(!sd_modal_active){
        controller_menu_capture(true);
        sd_modal_active=true;
        selected=SD_PROMPT_OKAY;
        focus=contact=SD_PROMPT_NONE;
        armed=touching=checking=false;
        sd_draw(state,focus);
        return true;
    }
    if(state==SD_PROMPT_IDLE)goto close;
    if(checking){
        // Publish the busy screen before synchronous FatFs I/O starts.
        if((int32_t)(time_us_32()-check_at)<0)return true;
        checking=false;
        if(sd_request_retry())goto close;
        armed=false;focus=SD_PROMPT_NONE;
        sd_draw(sd_request_state(),focus);
        return true;
    }
    unsigned x=0,y=0,pad=0,keys=0;
    unsigned n=board_touch(&x,&y);
    bool fire=false,enter=false;
    controller_menu_state(&pad,&fire);
    controller_keyboard_menu_state(&keys,&enter);
    unsigned dirs=keys|pad;
    if(!armed){
        if(!n&&!fire&&!enter&&!dirs)armed=true;
        return true;
    }
    unsigned next=focus,action=SD_PROMPT_NONE;
    if(n){
        unsigned hit=n==1?sd_prompt_hit(x,y):SD_PROMPT_NONE;
        if(!touching)contact=hit;
        if(hit!=contact || n!=1)contact=SD_PROMPT_NONE;
        touching=true;
        next=contact;
    }else if(touching){
        // FT6236 lift coordinates are undefined. Keep the last valid hit.
        action=contact;
        touching=false;
        next=contact=SD_PROMPT_NONE;
        armed=false;
    }else{
        if(dirs&5u)next=selected=SD_PROMPT_OKAY;
        else if(dirs&10u)next=selected=SD_PROMPT_CANCEL;
        if(fire||enter)action=selected;
    }
    if(action==SD_PROMPT_OKAY){
        sd_draw(SD_PROMPT_CHECKING,SD_PROMPT_NONE);
        checking=true;check_at=time_us_32()+25000;
    }else if(action==SD_PROMPT_CANCEL){
        sd_request_cancel();
        goto close;
    }else if(next!=focus){
        focus=next;
        sd_draw(state,focus);
    }
    return true;
close:
    controller_menu_capture(false);
    arc_present(NULL);
    sd_modal_active=false;
    return true;
}

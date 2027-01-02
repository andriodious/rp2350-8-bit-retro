#include "role_boot.h"
static bool link_picker, link_failed;
static unsigned link_choice;

static void link_menu_open(void) {
    link_picker = true;
    link_failed = false;
    link_choice = 0;
}
static void link_menu_draw(uint32_t *fb) {
    centred_text(fb,12,"ELITE LINK",true);
    centred_text(fb,41,"CHOOSE A DIFFERENT COMMANDER ON EACH",false);
    centred_text(fb,55,"PRESTO ON THE SAME WI-FI NETWORK",false);
    ui_button(fb,12,76,222,34,"COMMANDER A",link_choice==21?3:0);
    ui_button(fb,246,76,222,34,"COMMANDER B",link_choice==239?3:0);
    centred_text(fb,128,link_failed?"SAVE INCOMPLETE - RESTART CANCELLED":"RESTART ENDS THIS A3000 SESSION",false);
    centred_text(fb,145,"LINK READS THE SD CARD WITHOUT SAVING",false);
    ui_button(fb,12,177,222,38,"CANCEL",0);
    if(link_choice)
        ui_button(fb,246,177,222,38,link_choice==21?"START AS A":"START AS B",4);
}
static void link_menu_input(bool back, bool tap, unsigned x, unsigned y) {
    if(back) { link_picker=false; return; }
    if(!tap || x<12 || x>=468 || (x>=234 && x<246)) return;
    if(y>=76 && y<110) {
        link_choice=x<234?21:239;
        link_failed=false;
    } else if(y>=177 && y<215) {
        if(x<234) { link_picker=false; return; }
        if(!link_choice) return;
        // Use the same synchronous save and Bluetooth shutdown as normal reboot.
        // If the save gate refuses to restart, revoke the request immediately.
        watchdog_hw->scratch[0]=link_choice==21?LINK_BOOT_A:LINK_BOOT_B;
        net_restart(false);
        watchdog_hw->scratch[0]=0;
        link_failed=true;
    }
}

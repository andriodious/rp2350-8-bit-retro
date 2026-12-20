// Only core 0 writes settings. Plugin uploads already use autonomous packed
// scanout and the SDK lockout. For RGB, core 1 instead acknowledges from a
// dedicated SRAM loop with interrupts masked and drains the LCD events itself.
enum { TO_FLASH=8, FLASH_READY=9, FROM_FLASH=10 };
static void __no_inline_not_in_flash_func(flash_serve)(void){
    __dsb();
    __isb();
    atomic_store(&display_request,FLASH_READY);
    while(atomic_load(&display_request)==FLASH_READY)board_display_flash_poll();
}
static void __attribute__((noinline,section(".flashdata.panel_flash")))
panel_flash(void){
    unsigned expected=TO_FLASH,irq;
    if(!atomic_compare_exchange_strong(&display_request,&expected,SWITCHING))return;
    if(board_display_flash_begin(&irq)){
        flash_serve();
        restore_interrupts(irq);
    }
    atomic_store(&display_request,PANEL_RGB);
}

bool __attribute__((section(".flashdata.arc_flash_begin"))) arc_flash_begin(bool *servicing){
    *servicing=false;
    if(get_core_num()!=0 || __get_current_exception())return false;
    unsigned mode=atomic_load(&display_request);
    if(!mode || mode==PANEL_PACKED)return true;
    if(mode!=PANEL_RGB)return false;
    atomic_store(&display_request,TO_FLASH);
    unsigned start=time_us_32();
    while(atomic_load(&display_request)==TO_FLASH){
        if(time_us_32()-start>=100000u){
            unsigned expected=TO_FLASH;
            if(atomic_compare_exchange_strong(&display_request,&expected,PANEL_RGB))return false;
        }
        tight_loop_contents();
    }
    // A claimed request has its own bounded wait for a safe frame boundary.
    while(atomic_load(&display_request)==SWITCHING)tight_loop_contents();
    *servicing=atomic_load(&display_request)==FLASH_READY;
    return *servicing;
}
void __attribute__((section(".flashdata.arc_flash_end"))) arc_flash_end(void){
    if(atomic_load(&display_request)!=FLASH_READY)return;
    atomic_store(&display_request,FROM_FLASH);
    // Resume the normal RGB handlers before the producer can update the frame.
    while(atomic_load(&display_request)!=PANEL_RGB)tight_loop_contents();
}

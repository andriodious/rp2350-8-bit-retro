// The normal RGB565 path needs core 1 to refill eight scan lines. Flash
// programming parks it. Use the hardware packed-pixel path instead, with
// every row resident in the paused menu overlay for the entire transaction.
// Reuse the startup row table, which RGB scanout no longer references.
enum { PANEL_RGB=2, PANEL_PACKED=4, TO_PACKED=5, TO_RGB=6, SWITCHING=7 };
static void packed_rows(void){
    for(unsigned i=0;i<480;i++)rows[i]=(const uint16_t*)fb[240+i/2];
    rows[480]=NULL;
}
static void __attribute__((noinline,section(".flashdata.install_switch")))
panel_switch(unsigned request){
    bool rgb=request==TO_RGB;
    if(!atomic_compare_exchange_strong(&display_request,&request,SWITCHING))return;
    if(!rgb)packed_rows();
    // Only the display owner can stop and re-arm the PIO/DMA graph.
    bool ok=board_display_switch_nula(rgb,rgb?rgb_rows:rows);
    bool now_rgb=ok?rgb:!rgb;
    atomic_store(&display_request,now_rgb?PANEL_RGB:PANEL_PACKED);
}
static bool __attribute__((noinline,section(".flashdata.install_request")))
install_display(bool packed){
    unsigned target=packed?PANEL_PACKED:PANEL_RGB;
    if(atomic_load(&display_request)==target)return true;
    unsigned request=packed?TO_PACKED:TO_RGB;
    atomic_store(&display_request,request);
    // Cancel only unclaimed requests. Once the owner starts, never reuse
    // either buffer until the driver has retired the old DMA descriptors.
    unsigned start=time_us_32();
    while(atomic_load(&display_request)==request){
        if(time_us_32()-start>100000u){
            unsigned expected=request;
            atomic_compare_exchange_strong(&display_request,&expected,packed?PANEL_RGB:PANEL_PACKED);
            break;
        }
        tight_loop_contents();
    }
    while(atomic_load(&display_request)==SWITCHING)tight_loop_contents();
    return atomic_load(&display_request)==target;
}

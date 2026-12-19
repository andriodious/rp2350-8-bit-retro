// Same packed panel colours and bar geometry as the Master. Render on
// core 0 only. Neither scanout nor the flash IRQ path reads plugin XIP.
static bool installing;
typedef uint32_t PanelRow[BOARD_DISPLAY_ROW_WORDS];
static void __attribute__((noinline,section(".flashdata.plugin_bar")))
plugin_bar(PanelRow *pixels,const char *what,unsigned progress){
    char label[42];
    snprintf(label,sizeof label,"%.32s %3u%%",what,progress/10);
    for(unsigned y=208;y<240;y++)memset(pixels[y],0,240);
    // An even x keeps each doubled glyph pixel inside its packed word.
    panel_text(pixels,240-6*strlen(label),212,label,7);
    unsigned fill=460*progress/1000;
    for(unsigned y=228;y<235;y++){
        unsigned char *row=(unsigned char*)pixels[y];
        memset(row+4,0x11,232);
        if(y>=230 && y<233){
            memset(row+5,0x33,fill/2);
            if(fill&1)row[5+fill/2]=0x13;
        }
    }
}
void __attribute__((section(".flashdata.install_screen")))
machine_install_screen(const char *what,int progress){
    if(progress<0){
        if(installing){
            // Retire all DMA references before restoring the guest rows.
            if(!install_display(false))return;
            arc_present(NULL);
        }
        installing=false;
        return;
    }
    if(!installing){
        if(!live || osd_open)return;
        // Reuse the status overlay and its save/restore of guest rows.
        PanelRow *blank=(PanelRow*)(board_psram()+board_psram_size()-BOARD_STATUS_BYTES)+240;
        memset(blank,0,240*sizeof *blank);
        for(unsigned y=0;y<240;y++)blank[y][60]=BOARD_DISPLAY_ROW_END;
        panel_text(blank,120,90,"INSTALLING A PROGRAM",7);
        arc_present((const uint32_t*)blank);
        installing=true;
    }
    plugin_bar(fb+240,what,progress);
    if(progress==0 && !install_display(true)){
        arc_present(NULL);
        installing=false;
    }
}
static bool __attribute__((noinline,section(".flashdata.plugin_picture")))
plugin_picture(void){
    const struct machine_boot_image *im=app_boot_image();
    if(!im || !im->px || im->w!=480 || im->h!=256)return false;
    // Master reserves rows 208 onward for status. Preserve each DMA marker.
    for(unsigned y=0;y<208;y++){
        uint8_t *dst=(uint8_t*)fb[y];
        for(unsigned x=0;x<240;x++)dst[x]=im->px[y*240+x]&0x77;
    }
    for(unsigned y=208;y<240;y++)memset(fb[y],0,240);
    atomic_store(&boot_view,2);
    return true;
}
bool arc_install_ready(void){return installing;}

// Clear the splash without touching the DMA terminators or cached owl.
static void __attribute__((noinline,section(".flashdata.info_screen")))
info_screen(void){
    for(unsigned y=0;y<240;y++)memset(fb[y],0,240);
    boot_header();
    atomic_store(&boot_view,1);
}
void __attribute__((section(".flashdata.media_progress")))
arc_media_progress(bool disc,unsigned done,unsigned total){
    if(atomic_load(&boot_view)!=1 || !total)return;
    service();
    boot_connections();
    unsigned progress=disc?700+300*done/total:650*done/total;
    boot_gauge(progress,1000);
    char label[36];
    snprintf(label,sizeof label,"%s %3u%%",disc?"DISC IMAGE":"RISC OS ROM",100*done/total);
    line(99,label,7);
    line(216,disc?"LOADING DISC IMAGE":"LOADING RISC OS ROM",7);
}

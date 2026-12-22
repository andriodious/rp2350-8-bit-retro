// The ROM loader reports missing files, short reads and wrong lengths as zero.
// Keep the USB diagnostic code while giving the same recovery steps on screen.
static bool boot_rom_matches(unsigned size,unsigned crc){
    return size==ROM_SIZE && crc==0x54c0c963u;
}
static bool boot_rom_valid(unsigned size,unsigned crc){
    if(boot_rom_matches(size,crc))return true;
    if(size==ROM_SIZE)sd_result=203;
    line(202,"PLEASE INSTALL 3.11",4);
    line(216,"RISCOS.ROM ON SD CARD",4);
    return false;
}

// FatFs resolves the preferred filename case-insensitively. The SD browser
// filters hidden entries and sizes. insert_sd validates the E-format header.
static void boot_floppy(void){
#ifdef A3000_PILOTLOG
    for(;;){
        if(insert_media("ELITE.ADF",true))return;
#ifdef A3000_SD_PROMPT
        if(!sd_request_setup()){
            if(sd_setup_approved())return;
            break;
        }
        if(!sd_boot_dialog())return; // Cancel boots to the desktop with no disc.
#else
        break;
#endif
    }
#else
    if(insert_sd("ELITE.ADF"))return;
#endif
    void *dir=board_sd_discs_begin();
    if(!dir)return;
    char name[76];
    uint32_t size;
    while(board_sd_discs_next(dir,name,sizeof name,&size)){
        if(strcasecmp(name,"ELITE.ADF") && insert_sd(name))break;
    }
    board_sd_discs_end(dir);
}

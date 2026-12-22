// Called synchronously by the core 0 HTTP handler. api_buffer() is the
// aligned SRAM scratch buffer, never a live connection's reply storage.
#include "api/api.h"
#ifdef A3000_SD_PROMPT
#include "sd_persist.h"
#include <drive.h>
#endif
extern bool arc_install_ready(void);
static uint8_t *const stage = (uint8_t *)APP_ARC_STAGE;
bool app_install_begin(uint32_t size,char *why,uint32_t cap) {
#ifdef A3000_SD_PROMPT
    if(sd_persist_pending() || drive_saving()){
        snprintf(why,cap,"Finish the pending disc save before installing.");
        return false;
    }
#endif
    if (s_in.busy || s_builtin || size < sizeof(struct app_header) || size > APP_SLOT_SIZE) {
        snprintf(why,cap,"slot busy, built in, or invalid image length");
        return false;
    }
    s_in.busy=true;
    s_in.size=size;
    s_in.got=0;
    machine_install_screen("RECEIVING PLUGIN",0);
    if(!arc_install_ready()){
        s_in.busy=false;
        snprintf(why,cap,"Display busy. Close the menu and retry from the desktop.");
        return false;
    }
    return true;
}
bool app_install_data(const uint8_t *p,uint32_t n) {
    if (!s_in.busy || n > s_in.size-s_in.got) return false;
    memcpy(stage+s_in.got,p,n);
    // Reserve the final 40% for checking and committing the staged image.
    unsigned before=s_in.got;
    s_in.got+=n;
    if(before/FLASH_SECTOR_SIZE!=s_in.got/FLASH_SECTOR_SIZE || s_in.got==s_in.size){
        const struct app_header *header=(const struct app_header *)stage;
        char label[36]="RECEIVING PLUGIN";
        if(s_in.got>=sizeof *header && header->magic==APP_MAGIC)
            snprintf(label,sizeof label,"RECEIVING %.16s",header->name);
        machine_install_screen(label,600u*s_in.got/s_in.size);
    }
    return true;
}
void app_install_abort(const char *why) {
    (void)why;
    if(s_in.busy)machine_install_screen(NULL,-1);
    s_in.busy=false;
}
bool app_install_end(char *why,uint32_t cap) {
    const struct app_header *h=(const struct app_header *)stage;
    const char *no=NULL;
    size_t capacity;
    char *buf=api_buffer(&capacity);
    if(s_in.busy && s_in.got==s_in.size)machine_install_screen("CHECKING PLUGIN",600);
    if (!s_in.busy || s_in.got!=s_in.size) no="short upload";
    else if (h->magic!=APP_MAGIC || h->api_version!=APP_API_VERSION ||
             h->image_size!=s_in.size) no="bad plugin header or API";
    else if (h->machine==APP_ACORN_TRIO) {
        const unsigned models[]={MACHINE_MODEL_MASTER_128,MACHINE_MODEL_BBC_B,MACHINE_MODEL_A3000};
        for (unsigned i=0;i<3;i++){
            const struct app_header *child=select_image(h,stage,models[i]);
            if (!child || image_crc((const uint8_t *)child,child->image_size)!=child->crc) {
                no="invalid Acorn plugin package";break;
            }
        }
    } else no=arc_layout_at(h,0);
    if (!no && image_crc(stage,s_in.size)!=h->crc) no="plugin CRC mismatch";
    if (capacity<FLASH_SECTOR_SIZE) no="missing sector buffer";
    s_in.busy=false;
    if (no) { machine_install_screen(NULL,-1); snprintf(why,cap,"%s",no); return false; }

    // Header last. A failed write cannot make a partial image executable.
    machine_install_screen("WRITING FLASH",620);
    stop_app("stopped");
    if (!mem_flash_write_sector(APP_SLOT_OFFSET,NULL,0)) goto failed;
    for (uint32_t at=FLASH_SECTOR_SIZE;;at+=FLASH_SECTOR_SIZE) {
        if (at>=s_in.size) at=0;
        uint32_t n=s_in.size-at;
        if (n>FLASH_SECTOR_SIZE) n=FLASH_SECTOR_SIZE;
        memcpy(buf,stage+at,n);
        if (!mem_flash_write_sector(APP_SLOT_OFFSET+at,buf,n)) goto failed;
        if (!at) break;
        unsigned written=at+n-FLASH_SECTOR_SIZE;
        machine_install_screen("WRITING FLASH",620+360u*written/s_in.size);
    }
    machine_install_screen("VERIFYING FLASH",980);
    if (image_crc(mem_flash_ptr(APP_SLOT_OFFSET),s_in.size)!=h->crc) goto failed;
    if (system_app_off()) system_set_app_off(0);
    machine_install_screen("RESTARTING",1000);
    strcpy(s_state,"installed");
    s_why[0]=0;
    return true;
failed:
    machine_install_screen(NULL,-1);
    snprintf(why,cap,"plugin flash write or verification failed");
    refuse("refused","%s",why);
    return false;
}

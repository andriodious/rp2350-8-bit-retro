static bool adf_name(const char *s){
    size_t n=strlen(s);
    return n>4 && n<76 && s[0]!='.' && !strpbrk(s,"/:\\") && !strcasecmp(s+n-4,".adf");
}
char mounted[76];
#include "adf_persist.inc"
void *board_sd_discs_begin(void){
    DIR *dir=calloc(1,sizeof *dir);
    if(dir && f_opendir(dir,"/")==FR_OK)return dir;
    free(dir);return NULL;
}
void board_sd_discs_end(void *dir){
    if(dir){f_closedir(dir);free(dir);}
}
bool board_sd_discs_next(void *dir,char *name,uint32_t len,uint32_t *size){
    FILINFO info;
    while(dir && f_readdir(dir,&info)==FR_OK && info.fname[0]){
        size_t len_name=strlen(info.fname);
        if(len_name>11&&!strcasecmp(info.fname+len_name-11,".presto-bak")){
            info.fname[len_name-11]=0;
            FILINFO orig;
            if(f_stat(info.fname,&orig)!=FR_NO_FILE)continue;
        }
        if(info.fattrib&(AM_DIR|AM_HID|AM_SYS) || !adf_name(info.fname) ||
           info.fsize!=819200 || strlen(info.fname)>=len)continue;
        strcpy(name,info.fname);*size=info.fsize;return true;
    }
    return false;
}
// Only publish a complete, validated image. The other bank remains readable on failure.
bool replace_adf(const char *name,void (*poll)(void)){
    static unsigned bank;
    FILINFO info;
    static Image img;
    if(!adf_name(name)||!sd_persist_sync()||!recover_adf(name,&info)||!image_open(&img,name,true))return false;
    busy=true;
    uint8_t *dst=board_psram()+0x400000+(bank<<20);
    for(unsigned i=0;i<800;i++){
        if(!image_read(&img,i,block,sizeof block)){image_close(&img);busy=false;return false;}
        memcpy(dst+i*1024,block,sizeof block);
        if(!((i+1)%32))arc_media_progress(true,i+1,800);
        if(!(i&7))poll();
    }
    image_close(&img);
    busy=false;
    if(!(info.fattrib&AM_RDO)?!mount_floppy_rw(dst):!mount_floppy(dst))return false;
    bank^=1;
    attach_adf(name);
    return true;
}

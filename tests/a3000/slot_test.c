// SPDX-License-Identifier: GPL-3.0-only
// Native mock with the ARM wire header and the lab's actual installer.
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "wire.h"
_Static_assert(sizeof(struct app_header)==152,"wire layout");
#define FLASH_SECTOR_SIZE 4096
static _Alignas(4) uint8_t staging[APP_SLOT_SIZE],flash[APP_SLOT_SIZE],image[APP_SLOT_SIZE];
#undef APP_ARC_STAGE
#define APP_ARC_STAGE staging
#undef APP_ARC_RAM_BASE
#define APP_ARC_RAM_BASE 0x11740000u
static struct {bool busy;unsigned size,got;} s_in;
static bool s_builtin;
static char s_state[24],s_why[128],why[128],scratch[4096];
static unsigned writes,fail,stops;
static bool corrupt;
char *api_buffer(size_t *n){*n=sizeof scratch;return scratch;}
static void stop_app(const char *s){stops++;}
static void refuse(const char *s,const char *fmt,...){}
static bool system_app_off(void){return false;}
static void system_set_app_off(int n){assert(0);}
static uint8_t *mem_flash_ptr(unsigned off){assert(off==APP_SLOT_OFFSET);return flash;}
static bool mem_flash_write_sector(unsigned off,const void *data,unsigned n){
    unsigned at=off-APP_SLOT_OFFSET;
    assert(at<=APP_SLOT_SIZE-4096&&!(at%4096)&&n<=4096);
    assert(!n||data==scratch);
    if(++writes==fail)return false;
    memset(flash+at,255,4096);
    if(n)memcpy(flash+at,data,n);
    if(corrupt && n && !at)flash[200]^=1;
    return true;
}
#include "helpers.inc"
#include "selector.inc"
static bool available;
bool arc_install_ready(void){return available;}
static int gauge=-1;
static void machine_install_screen(const char *what,int progress){
    if(progress<0){assert(!what);gauge=-1;return;}
    if(!progress && gauge==1000)gauge=-1;
    assert(what && progress>=gauge && progress<=1000);
    if(progress==1000)assert(!memcmp(flash,staging,s_in.size));
    gauge=progress;
}
#include "arc_install.inc"
static bool upload(unsigned n){
    assert(app_install_begin(n,why,sizeof why));
    for(unsigned i=0;i<n;i+=137)assert(app_install_data(image+i,n-i>137?137:n-i));
    bool ok=app_install_end(why,sizeof why);
    assert(gauge==(ok?1000:-1));return ok;
}
int main(int argc,char **argv){
    assert(argc==3);
    FILE *f=fopen(argv[1],"rb");assert(f);
    unsigned n=fread(image,1,sizeof image,f);fclose(f);
    struct app_header *h=(void*)image;
    assert(n==h->image_size&&image_crc(image,n)==h->crc&&!arc_layout_at(h,0));
    memset(flash,0x55,sizeof flash);
    assert(!app_install_begin(n,why,sizeof why)&&!s_in.busy&&!writes);
    available=true;
    assert(!app_install_begin(APP_SLOT_SIZE+1,why,sizeof why));
    assert(app_install_begin(n,why,sizeof why)&&app_install_data(image,88));
    assert(!app_install_begin(n,why,sizeof why));assert(gauge==0);
    app_install_abort("disconnect");assert(gauge==-1);
    assert(!app_install_data(image,1));
    assert(app_install_begin(n,why,sizeof why)&&app_install_data(image,n-1));
    assert(!app_install_data(image,2)&&!app_install_end(why,sizeof why));
    image[200]^=1;assert(!upload(n));image[200]^=1;
    struct app_header good=*h;
#define BAD(field,value) do{h->field=(value);h->crc=image_crc(image,n);assert(!upload(n));*h=good;}while(0)
    BAD(machine,MACHINE_MODEL_MASTER_128);BAD(api_version,1);BAD(magic,0);
    BAD(header_size,151);BAD(disc_size,1);BAD(stack_size,3073);BAD(bss_size,262145);
    BAD(ram_base,0);BAD(data_size,0xffffffff);BAD(frame,APP_SLOT_XIP+152);
    BAD(init,APP_SLOT_XIP+1);BAD(command,APP_SLOT_XIP+n+1);
    assert(!writes&&!stops&&flash[0]==0x55);
    assert(upload(n)&&!memcmp(flash,image,n));
    n=9000;h->image_size=n;h->crc=image_crc(image,n);
    for(fail=1;fail<=4;fail++){
        writes=0;assert(!upload(n));
        if(fail==1)assert(!memcmp(flash,&good,sizeof good));
        else assert(flash[0]==255);
    }
    fail=0;corrupt=true;assert(!upload(n)&&strstr(why,"verification"));
    corrupt=false;assert(upload(n)&&!memcmp(flash,image,n));
    puts("Slot validation, interrupted uploads, sector failures, verification and retry passed");
    f=fopen(argv[2],"rb");assert(f);
    n=fread(image,1,sizeof image,f);fclose(f);
    assert(h->machine==APP_ACORN_TRIO&&h->image_size==n);
    assert(upload(n)&&!memcmp(image,flash,n));
    const unsigned models[]={3,1,5},offsets[]={4096,421888,0xb7000};
    unsigned before=writes;
    for(unsigned j=0;j<3;j++){
        const struct app_header *child=select_image(h,image,models[j]);
        assert(child && child->machine==models[j] && (const uint8_t*)child==image+offsets[j]);
        unsigned at=offsets[j]+200;
        image[at]^=1;h->crc=image_crc(image,n);
        assert(!upload(n)&&before==writes);
        image[at]^=1;h->crc=image_crc(image,n);
    }
    struct app_header *arc=(void*)(image+offsets[2]);
    uint32_t hook=arc->boot_image;
    arc->boot_image=APP_SLOT_XIP+4097;
    arc->crc=image_crc((uint8_t*)arc,arc->image_size);
    h->crc=image_crc(image,n);
    assert(!upload(n)&&writes==before);
    arc->boot_image=hook;
    arc->init=APP_SLOT_XIP+4097;
    arc->crc=image_crc((uint8_t*)arc,arc->image_size);
    h->crc=image_crc(image,n);
    assert(!upload(n)&&writes==before);
    puts("All three child selections, per-child CRC and cross-child pointer rejection passed");
}

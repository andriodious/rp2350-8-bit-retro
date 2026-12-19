#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "bus.h"

static unsigned sd_result,lines,attempts,closed,index_next;
static const char *entries[]={"elite.adf","bad.adf","StarFighter3000.adf","next.adf",NULL};
static const char *valid,*mounted;
static bool no_dir;
static void line(unsigned y,const char *s,unsigned ink){
    assert(ink==4 && strlen(s)<=37);
    assert(y==(lines%2?216:202));
    assert(!strcmp(s,lines%2?"RISCOS.ROM ON SD CARD":"PLEASE INSTALL 3.11"));
    lines++;
}
static bool insert_sd(const char *name){
    attempts++;
    if(!valid || strcasecmp(valid,name))return false;
    mounted=valid;
    return true;
}
static void *board_sd_discs_begin(void){index_next=0;return no_dir?NULL:entries;}
static bool board_sd_discs_next(void *dir,char *name,uint32_t len,uint32_t *size){
    assert(dir==entries);
    if(!entries[index_next])return false;
    *size=819200;
    assert(strlen(entries[index_next])<len);
    strcpy(name,entries[index_next++]);
    return true;
}
static void board_sd_discs_end(void *dir){assert(dir==entries);closed++;}
#include "boot_media.inc"
int main(void){
    sd_result=104;
    assert(!boot_rom_valid(0,0) && sd_result==104);
    sd_result=201;
    assert(!boot_rom_valid(0,0) && sd_result==201);
    assert(!boot_rom_valid(ROM_SIZE,0) && sd_result==203);
    assert(boot_rom_valid(ROM_SIZE,0x54c0c963u) && lines==6);
    valid=entries[0];boot_floppy();
    assert(mounted==valid && attempts==1 && !closed);
    entries[0]="bad-header.adf";
    valid=entries[2];mounted=NULL;attempts=0;boot_floppy();
    assert(mounted==valid && attempts==4 && closed==1 && index_next==3);
    entries[0]="elite.adf";valid=NULL;mounted=NULL;attempts=0;boot_floppy();
    assert(!mounted && attempts==4 && closed==2);
    entries[0]=NULL;attempts=0;boot_floppy();
    assert(!mounted && attempts==1 && closed==3);
    no_dir=true;boot_floppy();assert(!mounted && closed==3);
    puts("ROM recovery text, Elite priority, ADF fallback and empty drive passed");
}

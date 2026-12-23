// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bus.h"
#include "drive.h"
#include "card.inc"

static Arm cpu;
static Bus machine;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4];
extern int drive_call(Arm *);
static unsigned op(unsigned fn,unsigned offset,unsigned addr,unsigned size){
    cpu.r[15]=0x038e628c;cpu.r[1]=fn;cpu.r[2]=offset;cpu.r[3]=addr;cpu.r[4]=size;
    assert(drive_call(&cpu));
    if(!cpu.r[0])assert(cpu.r[2]==offset+size&&!cpu.r[4]);
    return cpu.r[0];
}
static void status_check(const char *field){
    char json[256];sd_persist_json(json,sizeof json);assert(strstr(json,field));
}
int main(void){
    static uint8_t original[ADF_BYTES],prev[ADF_BYTES];
    memcpy(original+4,"\x0a\x05\x02\x02",4);
    memcpy(original+20,"\x00\x80\x0c\x00",4);
    reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);machine.live=1;machine.overlay=0;
    machine.shift=12;machine.map[1]=1;machine.map[2]=2;
    open_card(original);
    status_check("\"enabled\":true");
    uint8_t *data=(uint8_t*)ram;
    memcpy(data+8191,"Pilot",5);
    assert(op(2,ADF_BYTES-4,8191,5));
    assert(op(2,200,0x1ffffff,5));
    ram[1024]=8191;ram[1025]=2;ram[1026]=0x1ffffff;ram[1027]=3;
    assert(op(0x62,200,4096,5)&&!drive_writes&&!memcmp(original,disc,ADF_BYTES));
    ram[1026]=8193;
    assert(!op(0x62,200,4096,5)&&!memcmp(disc+200,"Pilot",5));
    assert(!op(1,200,4201,5)&&!memcmp(data+4201,"Pilot",5));
    sd_persist_frame();now_us=999999;sd_persist_frame();assert(!commits);
    assert(!radio_calls);fail_write=400;now_us++;sd_persist_frame();
    assert(radio_calls && !periodic_save);radio_calls=0;status_check("\"pending\":true");status_check("ADF save failed");
    assert(file_matches("Elite.adf",original,0));
    fail_write=1;assert(!replace_adf("Elite.adf",poll_card));
    now_us+=4999999;sd_persist_frame();assert(!commits);
    now_us++;sd_persist_frame();assert(commits==1);assert(radio_calls>=2400 && !periodic_save);printf("Automatic checkpoint poll points %u\n",radio_calls);radio_calls=0;
    assert(file_matches("Elite.adf",disc,0)&&file_matches("Elite.adf.presto-bak",original,0));
    memcpy(prev,disc,ADF_BYTES);
    assert(!op(2,501,8191,5));
    corrupt_write=211;
    assert(!sd_persist_sync()&&file_matches("Elite.adf",prev,0));
    for(int i=1;i<=2;i++){
        fail_rename=i;assert(!sd_persist_sync()&&file_matches("Elite.adf",prev,0));
    }
    assert(sd_persist_sync()&&file_matches("Elite.adf.presto-bak",prev,0));
    status_check("\"pending\":false");status_check("\"commits\":2");
    assert(f_unlink("Elite.adf")==FR_OK);
    void *dir=board_sd_discs_begin();char name[76];uint32_t size;
    assert(board_sd_discs_next(dir,name,sizeof name,&size)&&!strcmp(name,"Elite.adf"));
    assert(!board_sd_discs_next(dir,name,sizeof name,&size));board_sd_discs_end(dir);
    assert(replace_adf("Elite.adf",poll_card)&&!memcmp(prev,disc,ADF_BYTES));
    assert(f_chmod("Elite.adf",AM_RDO,AM_RDO)==FR_OK);
    assert(replace_adf("Elite.adf",poll_card)&&!drive_writable());
    assert(op(2,200,8191,5)==0xc9);status_check("\"enabled\":false");
    assert(f_chmod("Elite.adf",0,AM_RDO)==FR_OK&&replace_adf("Elite.adf",poll_card));
    commander_begin(true);
    assert(!op(2,0x5bc00,4096,284));
    assert(!sd_persist_sync()&&!commander_seq&&file_matches("Elite.adf",prev,0));
    assert(!op(2,0x800,4096,2048)&&sd_persist_sync()&&commander_seq==1);
    memcpy(prev,disc,ADF_BYTES);
    assert(!op(2,501,8191,5));
    FIL f;UINT put;assert(f_open(&f,"Elite.adf",FA_WRITE)==FR_OK);
    assert(f_write(&f,"X",1,&put)==FR_OK&&put==1&&f_close(&f)==FR_OK);
    prev[0]='X';assert(!sd_persist_sync()&&file_matches("Elite.adf",prev,0));
    assert(!radio_calls);assert(arc_sd_stats[4] && arc_sd_stats[5]);
    puts("ADF transfer, protection, retry, rollback, recovery and external edit checks passed");
}

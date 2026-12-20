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
    static uint8_t stranded[ADF_BYTES],original[ADF_BYTES],prev[ADF_BYTES];
    memcpy(original+4,"\x0a\x05\x02\x02",4);
    memcpy(original+20,"\x00\x80\x0c\x00",4);
    reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);machine.live=1;machine.overlay=0;
    machine.shift=12;machine.map[1]=1;machine.map[2]=2;
    open_card(original);
    status_check("\"enabled\":true");
    uint8_t *data=(uint8_t*)ram;
    const char *tmp="Elite.adf.presto-tmp",*bak="Elite.adf.presto-bak";
    for(unsigned i=1;i<=2;i++){
        data[8191]=i;assert(!op(2,44201,8191,1)&&sd_persist_sync());
    }
    memcpy(prev,disc,ADF_BYTES);
    data[8191]=3;assert(!op(2,44201,8191,1));
    memcpy(original,disc,ADF_BYTES);
    cut=atoi(getenv("CUT"));
    if(!setjmp(reset)){sd_persist_sync();abort();}
    assert(f_mount(NULL,"",0)==FR_OK&&f_mount(&fs,"",1)==FR_OK);
    busy=false;failed=false;saved_writes=seen=drive_writes;
    assert(replace_adf("Elite.adf",poll_card)&&!reusable);
    int stage=atoi(getenv("CUT"));
    assert(!memcmp(disc,stage<3?prev:original,ADF_BYTES));
    if(stage>=3)assert(file_matches(bak,prev,0));
    data[8191]=4;assert(!op(2,44311,8191,1)&&sd_persist_sync());
    assert(file_matches("Elite.adf",disc,0)&&file_matches(bak,stage<3?prev:original,0));
    printf("Recovered after rename %d and committed next save\n",stage);
}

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
    for(unsigned i=0;i<48;i++){
        memcpy(prev,disc,ADF_BYTES);
        data[8191]=(uint8_t)(1+i);
        unsigned pos=i==0?1023:i==1?ADF_BYTES-1:8192+((i*19)%700)*1024;
        assert(!op(2,pos,8191,1));
        if(i==2){data[8191]=0;assert(!op(2,1023,8191,1));}
        payload=0;
        if(i==4)fail_write=1;
        if(i==6)corrupt_write=2;
        if(i>=8&&i<=11)fail_rename=i-7;
        if(i==14)assert(f_unlink(tmp)==FR_OK);
        if(i==16||i==18){
            FIL f;UINT n;
            assert(f_open(&f,tmp,FA_WRITE|(i==16?FA_CREATE_ALWAYS:0))==FR_OK);
            if(i==18)assert(f_lseek(&f,4096)==FR_OK);
            assert(f_write(&f,"x",1,&n)==FR_OK&&n==1&&f_close(&f)==FR_OK);
        }
        if(i==4||i==6||(i>=8&&i<=10)||i==18){
            assert(!sd_persist_sync()&&sd_persist_pending());
            assert(file_matches("Elite.adf",prev,0)&&file_matches(bak,original,0));
            payload=0;
        }
        assert(sd_persist_sync()&&!sd_persist_pending());
        assert(file_matches("Elite.adf",disc,0)&&file_matches(bak,prev,0));
        if(i<2||i==4||i==6||(i>=8&&i<=10)||i==12||i==14||i==16||i==18)assert(payload==ADF_BYTES);
        if(i==2)assert(payload==3072);
        if(i==2)assert(arc_sd_stats[6]==1603&&arc_sd_stats[7]==1);
        if(i==11){
            memcpy(stranded,original,ADF_BYTES);
            assert(!reusable&&file_matches("Elite.adf.presto-rotate",original,0));
        }
        if(i==12){
            assert(!reusable&&file_matches("Elite.adf.presto-rotate",stranded,0));
            assert(f_unlink("Elite.adf.presto-rotate")==FR_OK);
        }
        if(i>18)assert(payload<52000);
        memcpy(original,prev,ADF_BYTES);
    }
    printf("Verified %u images and backups, %u injected failures retried\n",commits,arc_sd_stats[4]);
}

// SPDX-License-Identifier: GPL-3.0-only
// Standalone RISC OS 3.11 startup with the original ADF or a local save overlay.
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "trial.h"
#include "drive.h"
static uint64_t time_us_64(void){return 0;}
#define CLOCK_TEST 1
#include "clock.c"
static Bus machine;
static Arm cpu;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4],elite_crc;
static uint8_t first[819200];
char mounted[76]="Elite.adf";
static void service(void){}
static void boot_connections(void){}
static void line(unsigned y,const char *s,unsigned ink){assert(y==216 && ink==7 && s);}
#include "elite_boot.inc"
static u32 crc(const uint8_t *p,unsigned n){
    u32 c=~0u;
    while(n--){c^=*p++;for(unsigned k=0;k<8;k++)c=(c>>1)^((0-(c&1))&0xedb88320u);}
    return ~c;
}
static uint8_t guest(unsigned a){
    unsigned sh=machine.shift;
    int pp=machine.map[a>>sh];assert(pp>=0);
    return ((uint8_t*)ram)[(((unsigned)pp<<sh)|(a&((1u<<sh)-1)))&(RAM_SIZE-1)];
}
static FILE *hd;
static bool read_hd(uint32_t offset,uint8_t *buf,unsigned n){
    return !fseek(hd,offset,SEEK_SET) && fread(buf,1,n,hd)==n;
}
int main(int argc,char **argv){
    assert(argc==3 || argc==4);
    FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==ROM_SIZE);fclose(f);
    f=fopen(argv[2],"rb");assert(f&&fread(first,1,sizeof first,f)==sizeof first);fclose(f);
    if(argc==4){
        u32 expected;
        f=fopen(argv[3],"rb");assert(f&&fread(first,1,4096,f)==4096);
        assert(fread(first+0x5bc00,1,284,f)==284 && fread(&expected,4,1,f)==1);
        fclose(f);assert(crc(first,sizeof first)==expected);
    }
    u32 before=crc(first,sizeof first);
    assert(crc(first+4096,0x47c00)==0xcf2e49e1u);
    reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);assert(argc==4?mount_floppy_rw(first):mount_floppy(first));
    const char *path=getenv("A3000_HD4");
    if(path && *path){
        hd=fopen(path,"rb");assert(hd && !fseek(hd,0,SEEK_END));
        assert(hd_attach(read_hd,ftell(hd)));
    }
    clock_set(1797508800u);clock_poll(&machine);
    for(unsigned i=0;i<START_STEPS;i+=4000)advance(&cpu,4000);
    machine.live=1;
    unsigned initial=machine.tail,reads=hd_reads;
    if(hd){
        assert(reads && hd_capacity());
        assert(!open_boot_floppy(true)); // no valid Elite signature
        elite_crc=0x156d7bd6u;
        strcpy(mounted,"Other.adf");assert(!open_boot_floppy(true));
        strcpy(mounted,"eLiTe.AdF");
        ram[240*80+14]^=1;assert(!open_boot_floppy(true));ram[240*80+14]^=1;
        assert(machine.tail==initial && !drive_reads && hd_reads==reads);
    }
    assert(open_boot_floppy(hd!=NULL));
    assert(machine.tail==initial+2 && drive_reads && hd_reads==reads);
    elite_crc=0;
    unsigned tail=machine.tail;
    boot_elite();assert(machine.tail==tail);
    elite_crc=0x156d7bd6u;
    strcpy(mounted,"Other.adf");boot_elite();assert(machine.tail==tail);
    strcpy(mounted,"eLiTe.AdF");
    ram[24*80+6]^=1;boot_elite();assert(machine.tail==tail);ram[24*80+6]^=1;
    boot_elite();
    printf("buttons %u reads %u pointer %d,%d\n",machine.tail-tail,drive_reads,pointer_x(&machine),pointer_y(&machine));
    assert(machine.tail==tail+6 && machine.head==machine.tail);
    machine.desktop_idle=1;
    for(unsigned i=0;i<40000;i++)advance(&cpu,800);
    assert(!machine.reason && !machine.unmapped && !drive_errors && !drive_writes);
    assert(machine.vid[56]==0xe000007c);
    unsigned h=2166136261u;
    for(unsigned j=0;j<32;j++)h=(h^guest(0x1202c+j))*16777619u;
    assert(h==0x4f1a1293 && !guest(0x654b8) && !guest(0x65910));
    assert(guest(0x651d8)==128 && guest(0x651d9)==2);
    assert(!jameson_reads && crc(first,sizeof first)==before);
    assert(!hd_errors && !hd_writes);
    if(hd){assert(hd_capacity());fclose(hd);printf("HD4 attached, %u reads, no writes or errors. ",hd_reads);}
    printf("Elite %08x reached title, no commander load or writes\n",before);
}

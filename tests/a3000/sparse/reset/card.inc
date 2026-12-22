// Real FatFs on a private memory-backed block device. No device access.
#include "ff.h"
#include "diskio.h"
#include "images.h"
#include <strings.h>
enum { SECTORS=16384 };
static uint8_t media[SECTORS][512],psram[6<<20];
static FATFS fs;
static uint64_t now_us;
static unsigned sectors_out,sectors_in,payload;
static unsigned fail_write,fail_rename,corrupt_write;
static uint64_t time_us_64(void){return now_us;}
static void watchdog_update(void){}
static void poll_card(void){}
static uint8_t *board_psram(void){return psram;}
DSTATUS disk_status(BYTE d){return d?STA_NOINIT:0;}
DSTATUS disk_initialize(BYTE d){return disk_status(d);}
DRESULT disk_read(BYTE d,BYTE *p,LBA_t i,UINT n){
    if(d||i>=SECTORS||n>SECTORS-i)return RES_ERROR;
    sectors_in+=n;
    memcpy(p,&media[i],n*512);return RES_OK;
}
DRESULT disk_write(BYTE d,const BYTE *p,LBA_t i,UINT n){
    if(d||i>=SECTORS||n>SECTORS-i)return RES_ERROR;
    sectors_out+=n;
    memcpy(&media[i],p,n*512);return RES_OK;
}
DRESULT disk_ioctl(BYTE d,BYTE op,void *p){
    if(op==GET_SECTOR_COUNT)*(LBA_t*)p=SECTORS;
    else if(op==GET_BLOCK_SIZE)*(DWORD*)p=1;
    else if(op!=CTRL_SYNC)return RES_PARERR;
    return RES_OK;
}
static FRESULT test_write(FIL *f,const void *p,UINT n,UINT *actual){
    payload+=n;
    if(fail_write&&!--fail_write)return FR_DISK_ERR;
    if(corrupt_write&&!--corrupt_write){
        uint8_t bad[1024];assert(n<=sizeof bad);
        memcpy(bad,p,n);bad[n-1]^=1;return f_write(f,bad,n,actual);
    }
    return f_write(f,p,n,actual);
}
#include <setjmp.h>
static jmp_buf reset; static unsigned cut;
static FRESULT test_rename(const char *a,const char *b){
    if(fail_rename&&!--fail_rename)return FR_DISK_ERR;
    FRESULT r=f_rename(a,b);assert(r==FR_OK);if(cut&&!--cut)longjmp(reset,1);return r;
}
#define f_write test_write
#define f_rename test_rename
// Host tests have no boot screen to update during media reads.
#define arc_media_progress(disc, done, total) ((void)0)
#include <stdatomic.h>
atomic_bool turbo_audio;
#include "card_source.inc"
#undef arc_media_progress
#undef f_write
#undef f_rename
static void open_card(const uint8_t *adf){
    static uint8_t workspace[4096];
    MKFS_PARM opts={.fmt=FM_FAT|FM_SFD};
    assert(f_mkfs("",&opts,workspace,sizeof workspace)==FR_OK);
    assert(f_mount(&fs,"",1)==FR_OK);
    FIL f;UINT written;
    assert(f_open(&f,"Elite.adf",FA_CREATE_NEW|FA_WRITE)==FR_OK);
    assert(f_write(&f,adf,819200,&written)==FR_OK&&written==819200);
    assert(f_close(&f)==FR_OK);
    assert(replace_adf("Elite.adf",poll_card)&&drive_writable());
}

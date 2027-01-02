/* Presto SPI read path adapted from retro8bit v0.9.11-rc1. ADF checkpoints and Bluetooth settings. */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/watchdog.h"
#include "ff.h"
#include "diskio.h"
#include "board.h"

#define SD_SPI      spi0
#define SD_SCK      34
#define SD_MOSI     35
#define SD_MISO     36
#define SD_CS       39

static bool card_ready, card_block_addressed;
static FATFS fs;
extern uint8_t *boot_sector_buffer(void);
extern void arc_media_progress(bool disc,unsigned done,unsigned total);

static inline uint8_t xfer(uint8_t out) {
    uint8_t in;
    spi_write_read_blocking(SD_SPI, &out, &in, 1);
    return in;
}

static void select_card(bool on) {
    gpio_put(SD_CS, !on);
    xfer(0xff);     // a clock with CS changed, so the card lets go of MISO
}

// send a command (card selected), returning its R1 response (0xff: no answer)
static uint8_t command(uint8_t cmd, uint32_t arg) {
    for (int i = 0; i < 1000 && xfer(0xff) != 0xff; i++) {}    // wait while busy
    uint8_t frame[6] = {(uint8_t) (0x40 | cmd), (uint8_t) (arg >> 24), (uint8_t) (arg >> 16), (uint8_t) (arg >> 8),
                        (uint8_t) arg, cmd == 0 ? 0x95 : cmd == 8 ? 0x87 : 0x01};   // CRC only matters for these
    spi_write_blocking(SD_SPI, frame, sizeof(frame));
    uint8_t r = 0xff;
    for (int i = 0; i < 10 && ((r = xfer(0xff)) & 0x80); i++) {}
    return r;
}

static bool card_init(void) {
    spi_init(SD_SPI, 400 * 1000);
    gpio_set_function(SD_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SD_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SD_MISO, GPIO_FUNC_SPI);
    gpio_pull_up(SD_MISO);
    gpio_init(SD_CS);
    gpio_set_dir(SD_CS, GPIO_OUT);
    gpio_put(SD_CS, 1);
    for (int i = 0; i < 10; i++) xfer(0xff);    // 80 clocks with the card deselected

    uint8_t r = 0xff;
    for (int i = 0; i < 10 && r != 1; i++) {    // CMD0: go idle, into SPI mode
        select_card(true);
        r = command(0, 0);
        select_card(false);
    }
    if (r != 1) return false;

    select_card(true);                          // CMD8: v2 card? (needed for SDHC)
    bool v2 = command(8, 0x1aa) == 1;
    uint8_t r7[4];
    for (int i = 0; i < 4; i++) r7[i] = xfer(0xff);
    select_card(false);
    if (v2 && (r7[3] != 0xaa)) return false;

    absolute_time_t give_up = make_timeout_time_ms(1000);
    do {                                        // ACMD41 until it leaves the idle state
        select_card(true);
        command(55, 0);
        r = command(41, v2 ? 0x40000000 : 0);
        select_card(false);
    } while (r == 1 && !time_reached(give_up));
    if (r) return false;

    card_block_addressed = false;
    if (v2) {                                   // CMD58: is it addressed by block (SDHC/SDXC)?
        select_card(true);
        if (command(58, 0) == 0) {
            uint8_t ocr = xfer(0xff);
            for (int i = 0; i < 3; i++) xfer(0xff);
            card_block_addressed = (ocr & 0x40) != 0;
        }
        select_card(false);
    }
    if (!card_block_addressed) {
        select_card(true);
        command(16, 512);                       // 512 byte blocks
        select_card(false);
    }
    spi_set_baudrate(SD_SPI, 25 * 1000 * 1000);
    return true;
}

#ifdef A3000_SD_PROMPT
// No socket switch on this interface. Read the card's CID directly, bypassing
// FatFs and any cached sector. A disconnected bus is pulled high.
static bool sd_read_identity(uint8_t out[16]){
    if(!card_ready)return false;
    select_card(true);
    uint8_t token=0xff;
    if(command(10,0)==0){
        absolute_time_t limit=make_timeout_time_ms(100);
        while((token=xfer(0xff))==0xff && !time_reached(limit)){}
    }
    uint16_t wire=0;
    if(token==0xfe){
        spi_read_blocking(SD_SPI,0xff,out,16);
        wire=(uint16_t)xfer(0xff)<<8;
        wire|=xfer(0xff);
    }
    select_card(false);
    if(token!=0xfe || !(out[15]&1))return false;
    // Reject a floating bus or corrupt identity, even during hot removal.
    uint16_t crc=0;
    uint8_t all=0xff;
    for(unsigned i=0;i<16;i++){
        all&=out[i];
        crc^=(uint16_t)out[i]<<8;
        for(unsigned bit=0;bit<8;bit++)crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return all!=0xff && crc==wire;
}
static bool sd_remount(void){
    card_ready=false;
    return f_mount(NULL,"",0)==FR_OK && f_mount(&fs,"",1)==FR_OK;
}
#endif

static bool read_block(uint32_t lba, uint8_t *buf) {
    select_card(true);
    bool ok = false;
    if (command(17, card_block_addressed ? lba : lba * 512) == 0) {
        absolute_time_t give_up = make_timeout_time_ms(200);
        uint8_t token;
        while ((token = xfer(0xff)) == 0xff && !time_reached(give_up)) {}
        if (token == 0xfe) {
            spi_read_blocking(SD_SPI, 0xff, buf, 512);
            xfer(0xff);     // CRC
            xfer(0xff);
            ok = true;
        }
    }
    select_card(false);
    return ok;
}

// FatFs's disk interface (one drive)
DSTATUS disk_status(BYTE pdrv) {
    return pdrv || !card_ready ? STA_NOINIT : 0;
}

DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv) return STA_NOINIT;
    card_ready = card_init();
    return card_ready ? 0 : STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv || !card_ready) return RES_NOTRDY;
    for (UINT i = 0; i < count; i++) {
        if (!read_block((uint32_t) sector + i, buff + i * 512)) return RES_ERROR;
    }
    return RES_OK;
}

static bool wait_ready(uint32_t ms) {
    absolute_time_t give_up = make_timeout_time_ms(ms);
    while (xfer(0xff) != 0xff) if (time_reached(give_up)) return false;
    return true;
}

static bool write_block(uint32_t lba, const uint8_t *buf) {
    select_card(true);
    bool ok = false;
    if (command(24, card_block_addressed ? lba : lba * 512) == 0) {
        xfer(0xff);
        xfer(0xfe);                                 // start token
        spi_write_blocking(SD_SPI, buf, 512);
        xfer(0xff);                                 // CRC (ignored in SPI mode)
        xfer(0xff);
        ok = (xfer(0xff) & 0x1f) == 0x05 && wait_ready(500);   // data accepted, then written
    }
    select_card(false);
    return ok;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
#ifdef A3000_ELITE_LINK
    extern unsigned link_role;
    if(link_role)return RES_WRPRT;
#endif
    if (pdrv || !card_ready) return RES_NOTRDY;
    for (UINT i = 0; i < count; i++) {
        if (!write_block((uint32_t) sector + i, buff + i * 512)) return RES_ERROR;
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE drive,BYTE cmd,void *buf){
    (void)buf;
    if(drive || cmd!=CTRL_SYNC)return RES_PARERR;
#ifdef A3000_SD_PROMPT
    uint8_t cid[16];
    if(!sd_read_identity(cid))return RES_NOTRDY;
#endif
    return RES_OK;
}
bool presto_wifi_mount(void){return f_mount(&fs,"",1)==FR_OK;}

unsigned sd_result;
unsigned read_sd_rom(uint8_t *dest){
    uint8_t *block=boot_sector_buffer();
    static FIL file;
    sd_result=f_mount(&fs,"",1);if(sd_result)return 0;
    sd_result=f_open(&file,"RISCOS.ROM",FA_READ);if(sd_result){sd_result+=100;return 0;}
    unsigned size=f_size(&file);
    if(size!=2097152){sd_result=201;size=0;}

    for(unsigned i=0;i<size;i+=1024){
        UINT read=0;
        if(f_read(&file,block,1024,&read)!=FR_OK || read!=1024){sd_result=202;size=0;break;}
        memcpy(dest+i,block,1024);
        if(!((i+1024)%65536))arc_media_progress(false,i+1024,size);
    }
    f_close(&file);
    return size;
}

#include "images.h"
#include <strings.h>
#include "drive.h"
extern void arc_checkpoint_poll(void);
#define ADF_RADIO_POLL() arc_checkpoint_poll()
static bool adf_name(const char *s){
    size_t n=strlen(s);
    return n>4 && n<76 && s[0]!='.' && !strpbrk(s,"/:\\") && !strcasecmp(s+n-4,".adf");
}
char mounted[76];
#include <stdatomic.h>
extern atomic_bool turbo_audio;
#define ADF_PAUSE_PCM
#ifdef A3000_SD_PROMPT
#include "sd_request.h"
static uint8_t mounted_cid[16];
#endif
#ifdef A3000_PILOTLOG
static const char *pl_status_name(void);
#endif
#include "adf_persist.inc"
#ifdef A3000_PILOTLOG
#include "pilotlog_sd.inc"
#endif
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
static bool load_bank(const char *name,void (*poll)(void),bool boot){
    static unsigned bank;
    FILINFO info;
    static Image img;
    if(!adf_name(name)||!sd_persist_sync())return false;
#ifdef A3000_SD_PROMPT
    uint8_t cid[16];
    if(!sd_read_identity(cid))return false;
#ifdef A3000_PILOTLOG
    // Close the gap between accepting Okay and the first recovery rename.
    if(boot && setup_retry && memcmp(cid,mounted_cid,sizeof cid))return false;
#endif
#endif
    if(!recover_adf(name,&info)||!image_open(&img,name,true))return false;
    busy=true;
    uint8_t *dst=board_psram()+0x400000+(bank<<20);
    for(unsigned i=0;i<800;i++){
        if(!image_read(&img,i,block,sizeof block)){image_close(&img);busy=false;return false;}
        memcpy(dst+i*1024,block,sizeof block);
        if(!((i+1)%32))arc_media_progress(true,i+1,800);
        if(!(i&7))poll();
    }
    image_close(&img);
#ifdef A3000_SD_PROMPT
    uint8_t verify[16];
    if(!sd_read_identity(verify)||memcmp(cid,verify,sizeof cid)){busy=false;return false;}
#endif
#ifdef A3000_PILOTLOG
    pl_fresh=false;
    pl_status=PL_OFF;
    if(!strcasecmp(name,"Elite.adf")){
        if(!pl_disjoint()){
            pl_status=PL_CHECK_FAT;
            info.fattrib|=AM_RDO;
        }else if(boot && !disc){
#ifdef A3000_SD_PROMPT
            setup_retry=false;
            memcpy(mounted_cid,cid,sizeof cid);
#endif
            if(!pl_boot(name,dst,board_psram()+0x400000+((bank^1u)<<20),!(info.fattrib&AM_RDO))){
                busy=false;
                return false;
            }
            if(pl_status==PL_IO_ERROR && !pl_disjoint()){
                pl_status=PL_CHECK_FAT;
                info.fattrib|=AM_RDO;
            }
        }
    }
#else
    (void)boot;
#endif
    busy=false;
    if(!(info.fattrib&AM_RDO)?!mount_floppy_rw(dst):!mount_floppy(dst))return false;
    bank^=1;
#ifdef A3000_SD_PROMPT
    memcpy(mounted_cid,cid,sizeof cid);
#endif
    attach_adf(name);
    return true;
}
bool replace_adf(const char *name,void (*poll)(void)){
    return load_bank(name,poll,false);
}
#ifdef A3000_PILOTLOG
bool boot_replace_adf(const char *name,void (*poll)(void)){
    return !disc && !strcasecmp(name,"Elite.adf") && load_bank(name,poll,true);
}
#endif

// Drive 4 is fixed at power-on. FatFs invalidates the handle on remount.
// Never silently bind a running FileCore instance to a different card.
static FIL hd_file;
static bool hd_sd_read(uint32_t pos,uint8_t *dst,unsigned n){
    UINT got=0;
    adf_beat();
    return !busy && pos<=f_size(&hd_file) && n<=f_size(&hd_file)-pos
        && (f_tell(&hd_file)==pos || f_lseek(&hd_file,pos)==FR_OK)
        && f_tell(&hd_file)==pos && f_read(&hd_file,dst,n,&got)==FR_OK && got==n;
}
#if defined(A3000_SD_PROMPT) || defined(HD_TEST_CID)
static uint8_t hd_cid[16];
static bool hd_same_card(void){
    uint8_t now[16];
    return sd_read_identity(now) && !memcmp(now,hd_cid,sizeof now);
}
#include "hd_journal.inc"
#endif
bool hd_boot(void){
    hd_attach(NULL,0);
    bool rw=false;
#if defined(A3000_SD_PROMPT) || defined(HD_TEST_CID)
    rw=sd_read_identity(hd_cid) &&
       f_open(&hd_file,"hd4.img",FA_READ|FA_WRITE)==FR_OK;
#endif
    if(!rw && f_open(&hd_file,"hd4.img",FA_READ)!=FR_OK)return false;
    if(!hd_attach(hd_sd_read,f_size(&hd_file))){f_close(&hd_file);return false;}
#if defined(A3000_SD_PROMPT) || defined(HD_TEST_CID)
    hd_staging=false;
    FILINFO info;
    FRESULT status=f_stat(HD_LOG,&info);
    if(status!=FR_NO_FILE && (status!=FR_OK || !rw || !hd_replay(hd_capacity(),true))){
        hd_errors++;
        hd_attach(NULL,0);
        f_close(&hd_file);
        return false;
    }
    if(status==FR_OK)hd_recoveries++;
    if(rw && hd_same_card())hd_set_writer(hd_sd_write);
#endif
    return true;
}

#ifdef A3000_ELITE_LINK
static bool load_media(const char *name,uint8_t *out,unsigned size){
    FIL file;
    if(f_open(&file,name,FA_READ)!=FR_OK)return false;
    bool ok=f_size(&file)==size;
    while(ok && size){
        UINT n=0, count=size<4096?size:4096;
        ok=f_read(&file,out,count,&n)==FR_OK && n==count;
        if(!ok)break;
        out+=count;
        size-=count;
    }
    return f_close(&file)==FR_OK && ok;
}
bool link_load_sd(uint8_t *rom,uint8_t *disk){
    if(f_mount(&fs,"",1)!=FR_OK)return false;
    bool ok=load_media("RISCOS.ROM",rom,2097152) &&
            load_media("ELITE.ADF",disk,819200);
    return f_mount(NULL,"",0)==FR_OK && ok;
}

#endif

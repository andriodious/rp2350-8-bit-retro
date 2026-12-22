#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <stdint.h>
#include "ff.h"
#include "diskio.h"
static unsigned char disk[8192][512];
static FATFS fs;
static bool present=true,readonly;
DSTATUS disk_status(BYTE d){return present?0:STA_NOINIT;}
DSTATUS disk_initialize(BYTE d){return disk_status(d);}
DRESULT disk_read(BYTE d,BYTE*b,LBA_t sector,UINT n){
 assert(sector+n<=8192);memcpy(b,disk[sector],n*512);return RES_OK;
}
DRESULT disk_write(BYTE d,const BYTE*b,LBA_t sector,UINT n){
 assert(sector+n<=8192);if(readonly)return RES_WRPRT;
 memcpy(disk[sector],b,n*512);return RES_OK;
}
DRESULT disk_ioctl(BYTE d,BYTE cmd,void *p){
 if(cmd==GET_SECTOR_COUNT)*(LBA_t*)p=8192;
 if(cmd==GET_BLOCK_SIZE)*(DWORD*)p=1;
 return RES_OK;
}
bool presto_wifi_mount(void){return f_mount(&fs,"",1)==FR_OK;}
#define CRED_MAGIC 42
typedef struct {uint32_t magic;char ssid[33],pass[65];}cred_t;
static cred_t flash;
static int writes,fail;
static const cred_t*saved_cred(void){return flash.magic==CRED_MAGIC?&flash:NULL;}
static bool net_wifi_save(const char *ssid,const char *pass){
 writes++;
 if(fail==1)return false;
 if(fail==2){flash.magic=0;fail=0;return true;}
 flash.magic=CRED_MAGIC;strcpy(flash.ssid,ssid);strcpy(flash.pass,pass);return true;
}
#include "wifi_card.inc"
static void put(const char *data,size_t len){
 FIL f;UINT n;
 assert(f_open(&f,WIFI_CARD_FILE,FA_CREATE_ALWAYS|FA_WRITE)==FR_OK);
 assert(f_write(&f,data,len,&n)==FR_OK && n==len);assert(!f_close(&f));
}
#define SET(x) put(x,sizeof(x)-1)
static bool exists(void){return f_stat(WIFI_CARD_FILE,NULL)==FR_OK;}
int main(void){
 unsigned char buf[4096];MKFS_PARM options={.fmt=FM_FAT|FM_SFD};
 assert(!f_mkfs("",&options,buf,sizeof buf));
 present=false;wifi_card_import();present=true;wifi_card_import();assert(!writes);
 SET("\xef\xbb\xbfSSID=A B\r\nPASSWORD=a #b=123 \r\n");
 wifi_card_import();assert(!exists() && writes==1 && !strcmp(flash.ssid,"A B") && !strcmp(flash.pass,"a #b=123 "));
 SET("SSID=two\nPASSWORD=12345678");
 fail=1;wifi_card_import();assert(exists() && !strcmp(flash.ssid,"A B"));
 fail=2;wifi_card_import();assert(exists() && !strcmp(flash.ssid,"A B"));
 readonly=true;wifi_card_import();readonly=false;assert(!strcmp(flash.ssid,"two"));
 int before=writes;assert(presto_wifi_mount() && exists());
 wifi_card_import();assert(!exists() && before==writes);
 SET("SSID=open\nPASSWORD=\n");wifi_card_import();assert(!exists()&&!flash.pass[0]);
 before=writes;
 #define BAD(x) SET(x);wifi_card_import();assert(exists()&&before==writes)
 BAD("SSID=\nPASSWORD=12345678");
 BAD("SSID=short\nPASSWORD=x");
 BAD("SSID=hidden\0extra\nPASSWORD=12345678");
 BAD("SSID=open\nPASSWORD=\nssid=trailing");
 BAD("SSID=123456789012345678901234567890123\nPASSWORD=12345678");
 memset(buf,'a',sizeof buf);put((char*)buf,sizeof buf);wifi_card_import();assert(exists() && before==writes);
 puts("WiFi FAT boot provision, replace, rollback, read-only retry, no-change, invalid and missing passed");
}

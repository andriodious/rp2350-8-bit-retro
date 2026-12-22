// Exercise the production CMD10 read with a scripted SPI card and a bounded clock.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define SD_SPI 1
typedef unsigned absolute_time_t;
static bool card_ready,selected;
static unsigned transitions,commands,polls,reads,ticks,trailer,delay;
static uint8_t r1,token,cid[16];
static uint16_t crc;
static void select_card(bool on){assert(on!=selected);selected=on;transitions++;}
static uint8_t command(uint8_t cmd,uint32_t arg){
    assert(selected && cmd==10 && !arg && !commands);commands++;return r1;
}
static absolute_time_t make_timeout_time_ms(unsigned ms){assert(ms && ms<=100);return ms;}
static bool time_reached(absolute_time_t limit){return ++ticks>=limit;}
static uint8_t xfer(uint8_t out){
    assert(selected && commands && out==0xff);
    if(reads){assert(trailer<2);return trailer++?(uint8_t)crc:(uint8_t)(crc>>8);}
    assert(polls<101);return polls++<delay?0xff:token;
}
static int spi_read_blocking(unsigned spi,uint8_t byte,uint8_t *dst,size_t n){
    assert(selected && spi==SD_SPI && byte==0xff && n==16 && !reads);
    assert(token==0xfe && polls>delay && !r1);
    reads++;memcpy(dst,cid,n);return (int)n;
}
#include "identity.inc"
static unsigned cases;
static void check(bool expected,bool has_data){
    transitions=commands=polls=reads=ticks=trailer=0;
    uint8_t out[16]={0};
    bool result=sd_read_identity(out);
    assert(!selected && transitions==(card_ready?2u:0u));
    assert(commands==(unsigned)card_ready && reads==(unsigned)has_data);
    assert(trailer==(has_data?2u:0u));
    if(!card_ready||r1)assert(!polls);
    if(expected)assert(!memcmp(out,cid,16));
    assert(expected==result);cases++;
}
int main(void){
    check(false,false); // No initialisation
    card_ready=true;r1=0xff;check(false,false); // Removed after mount
    r1=0;token=0x0b;check(false,false);assert(polls==1);
    token=0xff;check(false,false);assert(ticks && ticks<=100 && ticks==polls);
    // Fixed CRC16 vectors independently calculated with binascii.crc_hqx(frame,0).
    token=0xfe;crc=0;check(false,true);
    memset(cid,0xff,16);crc=0x0041;check(false,true);
    for(unsigned i=0;i<16;i++)cid[i]=(uint8_t)i;
    crc=0x513d;delay=3;check(true,true);assert(polls==4);
    delay=0;check(true,true);
    cid[8]^=4;check(false,true);cid[8]^=4;
    crc^=1;check(false,true);
    crc=0x3d51;check(false,true);
    crc=0x513d;check(true,true);
    printf("CMD10 identity, release and bounded timeout passed (%u cases)\n",cases);
}

"""A3000 parser and TX loop with simulated TinyUSB backpressure."""
from pathlib import Path
import tempfile, subprocess
src=Path('src/machines/a3000/usb_lab.inc').read_text()
code=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#define LAB_COLD
#define ARC_USB_BYTES 1920
#define ARC_USB_OFFSET 0
static _Alignas(4) char space[1920];
static char tx[462000];
static const char *rx;
static unsigned used,t,inputs;
static bool online=true,blocked;
static char *board_psram(void){return space;}
static unsigned time_us_32(void){return t;}
static void tud_task(void){t+=blocked?100000:1;}
static bool tud_cdc_connected(void){return online;}
static int tud_cdc_available(void){return *rx!=0;}
static int tud_cdc_read_char(void){return *rx++;}
static void tud_cdc_write_flush(void){}
static void watchdog_update(void){}
static unsigned tud_cdc_write(const void *p,unsigned n){
    if(blocked||t%5==0)return 0;
    if(n>63)n=63;
    memcpy(tx+used,p,n);used+=n;return n;
}
static bool lab_is_power(const char *s){return false;}
static bool lab_power(const char *s){return false;}
static bool lab_input(const char *s){
    if(strcmp(s,"key 4 1"))return false;
    inputs++;return true;
}
static int lab_stats(char *s,size_t n){return snprintf(s,n,"{}");}
static void lab_row(unsigned y,uint16_t *row){
    assert(y<480);
    for(unsigned x=0;x<480;x++)row[x]=y*480+x;
}
"""+src[src.index('static LAB_COLD bool lab_send'):]+r"""
static void feed(const char *p){rx=p;while(*rx)lab_poll();}
int main(void){
    feed("!la");feed("b key 4 1\r\n!lab stats\n");
    assert(inputs==1&&!strcmp(tx,"LAB OK\r\nLAB {}\r\n"));
    feed("!lab key 4 1                                                                \n");
    assert(inputs==1);
    feed("!lab key 4 ");online=false;lab_poll();online=true;feed("1\n");
    assert(inputs==1);
    used=0;blocked=true;t=0xfff00000;
    feed("!lab shot\n");assert(!used);
    blocked=false;
    feed("!lab shot\n");assert(used==460800+14);
    assert(!memcmp(tx,"SHOT 480 480\r\n",14));
    for(unsigned i=0;i<480*480;i++){
        assert((unsigned char)tx[14+i*2]==(i&255)&&(unsigned char)tx[15+i*2]==((i>>8)&255));
    }
    used=0;feed("!lab preview\n");assert(used==28800+14&&!memcmp(tx,"SHOT 120 120\r\n",14));
    for(unsigned i=0;i<14400;i++){
        unsigned v=(i/120)*1920+(i%120)*4;
        assert((unsigned char)tx[14+i*2]==(v&255)&&(unsigned char)tx[15+i*2]==((v>>8)&255));
    }
    puts("CDC partial writes, timeout, timer wrap, disconnect and 480 rows passed");
}
"""
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'cdc.c'
    p.write_text(code)
    subprocess.run(['clang','-O2','-fsanitize=address,undefined',str(p),'-o',d+'/cdc'],check=True)
    subprocess.run([d+'/cdc'],check=True,timeout=10)

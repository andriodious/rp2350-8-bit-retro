// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "bus.h"
static Bus machine;
static atomic_bool game_mode;
static uint32_t fb[256][61],extra_pixels[256][20];
static uint8_t ram[RAM_SIZE];
#define pointer_x(b) 0
#define pointer_y(b) 0
#define publish_cursor(...) ((void)0)
#define update_game_palette(p) ((void)0)
#define update_desktop_palette(p) ((void)0)
#define service() ((void)0)
#ifndef RENDER_FILE
#define RENDER_FILE "render.inc"
#endif
#include RENDER_FILE
static unsigned pixel(unsigned x){return (fb[0][x/8]>>(4*(x%8)))&15;}
static void redraw(void){
    machine.dirty[0]=1;
    desktop(ram);
    assert(fb[0][60]==0x12345678);
}
int main(void){
    machine.vid[56]=0xe000007a;
    for(unsigned k=0;k<7;k++)machine.vid[k]=(15-2*k)*273;
    fb[0][60]=0x12345678;
    unsigned weak=0,lost=0;
    for(unsigned grey=0;grey<7;grey++)for(unsigned inv=0;inv<2;inv++){
        unsigned bg=inv?7:grey,fg=inv?grey:7;
        for(unsigned x=0;x<640;x++){
            memset(ram,bg*17,320);
            ram[x/2]^=(bg^fg)<<((x%2)*4);
            redraw();
            unsigned count=0;
            for(unsigned i=0;i<480;i++){
                if(pixel(i)==fg)count++;
                if(i/3!=x/4)assert(pixel(i)==bg);
            }
            if(!count)weak++;
            if(count>1)lost++;
        }
        printf("Background %u: cumulative weak %u, doubled %u\n",bg,weak,lost);
    }
    if(weak||lost)return 1;
    // Test the real F12/HELP state and both sides of a split scanline.
    // Compare every LCD word with an independently linearised RAM image.
    static uint32_t expected[256][61];
    const unsigned cases[][2]={{0,0x5a00},{0,0x4010},{0,0x17ff0},{0x10000,0x1a000}};
    for(unsigned k=0;k<sizeof cases/sizeof cases[0];k++){
        unsigned start=cases[k][0],base=cases[k][1],limit=start+0x18000;
        for(unsigned i=start;i<limit;i++)ram[i]=(i*37+(i>>9))&255;
        for(unsigned i=0;i<81920;i++)ram[0x40000+i]=ram[start+(base-start+i)%0x18000];
        machine.reg[0]=0x40000;machine.reg[1]=0;machine.reg[2]=0;
        redraw();memcpy(expected,fb,sizeof fb);
        machine.reg[0]=base;machine.reg[1]=start;machine.reg[2]=limit-16;
        redraw();assert(!memcmp(fb,expected,sizeof fb));
        ram[start]^=255;
        desktop(ram);assert(memcmp(fb,expected,sizeof fb));
        ram[start]^=255;
        desktop(ram);assert(!memcmp(fb,expected,sizeof fb));
    }
    machine.reg[0]=machine.reg[1]=machine.reg[2]=0;
    puts("Mode 12 MEMC wrapping, split scanlines and wrapped writes passed");
    for(unsigned i=0;i<65536;i++){
        ram[0]=i;ram[1]=i>>8;redraw();
        if(i&0x8888){
            assert(pixel(0)==(i&15)&&pixel(2)==(i>>12));
            assert(pixel(1)==(((i>>8)&15)==7?7:((i>>4)&15)));
        }
    }
    for(unsigned i=0;i<81920;i++)ram[i]=i*37;
    machine.vid[56]=0xe000007c;redraw();
    for(unsigned i=0;i<256;i++){
        assert(!memcmp(fb[i],ram+i*320,240));
        assert(!memcmp(extra_pixels[i],ram+i*320+240,80));
    }
    puts("Desktop colour fallback and 81,920 Mode 13 bytes passed");
    return 0;
}

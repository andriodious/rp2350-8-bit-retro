#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mouse_ports.h"
static bool connected=true,enabled=true,valid=true;
static uint32_t clock_ms;
static uint32_t now(void){return clock_ms;}
static MouseSample next;
static bool pending;
bool mouse_take(MouseSample *s,bool accept){
    if(!pending)return false;
    pending=false;*s=accept?next:(MouseSample){0};return true;
}
#include "mouse_router.inc"
int main(void){
 MouseSample s;
 assert(!mouse_read(&s,true));
 assert(!mouse_browser("65536 0 0")&&!mouse_browser("1 2 8")&&!mouse_browser("0 0 -1")&&!mouse_browser("0 0 0x"));
 assert(mouse_browser("2 -5 1")&&mouse_browser("0 0 0"));
 next=(MouseSample){3,4,2};pending=true;
 assert(mouse_read(&s,true)&&s.buttons==3&&s.x==5&&s.y==-1);
 assert(mouse_read(&s,true)&&s.buttons==2);
 assert(mouse_browser("release")&&!mouse_read(&s,true)&&s.buttons==2);
 valid=false;assert(mouse_read(&s,true)&&!s.buttons&&!mouse_active());
 clock_ms=0xffffff00;
 assert(mouse_browser("0 0 4")&&mouse_read(&s,true)&&s.buttons==4);
 clock_ms+=751;assert(mouse_read(&s,true)&&!s.buttons);
 assert(mouse_browser("scale 50 1")&&mouse_browser("1 1 0")&&mouse_browser("1 1 0"));
 assert(!mouse_read(&s,true)&&mouse_read(&s,true)&&s.x==1&&s.y==-1);
 assert(mouse_browser("0 0 1")&&!mouse_read(&s,false)&&!mouse_active());
 for(int i=0;i<8;i++)assert(mouse_browser("0 0 1"));
 assert(!mouse_browser("0 0 0")&&!mouse_active());
 Amx a={0};amx_add(&a,(MouseSample){2,-1,1},true);
 assert(amx_step(&a,0,0)==24&&(a.pins&227)==195);
 assert(amx_step(&a,16,0)==0&&a.x==1);
 assert(amx_step(&a,0,0)==16&&!a.x);
 amx_add(&a,(MouseSample){-2,4,6},true);
 assert(amx_step(&a,0,0)==24&&(a.pins&227)==32);
 assert(amx_step(&a,0,128)==0&&!a.x&&!a.y);
 amx_add(&a,s,false);assert(a.pins==255);
 Pots p={0};pots_update(&p,(MouseSample){65,1,3},true);
 assert(pots_switches(&p)==238&&pots_read(&p,25,64,255)==30&&pots_read(&p,26,64,255)==126);
 assert(pots_read(&p,25,128,255)==255);
 for(int i=0;i<4;i++)pots_update(&p,(MouseSample){0},true);
 assert(p.x==1&&pots_switches(&p)==255);
 pots_update(&p,s,false);assert(pots_read(&p,25,64,255)==255);
 puts("PASS: router, input ownership, overflow, lease wrap, AMX and 1351");
}

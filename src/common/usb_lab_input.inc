// SPDX-License-Identifier: GPL-3.0-only
// Core 0 only. Never write physical pairing, web input or mapping state.
#include "usb_lab.h"
#include "pico/time.h"
static struct {
    uint8_t usages[32],matrix[32];
    int16_t x,y;
    bool fire,held,moving;
    MouseSample queue[4];
    uint8_t head,count,buttons;
    uint32_t at,moved_at;
} lab;

static bool lab_bit(const uint8_t *bits,unsigned k){return bits[k/8]&(1u<<(k%8));}
static void lab_set(uint8_t *bits,unsigned k,bool down){
    unsigned mask=1u<<(k%8);
    if(down)bits[k/8]|=mask;
    else bits[k/8]&=~mask;
}
static void lab_keys(void){
    bool desired[256]={0};
    keyboard_capture=desired;
    for(unsigned k=4;k<256;k++)if(lab_bit(lab.usages,k))machine_key_sdl(k,true);
    keyboard_capture=NULL;
#if MACHINE_A3000
    desired[112]|=lab.fire; // Select
#endif
    for(unsigned k=0;k<256;k++)if(desired[k]!=lab_bit(lab.matrix,k)){
        lab_set(lab.matrix,k,desired[k]);
        if(!keyboard[k]&&!controller_keys[k]&&!bluetooth_keys[k])machine_key_raw(k,desired[k]);
    }
}
static void lab_release(void){
    memset(lab.usages,0,sizeof lab.usages);
    lab.held=lab.fire=lab.moving=false;
    lab.x=lab.y=lab.buttons=lab.count=lab.head=0;
    lab_keys();
}
static bool lab_joy(void){return lab.x||lab.y||lab.fire;}
static void lab_tick(void){
    if(lab.held && (menu_capture || (uint32_t)(time_us_32()-lab.at)>=1500000u))lab_release();
}
// The frontend checks activity *after* consuming the sample.
bool lab_mouse_active(void){
    if(lab.moving && (uint32_t)(time_us_32()-lab.moved_at)>=100000u)lab.moving=false;
    return lab.count||lab.buttons||lab.moving;
}
void lab_mouse_read(MouseSample *s,bool accept){
    if(!accept){lab.moving=false;lab.count=lab.buttons=0;return;}
    if(lab.count){
        MouseSample in=lab.queue[lab.head++%4];
        lab.count--;
        lab.buttons=in.buttons;
        if(in.x||in.y){lab.moving=true;lab.moved_at=time_us_32();}
        int x=s->x+in.x,y=s->y+in.y;
        s->x=x>32767?32767:x< -32767?-32767:x;
        s->y=y>32767?32767:y< -32767?-32767:y;
    }
    s->buttons|=lab.buttons;
}
// Limit digit count before arithmetic, require exact fields and no suffix.
static bool lab_num(const char **p,int *out,int lo,int hi){
    const char *s=*p;
    if(*s++!=' ')return false;
    bool neg=*s=='-';
    if(neg)s++;
    if(*s<'0'||*s>'9')return false;
    int n=0;
    while(*s>='0'&&*s<='9'){
        n=n*10+*s++-'0';
        if(n>32767)return false;
    }
    if(neg)n=-n;
    *out=n;*p=s;
    return n>=lo&&n<=hi;
}
bool lab_input(const char *s){
    int a,b,c;
    if(!strcmp(s,"release")){lab_release();return true;}
    if(menu_capture)return false;
    if(!strncmp(s,"key ",4)){
        s+=3;
        if(!lab_num(&s,&a,4,255)||!lab_num(&s,&b,0,1)||*s)return false;
        lab_set(lab.usages,a,b);lab_keys();
    }else if(!strncmp(s,"joy ",4)){
        s+=3;
        if(!lab_num(&s,&a,-32767,32767)||!lab_num(&s,&b,-32767,32767)||!lab_num(&s,&c,0,1)||*s)return false;
        lab.x=a;lab.y=b;lab.fire=c;
#if MACHINE_A3000
        lab_keys();
#endif
    }else if(!strncmp(s,"mouse ",6)){
        s+=5;
        if(!lab_num(&s,&a,-4095,4095)||!lab_num(&s,&b,-4095,4095)||!lab_num(&s,&c,0,7)||*s||lab.count==4)return false;
        lab.queue[(lab.head+lab.count++)%4]=(MouseSample){a,b,c};
    }else return false;
    lab.at=time_us_32();lab.held=true;
    return true;
}

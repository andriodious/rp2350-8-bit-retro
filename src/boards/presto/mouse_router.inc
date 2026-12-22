// SPDX-License-Identifier: GPL-3.0-only
// Both input queues and the web command dispatcher run on the frontend core.
// Preserve short clicks between frames. A dropped connection releases its own
// buttons without disturbing a drag on the other device.
static MouseSample browser_queue[8];
static unsigned browser_head, browser_count, browser_buttons, hid_buttons;
static bool browser_live;
static uint32_t browser_at;
static int scale_percent=100, fraction_x, fraction_y;
static bool flip_y;

static bool mouse_number(const char **s,int *n){
    const char *p=*s;
    int sign=*p=='-'?-1:1;
    if(sign<0)p++;
    if(*p<'0'||*p>'9')return false;
    int v=0;
    while(*p>='0'&&*p<='9'){
        v=v*10+*p++-'0';
        if(v>4095)return false;
    }
    *n=v*sign;*s=p;return true;
}
static void browser_reset(void){
    browser_live=false;
    browser_count=browser_buttons=0;
}
bool mouse_browser(const char *args){
    int x,y,b;
    if(!strcmp(args,"release")){browser_reset();return true;}
    bool config=!strncmp(args,"scale ",6);
    if(config)args+=6;
    if(!mouse_number(&args,&x)||*args++!=' '||!mouse_number(&args,&y))return false;
    if(config){
        if(*args||x<25||x>200||(y!=0&&y!=1))return false;
        scale_percent=x;flip_y=y;fraction_x=fraction_y=0;
        return true;
    }
    if(*args++!=' '||!mouse_number(&args,&b)||*args||b<0||b>7)return false;
    if(browser_count==8){browser_reset();return false;}
    browser_queue[(browser_head+browser_count++)%8]=(MouseSample){x,y,b};
    browser_at=now();browser_live=true;
    return true;
}
#if PRESTO_USB_LAB
#include "usb_lab.h"
#endif
bool mouse_active(void){
#if PRESTO_USB_LAB
    if(lab_mouse_active())return true;
#endif
    return browser_live||(connected&&enabled&&valid);}
static int scaled_delta(int d,int *fraction){
    if(!d)return 0;
    int v=d*scale_percent+*fraction;
    *fraction=v%100;
    v/=100;
    return v>32767?32767:v< -32767?-32767:v;
}
static unsigned delivered_buttons;
bool mouse_read(MouseSample *out,bool accept){
    MouseSample hid={0},web={0};
    bool changed=mouse_take(&hid,accept);
    if(changed)hid_buttons=hid.buttons;
    if(!accept||!valid||!enabled)hid_buttons=0;
    if(!accept||(browser_live&&(uint32_t)(now()-browser_at)>=750))browser_reset();
    if(browser_count){
        web=browser_queue[browser_head];browser_head=(browser_head+1)%8;browser_count--;
        browser_buttons=web.buttons;
    }
    if(!accept||!mouse_active())fraction_x=fraction_y=0;
    int dy=hid.y+web.y;
    *out=(MouseSample){scaled_delta(hid.x+web.x,&fraction_x),
                       scaled_delta(flip_y?-dy:dy,&fraction_y),hid_buttons|browser_buttons};
#if PRESTO_USB_LAB
    lab_mouse_read(out,accept);
#endif
    bool edge=delivered_buttons!=out->buttons;
    delivered_buttons=out->buttons;
    return edge||out->x||out->y;
}

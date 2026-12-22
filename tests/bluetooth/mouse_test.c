// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mouse_host.h"
uint32_t test_time;
static const uint8_t desc[]={5,1,9,2,0xa1,1,9,1,0xa1,0,5,9,0x19,1,0x29,3,
 0x15,0,0x25,1,0x95,3,0x75,1,0x81,2,0x95,1,0x75,5,0x81,1,
 5,1,9,48,9,49,0x15,0x81,0x25,127,0x75,8,0x95,2,0x81,6,0xc0,0xc0};
const uint8_t *hid_descriptor_storage_get_descriptor_data(uint16_t c){assert(c==7);return desc;}
uint16_t hid_descriptor_storage_get_descriptor_len(uint16_t c){assert(c==7);return sizeof desc;}
uint8_t hid_host_connect(bd_addr_t a,hid_protocol_mode_t m,uint16_t *c){assert(a[0]==1&&m==HID_PROTOCOL_MODE_REPORT);*c=7;return 0;}
uint8_t hid_host_accept_connection(uint16_t c,hid_protocol_mode_t m){return 0;}
uint8_t hid_host_decline_connection(uint16_t c){return 0;}
void hid_host_disconnect(uint16_t c){assert(c==7);}
int gap_pin_code_response(const bd_addr_t a,const char *p){return 0;}
int gap_pin_code_negative(bd_addr_t a){return 0;}
int gap_ssp_confirmation_response(const bd_addr_t a){return 0;}
int gap_ssp_confirmation_negative(const bd_addr_t a){return 0;}
#include "mouse_host.c"
static bool stored;
static bd_addr_t target={1,2,3,4,5,6};
bool mouse_store_bond(uint8_t a[6],uint8_t k[16],uint8_t *t){if(stored){memcpy(a,target,6);memset(k,9,16);*t=4;}return stored;}
void mouse_store_set_bond(const uint8_t a[6],const uint8_t k[16],uint8_t t){stored=true;}
void mouse_store_forget(void){stored=false;}
bool keyboard_store_bond(uint8_t a[6],uint8_t k[16],uint8_t *t){memset(a,1,6);return true;}
bool controller_store_bond(uint8_t a[6],uint8_t k[16],uint8_t *t){memset(a,2,6);return true;}
static void putkey(bd_addr_t a,link_key_t k,link_key_type_t t){assert(a[0]==1);}
static void delkey(bd_addr_t a){assert(a[0]==1);}
static const btstack_link_key_db_t db={.put_link_key=putkey,.delete_link_key=delkey};
void mouse_packet(int b,int x,int y){
    uint8_t pkt[]={HCI_EVENT_HID_META,9,HID_SUBEVENT_REPORT,7,0,4,0,0xa1,b,x,y};
    assert(mouse_host_event(pkt,sizeof pkt));
}
void mouse_start(void){
    mouse_host_init(&db);
    uint8_t on[]={BTSTACK_EVENT_STATE,1,HCI_STATE_WORKING};
    mouse_host_event(on,sizeof on);
    assert(mouse_host_command("connect 01:01:01:01:01:01",true,&db)==409);
    assert(mouse_host_command("connect 02:02:02:02:02:02",true,&db)==409);
    assert(mouse_host_command("connect 01:02:03:04:05:06",false,&db)==409);
    assert(mouse_host_command("connect 01:02:03:04:05:06",true,&db)==200);
    link_key_t k={9};
    assert(mouse_host_save(target,k,4,&db)&&stored);
    uint8_t op[]={HCI_EVENT_HID_META,13,HID_SUBEVENT_CONNECTION_OPENED,7,0,0,6,5,4,3,2,1,0,0,0};
    assert(mouse_host_event(op,sizeof op)&&connected);
    uint8_t de[]={HCI_EVENT_HID_META,4,HID_SUBEVENT_DESCRIPTOR_AVAILABLE,7,0,0};
    assert(mouse_host_event(de,sizeof de)&&valid);
}
#ifndef DESKTOP_MOUSE
int main(void){
    mouse_start();
    MouseSample s;
    uint8_t other[]={HCI_EVENT_HID_META,9,HID_SUBEVENT_REPORT,8,0,4,0,0xa1,1,9,9};
    assert(!mouse_host_event(other,sizeof other));
    other[3]=7;assert(mouse_host_event(other,10)&&invalid==1);
    other[5]=3;assert(mouse_host_event(other,10)&&invalid==2);
    assert(!mouse_take(&s,true));
    mouse_packet(0,-15,50);mouse_packet(0,3,1);mouse_packet(1,0,0);mouse_packet(0,0,0);
    assert(mouse_take(&s,true)&&s.x==-12&&s.y==51&&!s.buttons);
    assert(mouse_take(&s,true)&&s.buttons==1);
    assert(mouse_take(&s,true)&&!s.buttons);
    for(int i=0;i<100000;i++)mouse_packet(0,-100,100);
    assert(mouse_take(&s,true)&&s.x==-2047&&s.y==2047);
    for(int i=0;i<100;i++)mouse_packet(!(i&1),0,0);
    assert(dropped>0);while(mouse_take(&s,true)){}assert(!s.buttons);
    uint8_t wide[sizeof desc+2]={0x85,5};memcpy(wide+2,desc,sizeof desc);
    wide[sizeof wide-7]=16;
    assert(layout(wide,sizeof wide));
    uint8_t packet[]={0xa1,5,5,0,0xff,0x2c,1};
    report(packet,sizeof packet);assert(mouse_take(&s,true)&&s.x==-256&&s.y==300&&s.buttons==5);
    wide[sizeof wide-3]=2;assert(!layout(wide,sizeof wide));
    uint8_t close[]={HCI_EVENT_HID_META,3,HID_SUBEVENT_CONNECTION_CLOSED,7,0};
    assert(mouse_host_event(close,sizeof close)&&!connected&&mouse_take(&s,true)&&!s.buttons);
    test_time=4000;mouse_host_frame(false);assert(!connecting);
    mouse_host_frame(true);assert(connecting);
    assert(mouse_host_command("forget",true,&db)==200&&!stored);
    link_key_t k={9};mouse_host_save(target,k,4,&db);assert(!stored);
    puts("Mouse HID reports, saturation, buttons, CID, reconnect and forget passed");
    return 0;
}
#endif

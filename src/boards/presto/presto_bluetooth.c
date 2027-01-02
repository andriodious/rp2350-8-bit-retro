/* SDK init hook adapted from Raspberry Pi Pico SDK btstack_cyw43.c.
 * Copyright (c) 2023 Raspberry Pi (Trading) Ltd.
 * SPDX-License-Identifier: BSD-3-Clause
 */
/* Experimental single-controller Classic HID host with project-managed persistence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "btstack.h"
#if BT_KEYBOARD_CLASSIC
#include "keyboard_host.h"
#if BT_MOUSE_CLASSIC
#include "mouse_host.h"
#if BT_MOUSE_BLE
#include "mouse_ble.h"
#include "mouse_bond_store.h"
#endif
#endif
#endif
#if BT_KEYBOARD_DISCOVERY
#include "keyboard_discovery.h"
#endif
#include "classic/btstack_link_key_db_memory.h"
#include "pico/btstack_hci_transport_cyw43.h"
#include "pico/btstack_run_loop_async_context.h"
#include "pico/btstack_cyw43.h"
#include "presto_bluetooth.h"
#include "controller.h"
#include "controller_store.h"
#include "board.h"
#include "sound.h"
#include "nimbus_reconnect.h"
#include "classic_activity.h"
static bool joy_manual;
#include "machine_if.h"
#include "net_if.h"
#include "pico/time.h"

static btstack_link_key_db_t persistent_db;
static const btstack_link_key_db_t *ram_db;
static bool store_error, store_started, reconnect=true;
static uint32_t retry_at;
static unsigned retry_streak;
static unsigned attempts,incoming_count,failures,last_failure,last_failure_phase;
static uint32_t last_failure_ms;
static unsigned startup_events,startup_states,startup_commands,last_startup_event,last_opcode;
static uint32_t startup_ms,last_event_ms;
static int power_result;
static bool start_called;
static uint32_t now_ms(void){return to_ms_since_boot(get_absolute_time());}
static void note_failure(unsigned code,unsigned phase) {
    if(!code)return;
    failures++;last_failure=code;last_failure_phase=phase;last_failure_ms=now_ms();
}
static unsigned machine_index(void) {
#if MACHINE_A3000
    return 4;
#else
    const char *m=machine_name();if(!strcmp(m,"spectrum"))return 3;return !strcmp(m,"master")?0:!strcmp(m,"beeb")?1:2;
#endif
}
static bool preferences_restored, preferences_pending;
static uint32_t preferences_due;
static uint8_t preferences[5];
void presto_preferences_restore(void){
 if(preferences_restored||!store_started)return;
 preferences_restored=true;
 if(!controller_store_get_preferences(machine_index(),preferences))return;
#if WITH_SOUND || MACHINE_A3000
 audio_set(preferences[0],preferences[1]);
#endif
#if WITH_AMBIENT
 board_leds_set(preferences[2],preferences[3],preferences[4]);
#endif
}
void presto_preferences_changed(void){
 if(!store_started)return;
 bool on=false,locks=false;unsigned vol=50,bright=40;
#if WITH_SOUND || MACHINE_A3000
 audio_get(&on,&vol);
#endif
 preferences[0]=on;preferences[1]=vol;
#if WITH_AMBIENT
 board_leds_get(&on,&bright,&locks);
#else
 on=false;
#endif
 preferences[2]=on;preferences[3]=bright;preferences[4]=locks;
 preferences_pending=true;preferences_due=now_ms()+750;
}
void presto_preferences_save(void){
 if(!store_started||!preferences_pending)return;
 controller_store_set_preferences(machine_index(),preferences);preferences_pending=false;
}
bool presto_preferences_flush(void){
 if(!store_started)return true;
 presto_preferences_save();store_error=!controller_store_flush();return !store_error;
}
static bool remembered(bd_addr_t address) {
    link_key_t key;uint8_t type;return controller_store_bond(address,key,&type);
}
static void save_key(bd_addr_t address,link_key_t key,link_key_type_t type) {
#if BT_KEYBOARD_CLASSIC
#if BT_MOUSE_CLASSIC
    if(mouse_host_save(address,key,type,ram_db))return;
#endif
    bd_addr_t old_keyboard; link_key_t old_key; uint8_t old_type;
    bool had_keyboard=keyboard_store_bond(old_keyboard,old_key,&old_type);
    if(keyboard_host_save_key(address,key,type)){
        bd_addr_t a;link_key_t k;uint8_t t;
        if(keyboard_store_bond(a,k,&t)&&!memcmp(a,address,6)&&!memcmp(k,key,16)){
            if(had_keyboard&&memcmp(old_keyboard,address,6))ram_db->delete_link_key(old_keyboard);
            ram_db->put_link_key(address,key,type);
        }
        return;
    }
#endif
    if(!reconnect)return; // Ignore a late pairing result after Disconnect/Forget.
    ram_db->put_link_key(address,key,type);
    controller_store_set_bond(address,key,(uint8_t)type);
}
static void delete_key(bd_addr_t address) {
    bd_addr_t saved;
    ram_db->delete_link_key(address);
#if BT_KEYBOARD_CLASSIC
#if BT_MOUSE_CLASSIC
    if(mouse_host_delete(address))return;
#endif
    if(keyboard_host_delete_key(address))return;
#endif
    if(remembered(saved)&&!memcmp(saved,address,6))controller_store_forget();
}
/* Supply the SDK init hook, deliberately without the SDK flash TLV backend. */
bool btstack_cyw43_init(async_context_t *context) {
    btstack_memory_init();
    btstack_run_loop_init(btstack_run_loop_async_context_get_instance(context));
    hci_init(hci_transport_cyw43_instance(), NULL);
    controller_store_init();store_started=true;
    ram_db=btstack_link_key_db_memory_instance();persistent_db=*ram_db;
    persistent_db.put_link_key=save_key;persistent_db.delete_link_key=delete_key;
    hci_set_link_key_db(&persistent_db);
    bd_addr_t address;link_key_t key;uint8_t type;
    if(controller_store_bond(address,key,&type))ram_db->put_link_key(address,key,(link_key_type_t)type);
#if BT_KEYBOARD_CLASSIC
    if(keyboard_store_bond(address,key,&type))ram_db->put_link_key(address,key,(link_key_type_t)type);
    keyboard_host_init();
#if BT_MOUSE_CLASSIC
    mouse_host_init(ram_db);
#endif
    uint8_t keyboard_map[64];keyboard_store_get_map(machine_index(),keyboard_map);controller_keyboard_map_set(keyboard_map);
#endif
    int32_t cfg[19];
    if(controller_store_get_config(machine_index(),cfg)) {
        char text[256];size_t n=0;
        for(int i=0;i<19;i++)n+=snprintf(text+n,sizeof text-n,"%s%ld",i?" ":"",(long)cfg[i]);
        controller_config(text);
    }
    return true;
}
void btstack_cyw43_deinit(async_context_t *context) {
    (void)context;
    hci_power_control(HCI_POWER_OFF);
    hci_close();
    btstack_run_loop_async_context_deinit();
    btstack_run_loop_deinit();
    btstack_memory_deinit();
}
#if BT_KEYBOARD_CLASSIC
#if BT_MOUSE_CLASSIC && MACHINE_A3000
#include "arc_bt_memory.h"
#define descriptor (*(uint8_t (*)[ARC_HID_BYTES])(board_psram()+ARC_HID_OFFSET))
#elif PRESTO_MOUSE_POOL
#include "mouse_pool.h"
#define descriptor (*(uint8_t (*)[MOUSE_HID_SIZE])mouse_pool())
#elif BT_MOUSE_CLASSIC
static uint8_t descriptor[3072];
#else
static uint8_t descriptor[2048];
#endif
#else
static uint8_t descriptor[1024];
#endif
static bd_addr_t devices[8], selected;
static unsigned count, reports, fields;
static char names[8][40];
static uint16_t cid;
static bool ready, scanning, connecting, connected, descriptor_ready;
static uint32_t joy_scan_id,joy_deadline;
static bool joy_truncated,joy_choices;
enum { JOY_RESULTS_MS=120000, JOY_INQUIRY_MS=15000, JOY_CHOICE_MS=8000, PICK_STOP_MS=3000 };
static struct {
    uint32_t id,deadline;
    bd_addr_t address;
    bool keyboard;
} pending_pick;
static unsigned error;
static int32_t axes[4], buttons[8], hat, menu, dpad[4];
static int16_t normalized[4];
static int32_t hat_min;static bool has_hat;
static void publish_input(void) {
    unsigned bits=0;
    for(int i=0;i<4;i++)if(dpad[i])bits|=1u<<(i==2?3:i==3?2:i);
    if(has_hat) {
        int h=hat-hat_min;
        static const unsigned dirs[8]={1,9,8,10,2,6,4,5};
        if(h>=0&&h<8)bits|=dirs[h];
    }
    controller_input(connected&&descriptor_ready,normalized,bits,buttons,menu!=0);
}
static btstack_packet_callback_registration_t registration;
static void clear_input(void) {
    memset(normalized,0,sizeof normalized);has_hat=false;
    memset(axes,0,sizeof axes); memset(buttons,0,sizeof buttons); hat=menu=0; memset(dpad,0,sizeof dpad);
    publish_input();
}
static void report(const uint8_t *data, uint16_t len) {
    if (!descriptor_ready || len < 2 || data[0]!=0xa1) return;
    btstack_hid_parser_t parser;
    btstack_hid_parser_init(&parser, hid_descriptor_storage_get_descriptor_data(cid),
        hid_descriptor_storage_get_descriptor_len(cid), HID_REPORT_TYPE_INPUT, data+1,len-1);
    /* Preserve other report IDs' fields; every reported field overwrites its old value. */
    fields=0;
    while(btstack_hid_parser_has_more(&parser)) {
        uint16_t page,usage; int32_t value;
        /* Reject truncated/oversized fields before the SDK parser reads them. */
        const btstack_hid_usage_item_t *item=&parser.descriptor_usage_item;
        unsigned end=item->bit_pos+item->size+(item->report_id!=HID_REPORT_ID_UNDEFINED?8:0);
        if(!item->size||item->size>31||end>(unsigned)(len-1)*8){clear_input();return;}
        int32_t lo=parser.usage_iterator.global_logical_minimum;
        int32_t hi=parser.usage_iterator.global_logical_maximum;
        btstack_hid_parser_get_field(&parser,&page,&usage,&value); fields++;
        if(page==1) {
            int index=usage==0x30?0:usage==0x31?1:usage==0x32?2:usage==0x35?3:-1;
            if(index>=0)normalized[index]=controller_normalize(value,lo,hi);
        }
        if(page==1) {
            if(usage==0x30) axes[0]=value;
            if(usage==0x31) axes[1]=value;
            if(usage==0x32) axes[2]=value;
            if(usage==0x35) axes[3]=value;
            if(usage==0x39){hat=value;hat_min=lo;has_hat=true;}
            if(usage>=0x90 && usage<=0x93) dpad[usage-0x90]=value;
        }
        if(page==9 && usage>=1 && usage<=8) buttons[usage-1]=value;
        if(page==12 && usage==0x223) menu=value;
    }
    reports++;publish_input();
}
static void event(uint8_t type,uint16_t channel,uint8_t *p,uint16_t size) {
    (void)channel;(void)size;
    if(type!=HCI_EVENT_PACKET)return;
#if BT_KEYBOARD_DISCOVERY
    if(keyboard_discovery_event(p,size))return;
#endif
#if BT_KEYBOARD_CLASSIC
#if BT_MOUSE_CLASSIC
    if(mouse_host_event(p,size))return;
#endif
    if(keyboard_host_event(p,size))return;
#endif
    startup_events++;last_startup_event=hci_event_packet_get_type(p);last_event_ms=now_ms();
    if(last_startup_event==HCI_EVENT_COMMAND_COMPLETE){startup_commands++;last_opcode=hci_event_command_complete_get_command_opcode(p);}
    bd_addr_t addr;
    switch(hci_event_packet_get_type(p)) {
    case BTSTACK_EVENT_STATE:
        startup_states++;
        ready=btstack_event_state_get_state(p)==HCI_STATE_WORKING;
        if(ready){retry_streak=0;retry_at=now_ms()+RECONNECT_LISTEN_MS;}
        else {connected=false;clear_input();}
        break;
    case GAP_EVENT_INQUIRY_RESULT:{
        // Keyboard inquiry can still emit late results after cancellation.
        if(!scanning || size<27 || p[1]<25 || p[1]+2u>size)return;
        gap_event_inquiry_result_get_bd_addr(p,addr);
        static const bd_addr_t zero={0};
        if(!memcmp(addr,zero,6))return;
        unsigned i=0;
        while(i<count && memcmp(addr,devices[i],6))i++;
        if(i==count){
            if(count==8){joy_truncated=true;return;}
            memcpy(devices[count],addr,6);names[count++][0]=0;
        }
        if(!names[i][0]){
            if(gap_event_inquiry_result_get_name_available(p)) {
                unsigned n=gap_event_inquiry_result_get_name_len(p);
                if(n>p[1]+2u-27u)return;
                if(n>39)n=39;
                const uint8_t *name=gap_event_inquiry_result_get_name(p);
                for(unsigned j=0;j<n;j++)names[i][j]=(name[j]>=32 && name[j]<127 && name[j]!='"' && name[j]!='\\')?name[j]:'_';
                names[i][n]=0;
            }
        }
        break;
    }
    case GAP_EVENT_INQUIRY_COMPLETE:
        if(scanning){
            scanning=false;
            error=size<3?255:gap_event_inquiry_complete_get_status(p);
            if(error){count=0;joy_truncated=false;}
            joy_choices=count!=0;
            joy_deadline=now_ms()+JOY_RESULTS_MS;
        }
        break;
    case HCI_EVENT_PIN_CODE_REQUEST:
        hci_event_pin_code_request_get_bd_addr(p,addr);
        if(connecting && !memcmp(addr,selected,6))gap_pin_code_response(addr,"0000");
        else gap_pin_code_negative(addr);
        break;
    case HCI_EVENT_USER_CONFIRMATION_REQUEST:
        hci_event_user_confirmation_request_get_bd_addr(p,addr);
        if(connecting && !memcmp(addr,selected,6))gap_ssp_confirmation_response(addr);
        else gap_ssp_confirmation_negative(addr);
        break;
    case HCI_EVENT_HID_META:
        switch(hci_event_hid_meta_get_subevent_code(p)) {
        case HID_SUBEVENT_INCOMING_CONNECTION: {
            bd_addr_t saved;
            hid_subevent_incoming_connection_get_address(p,addr);
            if(reconnect&&!connected&&!connecting&&remembered(saved)&&!memcmp(saved,addr,6)) {
                memcpy(selected,addr,6);connecting=true;incoming_count++;
                cid=hid_subevent_incoming_connection_get_hid_cid(p);
                hid_host_accept_connection(cid,HID_PROTOCOL_MODE_REPORT);
            } else hid_host_decline_connection(hid_subevent_incoming_connection_get_hid_cid(p));
            break;
        }
        case HID_SUBEVENT_CONNECTION_OPENED:
            error=hid_subevent_connection_opened_get_status(p); connecting=false;
            joy_manual=false;
            connected=error==0; descriptor_ready=false;
            if(error){note_failure(error,2);retry_at=nimbus_failed_deadline(&retry_streak,now_ms());}
            else retry_streak=0;
            cid=connected?hid_subevent_connection_opened_get_hid_cid(p):0;
            clear_input();break;
        case HID_SUBEVENT_DESCRIPTOR_AVAILABLE:
            if(hid_subevent_descriptor_available_get_hid_cid(p)!=cid)break;
            error=hid_subevent_descriptor_available_get_status(p); descriptor_ready=error==0;note_failure(error,3);break;
        case HID_SUBEVENT_REPORT: if(hid_subevent_report_get_hid_cid(p)!=cid)break;report(hid_subevent_report_get_report(p),hid_subevent_report_get_report_len(p));break;
        case HID_SUBEVENT_CONNECTION_CLOSED:
            if(hid_subevent_connection_closed_get_hid_cid(p)!=cid)break;
            // A real disconnection starts a fresh quick recovery window. A
            // failed-open cleanup must not erase its backoff deadline.
            if(connected){retry_streak=0;retry_at=now_ms()+RECONNECT_LISTEN_MS;}
            cid=0;connected=connecting=descriptor_ready=false;clear_input();break;
        }
    }
}
void presto_bluetooth_start(void) {
    start_called=true;startup_ms=now_ms();
    l2cap_init();
#if BT_MOUSE_BLE
    mouse_ble_init();
#endif
    hid_host_init(descriptor,sizeof descriptor); hid_host_register_packet_handler(event);
    registration.callback=event; hci_add_event_handler(&registration);
    gap_set_local_name("Presto Nimbus test");
    // Experimental: 4096 * 0.625 ms = 2.56 s per outgoing page attempt.
    // Keep retry spacing and incoming acceptance unchanged; test switch recovery.
    gap_set_page_timeout(0x1000);
    gap_ssp_set_io_capability(SSP_IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    gap_ssp_set_auto_accept(0);
    bd_addr_t saved;
    gap_discoverable_control(0); bool allow_incoming=remembered(saved);
#if BT_KEYBOARD_CLASSIC
    link_key_t keyboard_key;uint8_t keyboard_type;allow_incoming|=keyboard_store_bond(saved,keyboard_key,&keyboard_type);
#endif
#if BT_MOUSE_CLASSIC
    allow_incoming |= mouse_host_saved();
#endif
    gap_connectable_control(allow_incoming);
    gap_set_default_link_policy_settings(LM_LINK_POLICY_ENABLE_SNIFF_MODE|LM_LINK_POLICY_ENABLE_ROLE_SWITCH);
    power_result=hci_power_control(HCI_POWER_ON);
}
static int run_command(const char *s) {
    if(!strncmp(s,"config ",7)) {
        if(!store_started)return 503;
        int result=controller_config(s+7);if(result!=200)return result;
        int32_t cfg[19];controller_get_config(cfg);controller_store_set_config(machine_index(),cfg);
        store_error=!controller_store_flush();return store_error?500:200;
    }
#if BT_MOUSE_BLE
    char picked[32];
    if(!strncmp(s,"mouse pick",10)){
        if(s[10]!=' ')return 400;
        bool available=ready&&!scanning&&!connecting&&!keyboard_host_busy()&&
            !mouse_host_busy()&&!mouse_ble_active()&&net_bluetooth_ready();
        int result=mouse_discovery_pick(s+11,available,picked);
        if(result!=200)return result;
        s=picked; // Share all the ownership and connection checks with touch.
    }
#endif
    if(!ready)return 503;
#if BT_KEYBOARD_CLASSIC
    if(!strncmp(s,"keyboard map ",13)||!strncmp(s,"keyboard unmap ",15)){
        bool remove=!strncmp(s,"keyboard unmap ",15);unsigned source,target=0;char extra;
        if(remove){if(sscanf(s+15,"%u %c",&source,&extra)!=1)return 400;}
        else if(sscanf(s+13,"%u %u %c",&source,&target,&extra)!=2)return 400;
        if(source<4||source>255||target>127)return 400;
        uint8_t map[64];controller_keyboard_map_get(map);unsigned slot=64;
        for(unsigned i=0;i<64;i+=2)if(map[i]==source){slot=i;break;}
        if(slot==64&&!remove)for(unsigned i=0;i<64;i+=2)if(!map[i]){slot=i;break;}
        if(slot==64)return remove?404:409;
        map[slot]=remove?0:source;map[slot+1]=remove?0:target;
        keyboard_store_set_map(machine_index(),map);
        store_error=!controller_store_flush();if(store_error)return 500;
        controller_keyboard_map_set(map);keyboard_host_command("capture-cancel",false);return 200;
    }
#if BT_MOUSE_CLASSIC
#if BT_MOUSE_BLE
    if(!strcmp(s,"mouse scan")){
        if(scanning||connecting||keyboard_host_busy()||mouse_host_busy()||
           mouse_ble_active()||keyboard_discovery_busy()||!net_bluetooth_ready())return 409;
        return mouse_discovery_start();
    }
#endif
    if(!strncmp(s,"mouse ",6)){
        bd_addr_t target;
        if(!strncmp(s+6,"connect ",8)&&sscanf_bd_addr(s+14,target)&&
           ((connected||connecting)&&!memcmp(target,selected,6)))return 409;
        int result=mouse_host_command(s+6,!scanning&&!connecting&&!keyboard_host_busy()&&
            !keyboard_discovery_busy()&&net_bluetooth_ready(),ram_db);
        if(result==200)gap_connectable_control(1);
        return result;
    }
    if(mouse_host_busy())return 409;
    if(!strncmp(s,"keyboard connect ",17)){
        bd_addr_t a;if(sscanf_bd_addr(s+17,a)&&mouse_host_owns(a))return 409;
    }
#endif
    if(!strncmp(s,"keyboard ",9)){
        bool available=!scanning&&!connecting&&net_bluetooth_ready();
#if BT_KEYBOARD_DISCOVERY
        available &= !keyboard_discovery_busy();
#endif
        if(!strcmp(s+9,"forget")){bd_addr_t a;link_key_t k;uint8_t t;if(keyboard_store_bond(a,k,&t))ram_db->delete_link_key(a);}
        int result=keyboard_host_command(s+9,available);
        if(result==200)gap_connectable_control(1);
        return result;
    }
    if(keyboard_host_busy())return 409;
#endif
#if BT_KEYBOARD_DISCOVERY
    if(!strcmp(s,"keyboard-stop")){keyboard_discovery_stop();return 200;}
    if(!strcmp(s,"keyboard-scan")){
        if(scanning||connecting||!net_bluetooth_ready())return 409;
        return keyboard_discovery_start();
    }
    if(keyboard_discovery_busy())return 409;
#endif
    if(!strcmp(s,"reconnect")) {
        bd_addr_t saved;if(!remembered(saved))return 404;
        // Repeated clicks must neither restart an attempt nor postpone its deadline.
        if(!scanning&&!connecting&&!connected&&!cid)joy_manual=true;
        retry_at=nimbus_manual_deadline(reconnect,scanning||connecting||connected||cid,
            &retry_streak,now_ms(),retry_at);
        reconnect=true;gap_connectable_control(1);return 200;
    }
    if(!strcmp(s,"forget")) {
        reconnect=false;
#if BT_KEYBOARD_CLASSIC
        gap_connectable_control(1); // Keyboard has independent incoming acceptance.
#else
        gap_connectable_control(0);
#endif
        if(cid)hid_host_disconnect(cid);
        connected=false;descriptor_ready=false;clear_input();
        bd_addr_t saved;if(remembered(saved))ram_db->delete_link_key(saved);
        controller_store_forget();store_error=!controller_store_flush();return store_error?500:200;
    }
    if(!strcmp(s,"stop-scan")) {
        if(!scanning)return 200;
        // Keep scan ownership until the inquiry-complete event arrives.
        return gap_inquiry_stop()?500:200;
    }
    if(!strcmp(s,"scan")) {
        if(scanning||connecting||connected||!net_bluetooth_ready())return 409;
        reconnect=false;count=0;joy_truncated=joy_choices=false;
        if(++joy_scan_id==0)++joy_scan_id;
        joy_deadline=now_ms()+JOY_INQUIRY_MS;
        error=gap_inquiry_start(8);scanning=error==0;return error?500:200;
    }
    if(!strcmp(s,"disconnect")) {
        reconnect=false;
#if BT_KEYBOARD_CLASSIC
        gap_connectable_control(1); // Keyboard has independent incoming acceptance.
#else
        gap_connectable_control(0);
#endif
        if(scanning)gap_inquiry_stop();
        if(cid)hid_host_disconnect(cid);
        connected=false;descriptor_ready=false;
        clear_input();return 200;
    }
    if(!strncmp(s,"connect ",8)) {
        char *end; long i=strtol(s+8,&end,10);
        if(end==s+8||*end||i<0||(unsigned)i>=count)return 400;
        if(scanning||connecting||connected||!net_bluetooth_ready())return 409;
#if BT_KEYBOARD_CLASSIC
        bd_addr_t ka;link_key_t kk;uint8_t kt;
#if BT_MOUSE_CLASSIC
        if(mouse_host_owns(devices[i]))return 409;
#endif
        if(keyboard_store_bond(ka,kk,&kt)&&!memcmp(ka,devices[i],6))return 409;
#endif
        reconnect=true;gap_connectable_control(1);
        memcpy(selected,devices[i],6); retry_streak=0;connecting=true;
        attempts++;error=hid_host_connect(selected,HID_PROTOCOL_MODE_REPORT,&cid);
        if(error){connecting=false;cid=0;note_failure(error,1);retry_at=nimbus_failed_deadline(&retry_streak,now_ms());}
        return error?500:200;
    }
    return 400;
}
// Resolve a Classic selection twice. Controller indices belong only to a single
// inquiry, and late keyboard reports can replace entries in the bounded list.
static int classic_target(bool keyboard,uint32_t id,const bd_addr_t a,char command[40]){
    if(keyboard){
#if BT_KEYBOARD_DISCOVERY && BT_KEYBOARD_CLASSIC
        if(!keyboard_discovery_matches(id,a))return 404;
        if(scanning)return 409;
        bd_addr_t saved;
        if(remembered(saved)&&!memcmp(saved,a,6))return 409;
        bluetooth_setup_state_t k;
        keyboard_host_setup_state(&k);
        if(k.connected)return 409;
        snprintf(command,40,"keyboard connect %s",bd_addr_to_str(a));
#else
        return 404;
#endif
    }else{
        if(id!=joy_scan_id || (int32_t)(now_ms()-joy_deadline)>=0)return 404;
        unsigned i=0;
        while(i<count && memcmp(devices[i],a,6))i++;
        if(i==count)return 404;
        if(connected||cid)return 409;
#if BT_KEYBOARD_DISCOVERY
        if(keyboard_discovery_busy())return 409;
#endif
#if BT_KEYBOARD_CLASSIC
        bd_addr_t saved;link_key_t key;uint8_t type;
        if(keyboard_store_bond(saved,key,&type)&&!memcmp(saved,a,6))return 409;
#endif
        snprintf(command,40,"connect %u",i);
    }
#if BT_MOUSE_CLASSIC
    if(mouse_host_busy()||mouse_host_owns(a))return 409;
#endif
#if BT_KEYBOARD_CLASSIC
    if(keyboard_host_busy())return 409;
#endif
    if(!ready||connecting||!net_bluetooth_ready())return 409;
    return 200;
}

static bool classic_inquiry(void){
#if BT_KEYBOARD_DISCOVERY
    if(keyboard_discovery_busy())return true;
#endif
    return scanning;
}

static int classic_pick(bool keyboard,const char *s){
    uint32_t id=0;
    if(*s<'1'||*s>'9')return 400;
    while(*s>='0'&&*s<='9'){
        unsigned d=*s++-'0';
        if(id>(UINT32_MAX-d)/10u)return 400;
        id=10*id+d;
    }
    if(*s++!=' '||strlen(s)!=17)return 400;
    for(unsigned i=2;i<17;i+=3)if(s[i]!=':')return 400;
    bd_addr_t a;
    static const bd_addr_t zero={0};
    if(!sscanf_bd_addr(s,a)||!memcmp(a,zero,6))return 400;
    char command[40];
    int result=classic_target(keyboard,id,a,command);
    if(result!=200)return result;
    if(classic_inquiry()){
        // BTstack can emit completion before returning or asynchronously.
        // Queue only a validated identity. Never initiate HID from a callback.
        if(gap_inquiry_stop())return 500;
        if(classic_inquiry()){
            pending_pick.id=id;pending_pick.keyboard=keyboard;
            pending_pick.deadline=now_ms()+PICK_STOP_MS;
            memcpy(pending_pick.address,a,6);
            return 200;
        }
        result=classic_target(keyboard,id,a,command);
        if(result!=200)return result;
    }
    return run_command(command);
}

int presto_bluetooth_command(const char *s){
    if(pending_pick.id){
        bool cancel=pending_pick.keyboard?
            (!strcmp(s,"keyboard disconnect")||!strcmp(s,"keyboard forget")||!strcmp(s,"keyboard-stop")):
            (!strcmp(s,"disconnect")||!strcmp(s,"forget")||!strcmp(s,"stop-scan"));
        if(!cancel)return 409;
        pending_pick.id=0;
        if(!strcmp(s,"keyboard-stop")||!strcmp(s,"stop-scan"))return 200;
    }
    if(!strncmp(s,"keyboard pick ",14))return classic_pick(true,s+14);
    if(!strncmp(s,"joystick pick ",14))return classic_pick(false,s+14);
    int result=run_command(s);
    if(result==200 && (!strcmp(s,"reconnect")||!strcmp(s,"keyboard reconnect")||!strcmp(s,"mouse reconnect"))){
        // A deliberate reconnect overrides a result-selection grace period.
        joy_choices=false;
#if BT_KEYBOARD_DISCOVERY
        keyboard_discovery_release_choice();
#endif
    }
    return result;
}

static bool joy_choosing(void){
    return joy_choices && (int32_t)(joy_deadline-now_ms())>JOY_RESULTS_MS-JOY_CHOICE_MS;
}
static void classic_pick_frame(void){
    if(pending_pick.id){
        if((int32_t)(now_ms()-pending_pick.deadline)>=0)pending_pick.id=0;
        else if(!classic_inquiry()){
            char command[40];
            int result=classic_target(pending_pick.keyboard,pending_pick.id,pending_pick.address,command);
            pending_pick.id=0;
            if(result==200)run_command(command);
        }
    }
    if((scanning||count)&&(int32_t)(now_ms()-joy_deadline)>=0){
        // A lost completion must release the radio but never start a late page.
        if(scanning)gap_inquiry_stop();
        scanning=false;count=0;joy_truncated=joy_choices=false;
    }
}
static void bluetooth_frame(bool save) {
    if(!store_started)return;
    if(save&&preferences_pending&&(int32_t)(now_ms()-preferences_due)>=0)presto_preferences_save();
    /* Never erase flash from a BTstack callback. Do not repeatedly retry failed writes. */
    if(save&&controller_store_pending()&&!store_error)store_error=!controller_store_flush();
#if BT_MOUSE_BLE
    if(save&&mouse_bond_pending())mouse_bond_flush();
#endif
#if BT_KEYBOARD_DISCOVERY
    keyboard_discovery_frame();
    bool hold_retries=keyboard_discovery_busy()||keyboard_discovery_choosing()||joy_choosing();
#if BT_MOUSE_CLASSIC
    mouse_host_frame(net_bluetooth_ready()&&!connecting&&!scanning&&
        !keyboard_host_busy()&&!hold_retries);
    if(mouse_host_busy()){keyboard_host_frame(false,save);return;}
#endif
    if(hold_retries){
#if BT_KEYBOARD_CLASSIC
        keyboard_host_frame(false,save);
#endif
        return;
    }
#else
    if(joy_choosing()){
#if BT_KEYBOARD_CLASSIC
        keyboard_host_frame(false,save);
#endif
        return;
    }
#endif
#if BT_KEYBOARD_CLASSIC
    keyboard_host_frame(net_bluetooth_ready()&&!scanning&&!connecting,save);
    if(keyboard_host_busy())return;
#endif
    uint32_t now=now_ms();
    // Wi-Fi joins asynchronously. Do not page an absent controller while the
    // shared radio is initially scanning/associating or waiting for DHCP.
    // Failure/timeout releases both devices for offline use. Incoming links
    // remain enabled; no retry deadline or failure count changes while waiting.
    if(!net_bluetooth_ready())return;
    if(!nimbus_retry_due(ready,reconnect,scanning||connecting||connected||cid,now,retry_at))return;
    if(!remembered(selected))return;
    if(classic_defer(now,retry_at,presto_http_age_ms(),joy_manual,45000u,retry_streak))return;
    joy_manual=false;
    connecting=true;attempts++;
    error=hid_host_connect(selected,HID_PROTOCOL_MODE_REPORT,&cid);
    if(error){connecting=false;cid=0;note_failure(error,1);retry_at=nimbus_failed_deadline(&retry_streak,now);}
}
void presto_bluetooth_frame(void) { classic_pick_frame();bluetooth_frame(true); }
// Core 1 may not yet be ready for flash lockout during startup. Defer bond writes.
void presto_bluetooth_boot_poll(void) { bluetooth_frame(false); }
const char *presto_bluetooth_boot_status(void) {
    bd_addr_t saved;
    if (connected && descriptor_ready) return "CONNECTED";
    if(power_result)return "FAILED";
    if (connected || connecting) return "CONNECTING";
    if (!store_started) return "NOT STARTED";
    if (!remembered(saved)) return "NOT CONFIGURED";
    if (!reconnect) return "DISCONNECTED";
    if (!net_bluetooth_ready()) return "WAITING FOR WIFI";
    return "WAITING TO CONNECT";
}

void presto_bluetooth_prepare_restart(void) {
    pending_pick.id=0;
    if(!store_started)return;
    presto_preferences_save();
#if BT_KEYBOARD_DISCOVERY
    keyboard_discovery_stop();
#if BT_MOUSE_CLASSIC
    mouse_host_command("disconnect",false,ram_db);
#endif
#endif
#if BT_KEYBOARD_CLASSIC
    keyboard_host_command("disconnect",false);keyboard_host_frame(false,true);
#endif
    reconnect=false;gap_connectable_control(0);
    connected=false;descriptor_ready=false;clear_input();controller_frame();
    if(controller_store_pending())store_error=!controller_store_flush();
#if BT_MOUSE_BLE
    mouse_bond_flush();
#endif
    // BTstack closes ACL links before powering down the radio. Poll until OFF.
    hci_power_control(HCI_POWER_OFF);
}
bool presto_bluetooth_restart_done(void) {
    return !store_started||hci_get_state()==HCI_STATE_OFF;
}
void presto_bluetooth_json(char *out,size_t size) {
    bd_addr_t saved;bool bonded=remembered(saved);
    int32_t remaining=(int32_t)(retry_at-now_ms());
    unsigned wait_ms=reconnect&&bonded&&!connecting&&!connected&&remaining>0?(unsigned)remaining:0;
    char config[160];controller_json(config,sizeof config);
    char list[768];size_t used=0;list[0]=0;
    for(unsigned i=0;i<count;i++)used+=snprintf(list+used,sizeof list-used,"%s\"%s %s\"",i?",":"",bd_addr_to_str(devices[i]),names[i]);
    snprintf(out,size,",\"bluetooth\":{\"address\":\"%s\",\"build\":8,\"scan_id\":%lu,\"truncated\":%s,\"page_timeout_ms\":2560,\"wifi_wait\":%s,\"retry_streak\":%u,\"last_failure\":%u,\"last_failure_phase\":%u,\"last_failure_ms\":%lu,\"reconnect_enabled\":%s,\"retry_ms\":%u,\"attempts\":%u,\"incoming\":%u,\"failures\":%u,\"remembered\":%s,\"save_error\":%s,\"save_pending\":%s,\"config\":[%s],\"normalized\":[%d,%d,%d,%d],\"state\":\"%s\",\"error\":%u,\"descriptor\":%s,\"reports\":%u,\"fields\":%u,\"devices\":[%s],\"axes\":[%ld,%ld,%ld,%ld],\"buttons\":[%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld],\"hat\":%ld,\"menu\":%ld,\"dpad\":[%ld,%ld,%ld,%ld]}",
        connected?bd_addr_to_str(selected):"",(unsigned long)joy_scan_id,joy_truncated?"true":"false",(reconnect&&!connected&&!net_bluetooth_ready())?"true":"false",retry_streak,last_failure,last_failure_phase,(unsigned long)last_failure_ms,reconnect?"true":"false",wait_ms,attempts,incoming_count,failures,bonded?"true":"false",store_error?"true":"false",controller_store_pending()?"true":"false",config,normalized[0],normalized[1],normalized[2],normalized[3],!ready?"starting":connected?"connected":connecting?"connecting":scanning?"scanning":"idle",error,descriptor_ready?"true":"false",reports,fields,list,
        (long)axes[0],(long)axes[1],(long)axes[2],(long)axes[3],(long)buttons[0],(long)buttons[1],(long)buttons[2],(long)buttons[3],(long)buttons[4],(long)buttons[5],(long)buttons[6],(long)buttons[7],(long)hat,(long)menu,(long)dpad[0],(long)dpad[1],(long)dpad[2],(long)dpad[3]);
#if BT_KEYBOARD_DISCOVERY
    size_t keyboard_n=strlen(out);
    if(keyboard_n<size)snprintf(out+keyboard_n,size-keyboard_n,",\"keyboard_discovery\":true");
#endif
#if BT_KEYBOARD_CLASSIC
#if BT_MOUSE_CLASSIC
    size_t mn=strlen(out);if(mn<size)mouse_host_json(out+mn,size-mn);
#endif
    size_t host_n=strlen(out);if(host_n<size)keyboard_host_json(out+host_n,size-host_n);
    uint8_t map[64];controller_keyboard_map_get(map);
    size_t map_n=strlen(out);if(map_n<size)snprintf(out+map_n,size-map_n,",\"keyboard_mappings\":[");
    bool comma=false;for(unsigned i=0;i<64;i+=2)if(map[i]){
        map_n=strlen(out);if(map_n<size)snprintf(out+map_n,size-map_n,"%s[%u,%u]",comma?",":"",map[i],map[i+1]);comma=true;
    }
    map_n=strlen(out);if(map_n<size)snprintf(out+map_n,size-map_n,"]");
#endif
#if MACHINE_SPECTRUM
    size_t n=strlen(out);
    if(n<size)snprintf(out+n,size-n,",\"bluetooth_startup\":{\"called\":%s,\"store_started\":%s,\"ready\":%s,\"power_result\":%d,\"hci_state\":%u,\"start_ms\":%lu,\"last_event_ms\":%lu,\"events\":%u,\"state_events\":%u,\"commands\":%u,\"last_event\":%u,\"last_opcode\":%u}",start_called?"true":"false",store_started?"true":"false",ready?"true":"false",power_result,store_started?(unsigned)hci_get_state():0,(unsigned long)startup_ms,(unsigned long)last_event_ms,startup_events,startup_states,startup_commands,last_startup_event,last_opcode);
#endif

}

const char *presto_keyboard_boot_status(void) {
#if BT_KEYBOARD_CLASSIC
 if(power_result)return "FAILED";
 const char *status=keyboard_host_boot_status();
 if(!strcmp(status,"WAITING TO CONNECT")&&!net_bluetooth_ready())return "WAITING FOR WIFI";
 return status;
#else
 return "DISABLED IN BUILD";
#endif
}

void presto_bluetooth_setup_state(bool keyboard,bluetooth_setup_state_t *out) {
 memset(out,0,sizeof *out);
#if BT_KEYBOARD_CLASSIC
 if(keyboard){
  keyboard_host_setup_state(out);
#if BT_KEYBOARD_DISCOVERY
  out->scanning=keyboard_discovery_busy();out->devices=keyboard_discovery_count();
#if BT_MOUSE_BLE
  if(mouse_discovery_results())out->devices=0;
#endif
#endif
  return;
 }
#endif
 bd_addr_t saved;out->remembered=remembered(saved);
 if(connected||connecting)snprintf(out->address,sizeof out->address,"%s",bd_addr_to_str(selected));
 else if(out->remembered)snprintf(out->address,sizeof out->address,"%s",bd_addr_to_str(saved));
 out->reports=reports;out->scanning=scanning;out->devices=count;out->connected=connected;out->connecting=connecting;out->reconnect=reconnect;
}
bool presto_bluetooth_setup_device(bool keyboard,unsigned index,bluetooth_setup_device_t *out) {
#if BT_KEYBOARD_DISCOVERY
 if(keyboard)return keyboard_discovery_device(index,out);
#endif
 if(keyboard||index>=count)return false;
 out->scan_id=joy_scan_id;out->route=2;
#if BT_MOUSE_BLE
 out->ble=false;
#endif
 snprintf(out->address,sizeof out->address,"%s",bd_addr_to_str(devices[index]));
 snprintf(out->name,sizeof out->name,"%s",names[index]);return true;
}

#if BT_MOUSE_CLASSIC
const char *presto_mouse_boot_status(void){
    if(power_result)return "FAILED";
    if(!store_started)return "NOT STARTED";
    const char *status=mouse_host_boot_status();
#if BT_MOUSE_BLE
    // The Classic store opens before the Wi-Fi gate. The BLE bond is read
    // later by mouse_ble_init(), once Bluetooth startup has begun.
    if(!start_called&&!strcmp(status,"NOT CONFIGURED"))return "STARTING";
#endif
    if(!strcmp(status,"WAITING TO CONNECT")&&!net_bluetooth_ready())return "WAITING FOR WIFI";
    return status;
}
void presto_mouse_setup_state(bluetooth_setup_state_t *out){
    mouse_host_state(out);
    out->scanning=keyboard_discovery_busy();
    out->devices=keyboard_discovery_count();
#if BT_MOUSE_BLE
    if(!mouse_discovery_results())out->devices=0;
#endif
}
#endif

#ifdef A3000_ELITE_LINK
#include "config.h"
#ifdef LINK_STATUS
extern unsigned board_touch(unsigned *,unsigned *);
#ifdef LINK_SCORE
#include "score/tap.h"
#endif
#ifdef LINK_SOUND
#include "score/sound.h"
extern bool link_status_visible(void);
#endif
static uint8_t taps,presses;
void link_keys(void){
 static bool down,held;
 static uint32_t next,release;
 bool key=connected&&descriptor_ready&&menu;
 if(key&&!down)presses++;
 down=key;
 uint32_t now=to_ms_since_boot(get_absolute_time());
 if((int32_t)(now-next)<0)return;
 next=now+12;
 unsigned x,y;
#ifdef LINK_SOUND
 static LinkGesture g;
 if(!held)g.action=0;
#endif
 if(board_touch(&x,&y)){
#ifdef LINK_SCORE
  extern bool link_back_tap(unsigned,unsigned,uint32_t);
  static bool back_contact;
  if(!held)back_contact=link_back_tap(x,y,now);
  if(back_contact){held=true;release=now+70;return;}
  extern bool link_action(unsigned,unsigned);
  static TapGuard action;
  static bool control;
  extern bool link_controls_shown(void);
  if(!held)control=link_controls_shown()&&y>=316&&y<382;
  if(control){
   if(action_tap(&action,!held,x,y,now))link_action(x,y);
   held=true;release=now+70;return;
  }
#endif
#ifdef LINK_SOUND
  if(!sound_touch(&g,!held,link_status_visible(),x,y)&&!held)taps++;
#else
  if(!held)taps++;
#endif
  held=true;release=now+70;
 }else if((int32_t)(now-release)>=0)held=false;
}
#endif
int live_reply(uint8_t *p){
#ifdef DUAL_PAD
 extern int sim_reply(uint8_t *);
 if(!memcmp(p,"SIM1",4)){
  int size=sim_reply(p);
  if(size)sim_seen(to_ms_since_boot(get_absolute_time()));
  return size;
 }
#endif
 if(memcmp(p,"PAD1",4)||p[4]!=ROLE)return 0;
 memset(p+12,0,12);
 bool ok=connected&&descriptor_ready&&!menu;
 p[12]=ok; p[13]=connecting;
#ifdef LINK_STATUS
 if(p[5]&128){
  ok=connected&&descriptor_ready; p[12]=ok;
  p[13]=128|((presses&7)<<4)|(taps&15);
 }
#endif
 if(ok){
  for(int i=0;i<4;i++)p[14+i]=(int8_t)(normalized[i]*100/32767);
  for(int i=0;i<8;i++)if(buttons[i])p[18]|=1<<i;
  for(int i=0;i<4;i++)if(dpad[i])p[19]|=1<<i;
  if(has_hat && (unsigned)(hat-hat_min)<8){static const uint8_t dirs[]={1,5,4,6,2,10,8,9};p[19]=dirs[hat-hat_min];}
 }
 uint32_t n=reports;memcpy(p+20,&n,4);
 return 24;
}

#endif

"""Host exercise of the shared Classic pick dispatcher and BTstack discovery events."""
import os
import json
import sys
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
board = root / "src/boards/presto"
bt = Path(os.environ["PICO_SDK_PATH"]) / "lib/btstack/src"
fw = (board / "presto_bluetooth.c").read_text()

def extract(start, end):
    i = fw.index(start)
    return fw[i:fw.index(end, i)]

test = r'''
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "btstack.h"
#include "keyboard_discovery.h"
#include "nimbus_reconnect.h"
''' + extract("static bd_addr_t devices[8]", "static unsigned error;") + r'''
static bool wifi=true,key_busy,key_online,keyboard_bond,joy_bond,reconnect;
static unsigned cancels,keys,joys,error,retry_streak,attempts;
static bool synchronous,fail_stop;
static uint32_t retry_at;
uint32_t test_time;
static uint32_t now_ms(void){return test_time;}
static bool net_bluetooth_ready(void){return wifi;}
static void keyboard_host_setup_state(bluetooth_setup_state_t *k){k->connected=key_online;}
static bool keyboard_host_busy(void){return key_busy;}
static const bd_addr_t peer={6,5,4,3,2,1};
static bool remembered(bd_addr_t a){memcpy(a,peer,6);return joy_bond;}
static bool keyboard_store_bond(bd_addr_t a,link_key_t k,uint8_t *t){
    (void)k;(void)t;memcpy(a,peer,6);return keyboard_bond;
}
#if BT_MOUSE_BLE
static bool mouse_busy,mouse_owner;
static bool mouse_host_busy(void){return mouse_busy;}
static bool mouse_host_owns(const bd_addr_t a){return mouse_owner&&!memcmp(a,peer,6);}
void gap_set_scan_params(uint8_t a,uint16_t b,uint16_t c,uint8_t d){(void)a;(void)b;(void)c;(void)d;}
void gap_start_scan(void){}
void gap_stop_scan(void){}
#endif
static void gap_connectable_control(int x){assert(x==1);}
static void note_failure(unsigned e,unsigned p){(void)e;(void)p;}
#define HID_PROTOCOL_MODE_REPORT 1
static int hid_host_connect(bd_addr_t a,int mode,uint16_t *id){
    assert(!scanning && !keyboard_discovery_busy() && !memcmp(a,peer,6));
    assert(mode==HID_PROTOCOL_MODE_REPORT && id==&cid);joys++;return 0;
}
static int keyboard_host_command(const char *s,bool available){
    if(!available)return 409;
    if(!strcmp(s,"reconnect"))return 200;
    assert(!strcmp(s,"connect 06:05:04:03:02:01"));
    assert(!scanning && !keyboard_discovery_busy());keys++;return 200;
}
static void incoming(uint8_t *p,uint16_t size){
    if(keyboard_discovery_event(p,size))return;
    bd_addr_t addr;
    switch(hci_event_packet_get_type(p)){
''' + extract('    case GAP_EVENT_INQUIRY_RESULT:', '    case HCI_EVENT_PIN_CODE_REQUEST:') + r'''
    }
}
static void result(unsigned n){
    uint8_t report[]={GAP_EVENT_INQUIRY_RESULT,25,n,2,3,4,5,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    incoming(report,sizeof report);
}
static void complete(unsigned code){uint8_t done[]={GAP_EVENT_INQUIRY_COMPLETE,1,code};incoming(done,sizeof done);}
int gap_inquiry_start(uint8_t n){assert(n==8);return 0;}
int gap_inquiry_stop(void){
    cancels++;
    if(fail_stop)return 12;
    if(synchronous)complete(0);
    return 0;
}
static int run_command(const char *s){
    if(!ready)return 503;
#if BT_KEYBOARD_CLASSIC
''' + extract('    if(!strncmp(s,"keyboard ",9)){', '        if(!strcmp(s+9,"forget"))') + extract('        int result=keyboard_host_command(s+9,available);', '    if(!strcmp(s,"reconnect")) {') + extract('    if(!strcmp(s,"scan")) {', '    if(!strcmp(s,"disconnect")) {') + extract('    if(!strncmp(s,"connect ",8)) {', 'static void bluetooth_frame(bool save) {') + extract('bool presto_bluetooth_setup_device(', '#if BT_MOUSE_CLASSIC\nconst char *presto_mouse_boot_status') + r'''
static unsigned last_failure,last_failure_phase,last_failure_ms,incoming_count,failures;
static int axes[4],normalized[4],buttons[8],dpad[4],hat,menu;
static bool store_error;
static bool controller_store_pending(void){return false;}
static void controller_json(char *s,size_t size){snprintf(s,size,"1,1,0,20,0,0");}
''' + extract("void presto_bluetooth_json(", "#if BT_KEYBOARD_DISCOVERY") + r'''
}
#define cmd presto_bluetooth_command
int main(int argc,char **argv){
    ready=true;test_time=UINT32_MAX-120;
    if(argc>1){
        bool keyboard=!strcmp(argv[1],"keyboard");
        assert(cmd(keyboard?"keyboard-scan":"scan")==200);
        result(4);result(1); // two unnamed peers, choose the second by address
        if(argc==2){
            char json[4096];
            if(keyboard){keyboard_discovery_json(json,sizeof json);puts(json);}
            else{presto_bluetooth_json(json,sizeof json);json[0]='{';puts(json);puts("}");}
        }else{
            assert(cmd(argv[2])==200 && pending_pick.id && cancels==1 && !keys && !joys);
            complete(0);classic_pick_frame();
            assert(keys==keyboard && joys==!keyboard);
            printf("%s scan -> web choice -> matching HID request passed (BLE=%d)\n",argv[1],BT_MOUSE_BLE);
        }
        return 0;
    }
    const char *joy="joystick pick 1 06:05:04:03:02:01";
    const char *key="keyboard pick 1 06:05:04:03:02:01";
    bluetooth_setup_device_t d;
    assert(cmd("scan")==200);
    for(unsigned i=8;i>0;i--)result(i);
    result(9);assert(joy_truncated && count==8);
    assert(presto_bluetooth_setup_device(false,7,&d) && d.scan_id==1 && d.route==2);
    assert(cmd("connect 7")==409);
    assert(cmd("joystick pick 4294967296 06:05:04:03:02:01")==400);
    assert(cmd("joystick pick 1 06:05:04:03:02:0Q")==400);
    assert(cmd("joystick pick 1 06:05:04:03:02:09")==404);
    assert(cmd("joystick pick 1 00:00:00:00:00:00")==400);
    assert(cmd("joystick pick 2 06:05:04:03:02:01")==404);
    assert(cmd(key)==404 && scanning && !cancels);
    keyboard_bond=true;assert(cmd(joy)==409);keyboard_bond=false;
    wifi=false;assert(cmd(joy)==409);wifi=true;
    key_busy=true;assert(cmd(joy)==409);key_busy=false;
#if BT_MOUSE_BLE
    mouse_owner=true;assert(cmd(joy)==409);mouse_owner=false;
    mouse_busy=true;assert(cmd(joy)==409);mouse_busy=false;
#endif
    assert(!cancels && cmd(joy)==200 && cancels==1);
    assert(cmd(joy)==409 && cmd("keyboard-scan")==409);
    classic_pick_frame();assert(!joys);
    test_time+=150;complete(0);assert(!joys && joy_choosing());
    classic_pick_frame();assert(joys==1 && connecting);
    test_time+=7999;assert(joy_choosing());test_time++;assert(!joy_choosing());
    classic_pick_frame();assert(joys==1);
    connecting=false;

    assert(cmd("keyboard-scan")==200);result(1);
    assert(presto_bluetooth_setup_device(true,0,&d) && d.scan_id==1 && d.route==2);
    assert(cmd(joy)==409 && cancels==1);
    assert(cmd("keyboard connect 06:05:04:03:02:01")==409);
    joy_bond=true;assert(cmd(key)==409);joy_bond=false;
    key_online=true;assert(cmd(key)==409);key_online=false;
    assert(cmd("keyboard pick 2 06:05:04:03:02:01")==404);
    assert(cancels==1 && cmd(key)==200 && cmd(key)==409);
    classic_pick_frame();assert(!keys);
    complete(0);classic_pick_frame();assert(keys==1 && !pending_pick.id);
    assert(keyboard_discovery_choosing());
    test_time+=7999;assert(keyboard_discovery_choosing());test_time++;assert(!keyboard_discovery_choosing());
    // Old selector identities must not stop new scans of the same address.
    assert(cmd("keyboard-scan")==200);result(1);
    assert(cmd(key)==404 && keyboard_discovery_busy());
    synchronous=true;
    assert(cmd("keyboard pick 2 06:05:04:03:02:01")==200 && keys==2);
    classic_pick_frame();assert(keys==2 && !pending_pick.id);
    assert(cmd("scan")==200 && !joy_truncated);result(1);
    assert(cmd(joy)==404 && scanning);
    assert(cmd("joystick pick 2 06:05:04:03:02:01")==200 && joys==2);
    assert(!pending_pick.id);connecting=false;
    assert(joy_choosing() && keyboard_discovery_choosing());
    assert(cmd("keyboard reconnect")==200 && !joy_choosing() && !keyboard_discovery_choosing());
    synchronous=false;
    // Revalidate after cancellation and do not page on failure or timeout.
    assert(cmd("keyboard-scan")==200);result(1);fail_stop=true;
    assert(cmd("keyboard pick 3 06:05:04:03:02:01")==500 && !pending_pick.id);
    fail_stop=false;assert(cmd("keyboard pick 3 06:05:04:03:02:01")==200);
    complete(12);classic_pick_frame();assert(keys==2);
    assert(cmd("scan")==200);result(1);assert(cmd("joystick pick 3 06:05:04:03:02:01")==200);
    keyboard_bond=true;complete(0);classic_pick_frame();assert(joys==2);
    keyboard_bond=false;
    assert(cmd("scan")==200);result(1);assert(cmd("joystick pick 4 06:05:04:03:02:01")==200);
    test_time+=2999;classic_pick_frame();assert(pending_pick.id && joys==2);
    test_time++;complete(0);classic_pick_frame();assert(joys==2 && !pending_pick.id);
    assert(cmd("keyboard-scan")==200);result(1);
    assert(cmd("keyboard pick 4 06:05:04:03:02:01")==200);
    assert(cmd("keyboard-stop")==200);complete(0);classic_pick_frame();assert(keys==2);
    assert(cmd("keyboard pick 4 06:05:04:03:02:01")==200 && keys==3);
    assert(cmd("joystick pick 4 06:05:04:03:02:01")==200 && joys==3);
    connecting=false;
    test_time+=120000;classic_pick_frame();keyboard_discovery_frame();
    assert(cmd("keyboard pick 4 06:05:04:03:02:01")==404);
    assert(cmd("joystick pick 4 06:05:04:03:02:01")==404);
    assert(cmd("scan")==200);complete(0);assert(!joy_choosing());
    assert(cmd("keyboard-scan")==200);complete(0);assert(!keyboard_discovery_choosing());
    assert(cmd("keyboard-scan")==200);result(1);
    assert(cmd("keyboard pick 6 06:05:04:03:02:01")==200);
    test_time+=3001;classic_pick_frame();assert(!pending_pick.id && keys==3);
    complete(0);classic_pick_frame();assert(!pending_pick.id && keys==3);
#if BT_MOUSE_BLE
    assert(mouse_discovery_start()==200);
    unsigned old_cancels=cancels;
    assert(cmd(key)==404 && cmd(joy)==404 && cancels==old_cancels && keyboard_discovery_busy());
#endif
    printf("Classic picks (BLE=%d): sync/async cancellation, generation, address, ownership, timeout, legacy and expiry passed\n",BT_MOUSE_BLE);
}
'''
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "test.c"
    source.write_text(test)
    for ble in (0,1):
        binary = Path(directory) / "test"
        subprocess.run([os.environ.get("CC","cc"),"-Wall","-Wextra","-Werror",
            "-fsanitize=address,undefined",f"-DBT_MOUSE_BLE={ble}",f"-DBT_MOUSE_CLASSIC={ble}",
            "-DBT_KEYBOARD_DISCOVERY=1","-DBT_KEYBOARD_CLASSIC=1",
            "-I",root/"tests/bluetooth/discovery_stubs","-I",board,"-I",bt,
            source,board/"keyboard_discovery.c",bt/"btstack_util.c","-o",binary],check=True)
        subprocess.run([binary],check=True)
        for role in ("keyboard","joystick"):
            scan = subprocess.check_output([binary,role],text=True)
            reply = json.loads(scan)
            listing = reply.get("bluetooth",reply)
            assert listing["scan_id"] == 1 and len(listing["devices"]) == 2
            if len(sys.argv) == 2:
                command = subprocess.check_output(["node",root/"tests/bluetooth/mouse_web.cjs",
                    sys.argv[1],"--"+role+"-discovery","06:05:04:03:02:01"],input=scan,text=True)
                subprocess.run([binary,role,command.strip()],check=True)

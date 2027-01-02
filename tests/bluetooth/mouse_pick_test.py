"""Exercise Presto's real mouse command and retry scheduling with synthetic GAP events."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
presto = root / "src/boards/presto"
bt = Path(os.environ["PICO_SDK_PATH"]) / "lib/btstack/src"
fw = (presto / "presto_bluetooth.c").read_text()
pick = fw[fw.index("    char picked[32];"):fw.index("#if BT_KEYBOARD_CLASSIC", fw.index("    char picked[32];"))]
command = fw[fw.index('    if(!strcmp(s,"mouse scan"))'):fw.index('    if(!strncmp(s,"keyboard connect ",17)')]
frame = fw[fw.index("static void bluetooth_frame(bool save) {"):fw.index("void presto_bluetooth_frame(void)")]
source = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "btstack.h"
#include "keyboard_discovery.h"
#include "nimbus_reconnect.h"
#include "classic_activity.h"
static bool joy_manual;
uint32_t presto_http_age_ms(void){return UINT32_MAX;}

uint32_t test_time;
static bool ready=true,store_started=true,reconnect=true,scanning,connecting,connected;
static bool store_error,preferences_pending,keyboard_busy,mouse_busy,ble_active,wifi=true;
static bool mouse_allowed,keyboard_allowed,delivered;
static uint32_t retry_at,preferences_due;
static unsigned cid,attempts,error,retry_streak,connects,stops;
static bd_addr_t selected={6,5,4,3,2,1};
static const void *ram_db;
#define HID_PROTOCOL_MODE_REPORT 1
void presto_preferences_save(void){}
static bool mouse_bond_pending(void){return false;}
static void mouse_bond_flush(void){assert(false);}
static bool controller_store_pending(void){return false;}
static bool controller_store_flush(void){return true;}
static bool keyboard_host_busy(void){return keyboard_busy;}
static bool joy_choosing(void){return false;}
static bool mouse_host_busy(void){return mouse_busy;}
static bool mouse_ble_active(void){return ble_active;}
static bool net_bluetooth_ready(void){return wifi;}
static void mouse_host_frame(bool allow){mouse_allowed=allow;}
static void keyboard_host_frame(bool allow,bool save){keyboard_allowed=allow;delivered=save;}
static uint32_t now_ms(void){return test_time;}
static bool remembered(bd_addr_t a){return a==selected;}
static int hid_host_connect(bd_addr_t a,int mode,unsigned *id){(void)a;(void)mode;(void)id;return 4;}
static void note_failure(unsigned e,unsigned p){(void)e;(void)p;}
static void gap_connectable_control(int x){assert(x==1);}
void gap_set_scan_params(uint8_t x,uint16_t y,uint16_t z,uint8_t w){(void)x;(void)y;(void)z;(void)w;}
void gap_start_scan(void){}
void gap_stop_scan(void){stops++;}
int gap_inquiry_start(uint8_t units){assert(units==8);return 0;}
int gap_inquiry_stop(void){stops++;return 0;}
static int mouse_host_command(const char *s,bool available,const void *db){
    assert(!strcmp(s,"connect 06:05:04:03:02:01") && available && db==ram_db);
    assert(!keyboard_discovery_busy());
    uint8_t type;
    assert(mouse_discovery_le_type(selected,&type) && type==1);
    connects++;
    return 200;
}
static int cmd(const char *s){
#if BT_MOUSE_BLE
''' + pick + '#if BT_MOUSE_BLE\n' + command + r'''
    return 400;
}
''' + frame + r'''
static void retry_check(bool allow,unsigned pages){
    delivered=false;
    bluetooth_frame(true);
    assert(delivered && keyboard_allowed==allow && mouse_allowed==allow && attempts==pages);
}
int main(int argc,char **argv){
    const char *choose="mouse pick 1 1 06:05:04:03:02:01";
    uint8_t tank[]={GAP_EVENT_ADVERTISING_REPORT,14,0,1,1,2,3,4,5,6,220,4,3,0x19,0xc2,3};
    assert(cmd("mouse pick")==400 && cmd("mouse scan")==200);
    assert(keyboard_discovery_event(tank,sizeof tank));
    // Optional round trip through the page extracted from a slot image.
    if(argc==2){
        uint8_t name[]={GAP_EVENT_ADVERTISING_REPORT,22,4,1,1,2,3,4,5,6,220,12,
                        11,9,'T','a','n','k',' ','M','o','u','s','e'};
        assert(keyboard_discovery_event(name,sizeof name));
        if(!strcmp(argv[1],"--discovery")){
            char json[1024];
            keyboard_discovery_json(json,sizeof json);
            puts(json);
        }else{
            assert(cmd(argv[1])==200 && connects==1 && stops==1);
            puts("Live BLE scan -> web ID -> Connect -> matching BLE peer passed.");
        }
        return 0;
    }
    retry_check(false,0);
    ready=false;assert(cmd(choose)==409);ready=true;
    wifi=false;assert(cmd(choose)==409);wifi=true;
    keyboard_busy=true;assert(cmd(choose)==409);keyboard_busy=false;
    mouse_busy=true;assert(cmd(choose)==409);mouse_busy=false;
    ble_active=true;assert(cmd(choose)==409);ble_active=false;
    connecting=true;assert(cmd(choose)==409);connecting=false;
    assert(cmd("mouse pick 2 1 06:05:04:03:02:01")==404 && !connects && !stops);
    assert(cmd(choose)==200 && connects==1 && stops==1);
    connected=true;assert(cmd(choose)==409 && connects==1);connected=false;
    assert(cmd("mouse connect 06:05:04:03:02:01")==200 && connects==2);
    assert(cmd("mouse scan")==200);
    assert(keyboard_discovery_event(tank,sizeof tank));
    test_time=6000;retry_check(false,0);
    uint8_t done[]={GAP_EVENT_INQUIRY_COMPLETE,1,0};
    assert(keyboard_discovery_event(done,sizeof done));
    test_time=13999;retry_check(false,0);
    assert(cmd("mouse pick 2 1 06:05:04:03:02:01")==200 && connects==3);
    test_time=14000;retry_check(true,1);
    assert(cmd("mouse scan")==200);keyboard_discovery_stop();
    test_time=17000;retry_check(true,2);
    puts("Mouse dispatch passed: live and finished picks, radio gates, controller ownership, touch, input delivery and automatic retry grace.");
}
'''
with tempfile.TemporaryDirectory() as d:
    test = Path(d) / "pick.c"
    test.write_text(source)
    subprocess.run([os.environ.get("CC", "cc"), "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=address,undefined", "-DBT_MOUSE_BLE=1", "-DBT_MOUSE_CLASSIC=1",
                    "-DBT_KEYBOARD_DISCOVERY=1", "-DBT_KEYBOARD_CLASSIC=1",
                    "-I", root / "tests/bluetooth/discovery_stubs", "-I", presto, "-I", bt,
                    test, presto / "keyboard_discovery.c", bt / "btstack_util.c",
                    "-o", Path(d) / "pick"], check=True)
    subprocess.run([Path(d) / "pick"], check=True)
    if len(sys.argv) == 2:
        discovery = subprocess.check_output([Path(d) / "pick", "--discovery"], text=True)
        command = subprocess.check_output(["node", root / "tests/bluetooth/mouse_web.cjs",
                                          sys.argv[1], "--discovery"], input=discovery, text=True)
        subprocess.run([Path(d) / "pick", command.strip()], check=True)

// SPDX-License-Identifier: GPL-3.0-only
// Exercise the real HID parser and input queue using synthetic LE report
// references. The separate mouse_ble_test covers discovery of the GATT service.
#define mouse_start classic_start
#define mouse_packet classic_packet
#define main classic_run
#include "mouse_test.c"
#undef main
#undef mouse_packet
#undef mouse_start

static bool allow_le=true, le_active, le_saved, saving, save_error;
bool mouse_bond_saved(void){return le_saved&&!saving&&!save_error;}
bool mouse_bond_pending(void){return saving;}
bool mouse_bond_error(void){return save_error;}
void mouse_bond_stage(const mouse_bond_t *b){le_saved=b!=NULL;save_error=false;}
static uint8_t report_id,scan_type=1;
static bool alternate;
static unsigned attempts;
static _Alignas(4) uint8_t test_psram[8u<<20];
uint8_t *board_psram(void){return test_psram;}

bool mouse_discovery_le_type(const uint8_t *a,uint8_t *t){
    if(!allow_le||(!alternate&&memcmp(target,a,6)))return false;
    *t=scan_type;return true;
}
bool mouse_discovery_classic(const uint8_t *a){return !allow_le&&!memcmp(target,a,6);}
static bool short_probe;
int mouse_ble_connect(const bd_addr_t a,uint8_t t,bool probe){
    short_probe=probe;
    assert(!le_active&&t==1&&!memcmp(target,a,6));attempts++;le_active=true;return 200;
}
bool mouse_ble_busy(void){return le_active&&!connected;}
bool mouse_ble_active(void){return le_active;}
void mouse_ble_disconnect(void){le_active=false;mouse_ble_link(false,0);}
void mouse_ble_forget(void){mouse_ble_disconnect();mouse_bond_stage(NULL);}
void mouse_ble_frame(void){}
static void ready_input(uint8_t id){
    uint8_t numbered[sizeof desc+2]={0x85,id};
    memcpy(numbered+2,desc,sizeof desc);
    report_id=id;
    assert(mouse_ble_layout(id?numbered:desc,id?sizeof numbered:sizeof desc));
    mouse_ble_link(true,0);
    assert(valid&&connected&&!bonded&&!stored);
    assert(!strcmp(mouse_host_boot_status(),"CONNECTED"));
}
void mouse_packet(int b,int x,int y){
    const uint8_t pkt[]={report_id,b,x,y};
    mouse_ble_input(pkt,sizeof pkt);
}
void mouse_start(void){
    mouse_host_init(&db);
    uint8_t on[]={BTSTACK_EVENT_STATE,1,HCI_STATE_WORKING};
    mouse_host_event(on,sizeof on);
    assert(mouse_host_command("connect 01:02:03:04:05:07",true,&db)==409);
    assert(mouse_host_command("connect 01:02:03:04:05:06",false,&db)==409);
    assert(mouse_host_command("connect 01:02:03:04:05:06",true,&db)==200);
    le_active=false;mouse_ble_link(false,255);
    assert(!connected&&!enabled&&!connecting);
    assert(!strcmp(mouse_host_boot_status(),"TIMED OUT"));
    assert(mouse_host_command("connect 01:02:03:04:05:07",true,&db)==409);
    assert(mouse_host_command("connect 01:02:03:04:05:06",true,&db)==200);
    ready_input(4);
}
#ifndef DESKTOP_MOUSE
static void check_menu_chord(void){
    MouseSample s;
    for(unsigned first=1;first<=2;first++){
        for(unsigned delay=0;delay<40;delay++){
            // Cross the millisecond wrap and place motion ahead of the chord.
            test_time=UINT32_MAX-16;
            mouse_packet(0,-4,3);mouse_packet(first,1,0);
            assert(mouse_take(&s,true)&&!s.buttons&&s.x==-4&&s.y==3);
            test_time+=delay;
            assert(!mouse_take(&s,true));
            mouse_packet(3,1,1);mouse_packet(first,0,0);
            mouse_packet(3,0,0);mouse_packet(0,0,0);
            assert(mouse_take(&s,true)&&s.buttons==4&&s.x==2&&s.y==1);
            assert(mouse_take(&s,true)&&!s.buttons);
            assert(!mouse_take(&s,true));
        }
        mouse_packet(first,0,0);test_time+=40;
        assert(mouse_take(&s,true)&&s.buttons==first);
        mouse_packet(0,0,0);assert(mouse_take(&s,true)&&!s.buttons);
        // A real drag must start without waiting for the window to expire.
        mouse_packet(first,0,0);mouse_packet(first,-3,1);
        assert(mouse_take(&s,true)&&s.buttons==first&&s.x==-3&&s.y==1);
        mouse_packet(0,0,0);assert(mouse_take(&s,true)&&!s.buttons);
        // Chord straddling an overlay must never leak into the guest.
        mouse_packet(first,0,0);assert(!mouse_take(&s,false));
        mouse_packet(3,0,0);mouse_packet(0,0,0);assert(!mouse_take(&s,true));
        // Rapid double-click remains two independent clicks.
        for(int i=0;i<2;i++){mouse_packet(first,0,0);mouse_packet(0,0,0);}
        for(int i=0;i<4;i++)assert(mouse_take(&s,true)&&s.buttons==(i%2?0:first));
        assert(!mouse_take(&s,true));
    }
    test_time=0;
    puts("Menu chord passed 80 timing cases, switch bounce, drag, overlay and double clicks.");
}
int main(void){
    mouse_start();
    check_menu_chord();
    char json[384];
    mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"transport\":\"BLE\"")&&strstr(json,"\"state\":\"connected\""));
    assert(strstr(json,"\"remembered\":false")&&strstr(json,"\"established\":true}"));
    // Exercise the long state name, full MAC and maximum counter widths.
    unsigned old_reports=reports,old_error=error,old_invalid=invalid,old_dropped=dropped;
    connected=false;connecting=true;
    reports=error=invalid=dropped=UINT32_MAX;
    mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"state\":\"connecting\"")&&strstr(json,"\"established\":true}"));
    assert(strlen(json)<256);
    printf("Mouse status with full counters: %zu bytes.\n",strlen(json));
    connected=true;connecting=false;
    reports=old_reports;error=old_error;invalid=old_invalid;dropped=old_dropped;
    MouseSample s;
    for(unsigned id=0;id<2;id++){
        const uint8_t stale[]={7,1,9,9};
        mouse_ble_input(stale,sizeof stale);
        uint8_t short_data[]={report_id,1};
        mouse_ble_input(short_data,sizeof short_data);
        assert(!mouse_take(&s,true));
        mouse_packet(1,-32,16);mouse_packet(0,0,0);
        assert(mouse_take(&s,true)&&s.x==-32&&s.y==16&&s.buttons==1);
        assert(mouse_take(&s,true)&&!s.buttons);
        mouse_packet(2,4,-19);
        assert(mouse_take(&s,true)&&s.buttons==2);
        if(id){
            mouse_packet(0,0,0);assert(mouse_take(&s,true)&&!s.buttons);
            mouse_packet(3,0,0);assert(mouse_take(&s,true)&&s.buttons==4);
        }
        le_active=false;mouse_ble_link(false,8);
        assert(!strcmp(mouse_host_boot_status(),"WAITING TO CONNECT"));
        assert(mouse_take(&s,true)&&!s.buttons);
        assert(!mouse_take(&s,true));
        test_time+=6000;mouse_host_frame(false);assert(!connecting);
        mouse_host_frame(true);assert(connecting);ready_input(0);
    }
    assert(invalid==2&&attempts==4);
    assert(mouse_host_command("disconnect",true,&db)==200&&!enabled&&!stored);
    assert(!strcmp(mouse_host_boot_status(),"DISCONNECTED"));
    test_time+=60000;mouse_host_frame(true);assert(!connecting&&!le_active);
    // Manual selection after a disconnect must preserve the established identity.
    const char *same="connect 01:02:03:04:05:06";
    alternate=true;
    assert(mouse_host_command("connect 01:02:03:04:05:07",true,&db)==409);
    alternate=false;scan_type=0;
    assert(mouse_host_command(same,true,&db)==409);
    scan_type=1;allow_le=false;
    assert(mouse_host_command(same,true,&db)==409); // Same MAC now reports Classic.
    allow_le=true;
    assert(mouse_host_command(same,false,&db)==409);
    assert(le_selected&&le_established&&!le_active&&attempts==4);
    mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"established\":true}"));
    assert(mouse_host_command(same,true,&db)==200&&le_established&&attempts==5);
    ready_input(6);
    assert(mouse_host_command(same,true,&db)==409);
    assert(mouse_host_command("disconnect",true,&db)==200&&!enabled&&!stored);
    assert(mouse_host_command("reconnect",true,&db)==200);ready_input(6);
    assert(mouse_host_command("forget",true,&db)==200&&!le_selected&&!stored);
    assert(!strcmp(mouse_host_boot_status(),"NOT CONFIGURED"));
    mouse_packet(1,1,1);assert(!mouse_take(&s,true));
    assert(mouse_host_command("reconnect",true,&db)==404);
    mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"established\":false}"));
    // A remembered mouse reconnects only after Wi-Fi and other users have
    // released the radio. Never retry a rejected identity or a manual pause.
    target[0]=0xc1;
    le_saved=true;
    test_time=UINT32_MAX-100;
    assert(!mouse_host_restore_ble(target,2));
    assert(mouse_host_restore_ble(target,1));
    assert(!strcmp(mouse_host_boot_status(),"WAITING TO CONNECT"));
    unsigned prior=attempts;
    test_time+=5499;mouse_host_frame(true);assert(attempts==prior);
    test_time++;mouse_host_frame(false);assert(attempts==prior);
    mouse_host_frame(true);assert(attempts==++prior);
    assert(!short_probe);
    for(unsigned i=0;i<4;i++){
        le_active=false;mouse_ble_link(false,255);
        assert(enabled&&!connecting);
        assert(!strcmp(mouse_host_boot_status(),"WAITING TO CONNECT"));
        test_time+=(i==0?2500:4800)-1;
        mouse_host_frame(true);assert(attempts==prior);
        test_time++;mouse_host_frame(false);assert(attempts==prior);mouse_host_frame(true);assert(attempts==++prior&&short_probe);
    }
    ready_input(0);
    mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"remembered\":true"));
    saving=true;mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"saving\":true")&&strstr(json,"\"remembered\":false"));
    saving=false;save_error=true;mouse_host_json(json,sizeof json);
    assert(strstr(json,"\"save_error\":true")&&strstr(json,"\"remembered\":false"));
    save_error=false;
    assert(mouse_host_command("disconnect",true,&db)==200&&!enabled&&le_saved);
    test_time+=60000;mouse_host_frame(true);assert(attempts==prior);
    assert(mouse_host_command("reconnect",true,&db)==200&&attempts==++prior&&!short_probe);
    le_active=false;mouse_ble_link(false,MOUSE_BOND_LOST);
    assert(!enabled&&!strcmp(mouse_host_boot_status(),"PAIR AGAIN"));
    test_time+=60000;mouse_host_frame(true);assert(attempts==prior);
    assert(mouse_host_command("reconnect",true,&db)==409);
    assert(mouse_host_command("forget",true,&db)==200&&!le_saved);
    assert(mouse_host_command("reconnect",true,&db)==404);
    target[0]=1;
    puts("Saved BLE identity, bounded retries across clock wrap, lost keys, pause and Forget passed.");
    stored=true;mouse_host_init(&db);
    assert(bonded && mouse_host_command(same,true,&db)==409);
    assert(stored&&bonded&&!le_selected&&!connecting);
    assert(mouse_host_command("forget",true,&db)==200&&!stored&&!bonded);
    puts("Mouse session passed: same BLE peer reconnect, other peer/type rejection, established status, Classic bond retained.");
    allow_le=false;test_time=0;invalid=0; // Classic fixture assumes a fresh clock and counter.
    assert(classic_run()==0);
    puts("M2: numbered/unnumbered, stale, truncated, release, reconnect, forget and Classic fallback passed.");
    return 0;
}
#endif

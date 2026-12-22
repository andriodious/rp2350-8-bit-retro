/* Synthetic GAP events using the same BTstack event decoders as the Presto. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "btstack.h"
#include "keyboard_discovery.h"

uint32_t test_time;
static unsigned active, starts, stops, inquiries, cancels, inquiry_error;
static bool synchronous, conflict;
static int stop_error;
static uint8_t completion_error;
static bool classic(uint8_t id,uint16_t cod);
void gap_set_scan_params(uint8_t scan,uint16_t interval,uint16_t window,uint8_t policy){
    assert(scan==1 && interval>=window && window>0 && !policy && !active);
}
void gap_start_scan(void){assert(!active);active=1;starts++;}
void gap_stop_scan(void){assert(active);active=0;stops++;}
int gap_inquiry_start(uint8_t units){assert(units==8 && !active);inquiries++;return inquiry_error;}
int gap_inquiry_stop(void){
    assert(!active);cancels++;
    if(conflict)assert(classic(6,0x580));
    if(synchronous){
        uint8_t done[]={GAP_EVENT_INQUIRY_COMPLETE,1,completion_error};
        assert(keyboard_discovery_event(done,sizeof done));
    }
    return stop_error;
}

static char json[8192];
static void check_json(const char *wanted){
    keyboard_discovery_json(json,sizeof json);assert(strstr(json,wanted));
}
static bool send(uint8_t id,unsigned type,unsigned event,const void *data,unsigned len){
    uint8_t p[12+32]={GAP_EVENT_ADVERTISING_REPORT,10+len,event,type,id,2,3,4,5,6,-36, len};
    assert(len<=32);
    if(len)memcpy(p+12,data,len);
    return keyboard_discovery_event(p,12+len);
}
static bool classic(uint8_t id,uint16_t cod){
    uint8_t p[27]={GAP_EVENT_INQUIRY_RESULT,25,id,2,3,4,5,6,0,cod,cod>>8};
    return keyboard_discovery_event(p,sizeof p);
}
static void expect(uint8_t id,int route){
    bd_addr_t a={6,5,4,3,2,id};
    uint8_t type=17;
    bool le=mouse_discovery_le_type(a,&type);
    assert(le==(route==0||route==1));
    assert(type==(le?route:17));
    assert(mouse_discovery_classic(a)==(route==2));
    assert(!mouse_discovery_le_type(a,NULL));
}
static void advance(uint32_t elapsed){test_time+=elapsed;keyboard_discovery_frame();}
static const uint8_t hid[]={5,3,0xf,0x18,0x12,0x18};
static const uint8_t tank[]={11,9,'T','a','n','k',' ','M','o','u','s','e'};
static const uint8_t keyboard[]={3,0x19,0xc1,3,3,3,0x12,0x18};
static const uint8_t appearance[]={3,0x19,0xc2,3};
static const uint8_t service[]={3,0x16,0x12,0x18};
static const uint8_t name[]={11,8,'T','a','n','K',' ','M','o','U','S','E'};
static const uint8_t battery[]={3,3,0xf,0x18};
static const uint8_t invalid[]={3,3,0x12,0x18,9,9,1};
#define SEND(i,t,e,p) assert(send(i,t,e,p,sizeof p))
static unsigned scan_id(void){
    unsigned id;
    check_json("\"scan_id\":");
    assert(sscanf(strstr(json,"\"scan_id\":"),"\"scan_id\":%u",&id)==1 && id!=0);
    return id;
}
static int pick(unsigned id,unsigned route,bool available){
    char args[48],command[32]="";
    snprintf(args,sizeof args,"%u %u 06:05:04:03:02:06",id,route);
    int result=mouse_discovery_pick(args,available,command);
    if(result==200)assert(!strcmp(command,"mouse connect 06:05:04:03:02:06"));
    else assert(!*command);
    return result;
}
static void check_pick(void){
    // Never stop the wrong scan or accept an alias for the requested route.
    test_time=UINT32_MAX-100;
    assert(mouse_discovery_start()==200);
    unsigned id=scan_id();
    assert(pick(id,1,true)==404 && active);
    SEND(6,1,0,tank);
    const char *bad[]={"","1","1 ","1 1","1 1 ","0 1 06:05:04:03:02:06",
        "4294967296 1 06:05:04:03:02:06","+1 1 06:05:04:03:02:06",
        "1  1 06:05:04:03:02:06","1 01 06:05:04:03:02:06",
        "1 3 06:05:04:03:02:06","1 1 06-05-04-03-02-06",
        "1 1 06:05:04:03:02:0Z","1 1 06:05:04:03:02:06 ",
        "1 1 00:00:00:00:00:00"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        char command[32]="";
        assert(mouse_discovery_pick(bad[i],true,command)==400 && active && !*command);
    }
    assert(pick(id-1,1,true)==404 && active);
    assert(pick(id,0,true)==404 && active);
    assert(pick(id,2,true)==404 && active);
    assert(pick(id,1,false)==409 && active);
    assert(pick(id,1,true)==200 && !active);
    expect(6,1);
    assert(mouse_discovery_choosing());
    advance(7999);assert(mouse_discovery_choosing());
    advance(1);assert(!mouse_discovery_choosing());
    assert(pick(id,1,true)==200 && !mouse_discovery_choosing());
    advance(112000);assert(pick(id,1,true)==404);

    assert(keyboard_discovery_start()==200);
    assert(classic(6,0x580));
    check_json("\"state\":\"classic_scan\"");
    assert(scan_id()!=0 && !strstr(json,"\"mouse_scan\":"));
    assert(pick(id,2,true)==404 && keyboard_discovery_busy());
    keyboard_discovery_stop();
    assert(!mouse_discovery_choosing());

    assert(mouse_discovery_start()==200 && scan_id()==id+1);
    SEND(6,0,0,tank);advance(6000);
    assert(scan_id()==id+1 && pick(id,0,true)==404 && keyboard_discovery_busy());
    synchronous=true;
    assert(pick(++id,0,true)==200 && !keyboard_discovery_busy());
    expect(6,0);
    assert(mouse_discovery_start()==200 && !mouse_discovery_choosing());
    advance(6000);assert(classic(6,0x580));
    keyboard_discovery_stop();
    assert(pick(scan_id(),2,true)==200);expect(6,2);

    // Late conflicting route, stop error, or inquiry failure must not connect.
    for(int i=0;i<4;i++){
        assert(mouse_discovery_start()==200);
        SEND(6,1,0,tank);advance(6000);
        conflict=i==0;stop_error=i==1||i==2?12:0;
        synchronous=i!=1;completion_error=i==3?9:0;
        assert(pick(scan_id(),1,true)==(conflict?404:409));
        assert(!keyboard_discovery_busy() && !mouse_discovery_choosing());
        expect(6,-1);
    }
    assert(mouse_discovery_start()==200);
    keyboard_discovery_stop();
    assert(!mouse_discovery_choosing());
    puts("Mouse pick passed: all three routes, generation, busy, malformed, keyboard isolation, revalidation, stop errors, grace and expiry.");
}
int main(void){
    uint8_t done[]={GAP_EVENT_INQUIRY_COMPLETE,1,0};
    bluetooth_setup_device_t d;
    test_time=UINT32_MAX-2000;
    assert(mouse_discovery_start()==200 && active);
    assert(keyboard_discovery_start()==409 && mouse_discovery_start()==409);
    assert(!keyboard_discovery_event(done,sizeof done));
    assert(!classic(8,0x580));
    assert(!mouse_discovery_le_type(NULL,NULL));
    assert(mouse_discovery_results());
    check_json("\"state\":\"classic_scan\",\"mouse_scan\":true,\"phase\":\"ble\"");
    // Exclude malformed, unsupported, non-connectable and non-mouse records.
    for(unsigned n=2;n<12;n++){
        uint8_t p[12]={GAP_EVENT_ADVERTISING_REPORT,n-2};
        assert(keyboard_discovery_event(p,n));
    }
    uint8_t malformed[]={GAP_EVENT_ADVERTISING_REPORT,10,0,0,1,2,3,4,5,6,0,18};
    assert(keyboard_discovery_event(malformed,sizeof malformed));
    assert(!keyboard_discovery_event(malformed,sizeof malformed-1));
    SEND(1,0,0,invalid);SEND(2,0,0,battery);SEND(3,1,0,keyboard);SEND(3,1,4,hid);
    SEND(4,0,3,tank);SEND(5,2,0,hid);
    assert(!keyboard_discovery_count());
    SEND(6,1,0,hid);SEND(6,1,4,tank);SEND(6,1,0,hid);SEND(7,0,0,appearance);
    SEND(8,1,4,name);SEND(9,0,0,service);
    assert(keyboard_discovery_count()==4);
    assert(keyboard_discovery_device(0,&d)&&d.ble&&!strcmp(d.name,"Tank Mouse"));
    assert(!strcmp(d.address,"06:05:04:03:02:06"));
    check_json("\"transport\":\"BLE\",\"address_type\":1,\"class\":1408,\"hid_hint\":true");
    check_json("\"rssi\":-36");
    assert(!strstr(json,"\"transport\":\"Classic\""));
    advance(5999);assert(active && !inquiries);expect(6,-1);
    advance(1);assert(!active && stops==1 && inquiries==1 && keyboard_discovery_busy());
    check_json("\"phase\":\"classic\"");
    assert(!send(10,1,0,hid,sizeof hid));
    assert(classic(11,0x580));assert(classic(12,0x540));assert(classic(13,0x10c));
    expect(6,-1);expect(11,-1);
    assert(keyboard_discovery_device(4,&d) && !d.ble);
    assert(keyboard_discovery_count()==5);
    assert(keyboard_discovery_event(done,sizeof done));
    assert(!keyboard_discovery_busy());
    check_json("\"state\":\"finished\"");
    expect(6,1);expect(7,0);expect(8,1);expect(9,0);expect(11,2);expect(12,-1);
    advance(119999);expect(6,1);expect(11,2);
    test_time++;expect(6,-1);expect(11,-1);
    keyboard_discovery_stop();expect(6,-1);
    keyboard_discovery_frame();assert(!keyboard_discovery_count());

    // Manual stop in LE must not start an inquiry. Repeated stops do not refresh expiry.
    assert(mouse_discovery_start()==200);SEND(1,0,0,tank);keyboard_discovery_stop();
    assert(!active && !keyboard_discovery_busy());expect(1,0);
    advance(9000);keyboard_discovery_stop();assert(inquiries==1 && stops==2);
    assert(keyboard_discovery_start()==200);expect(1,-1);
    assert(!mouse_discovery_results());
    assert(!send(2,1,0,tank,sizeof tank));assert(classic(3,0x540));
    assert(keyboard_discovery_event(done,sizeof done));expect(3,-1);
    assert(keyboard_discovery_device(0,&d) && !d.ble);
    // Resolve neither link when address-only selection is ambiguous.
    assert(mouse_discovery_start()==200);
    SEND(20,0,0,hid);SEND(20,1,4,tank);SEND(21,1,0,hid);
    SEND(22,0,0,hid);SEND(22,0,4,keyboard);SEND(22,0,0,hid);
    SEND(23,1,4,tank);advance(6000);assert(classic(21,0x580));
    synchronous=true;keyboard_discovery_stop();synchronous=false;
    expect(20,-1);expect(21,-1);expect(22,-1);expect(23,1);
    assert(keyboard_discovery_count()==1 && keyboard_discovery_device(0,&d) && d.ble);
    assert(!keyboard_discovery_device(1,&d));
    // A failed inquiry cannot silently authorize a stale selection.
    inquiry_error=12;assert(mouse_discovery_start()==200);SEND(24,1,0,tank);
    advance(6000);assert(!keyboard_discovery_busy());check_json("\"state\":\"error\"");expect(24,-1);
    assert(keyboard_discovery_count()==0);check_json("\"devices\":[]");
    inquiry_error=0;assert(mouse_discovery_start()==200);SEND(25,1,0,tank);
    advance(6000);advance(15000);assert(!keyboard_discovery_busy() && cancels==2);expect(25,1);
    // Bounds under crowding and truncated output.
    assert(mouse_discovery_start()==200);
    for(unsigned i=1;i<=45;i++)SEND(i,1,0,hid);
    SEND(46,1,4,tank);keyboard_discovery_stop();
    assert(keyboard_discovery_count()==32);expect(46,1);
    check_json("\"truncated\":true");check_json("Tank Mouse");
    char small[256];keyboard_discovery_json(small,sizeof small);
    assert(strstr(small,"\"output_truncated\":true}"));
    check_pick();
    assert(starts==stops);
    puts("Mouse discovery passed: BLE/Classic, name merge, bounds, typing, stop, errors, wrap, expiry and conflicts");
}

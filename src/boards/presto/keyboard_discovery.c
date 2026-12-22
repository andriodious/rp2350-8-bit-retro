/* Discovery only. No connection, pairing or bond writes in the scanner. */
#include "keyboard_discovery.h"
#include "btstack.h"
#include "pico/time.h"
#include <stdio.h>
#include <string.h>
#if BT_MOUSE_BLE
#include "bluetooth_data_types.h"
#include "bluetooth_gatt.h"
#endif

#define MAX_DEVICES 32
enum scan_stage { SCAN_IDLE, SCAN_CLASSIC, SCAN_LE, SCAN_FINISHED, SCAN_FAILED };
enum route { CLASSIC, LE_PUBLIC, LE_RANDOM, AMBIGUOUS };
typedef struct {
    bd_addr_t address;
    char name[40];
    uint8_t route;
    uint32_t device_class;
    int rssi;
    bool hid, keyboard;
} scan_entry;
#if BT_MOUSE_CLASSIC && MACHINE_A3000
#include "arc_bt_memory.h"
_Static_assert(MAX_DEVICES*sizeof(scan_entry)<=ARC_SCAN_BYTES,"scan storage");
#define devices (*(scan_entry (*)[MAX_DEVICES])(board_psram()+ARC_SCAN_OFFSET))
#elif PRESTO_MOUSE_POOL
#include "mouse_pool.h"
_Static_assert(MAX_DEVICES*sizeof(scan_entry)<=MOUSE_SCAN_SIZE,"mouse scan buffer");
#define devices (*(scan_entry (*)[MAX_DEVICES])(mouse_pool()+MOUSE_HID_SIZE))
#else
static scan_entry devices[MAX_DEVICES];
#endif
static unsigned count, error;
static enum scan_stage stage;
static uint32_t deadline, keyboard_scan_id;
enum { RESULT_MS=120000, CHOICE_MS=8000 };
static bool truncated, has_choices;
#if BT_MOUSE_BLE
static bool mouse_scan;
static uint32_t mouse_scan_id;
#endif
static uint32_t now(void){return to_ms_since_boot(get_absolute_time());}
bool keyboard_discovery_busy(void){return stage==SCAN_CLASSIC||stage==SCAN_LE;}

static void clear_scan(void){
    // Each new entry is cleared before use. Old PSRAM records become unreachable.
    count=0;truncated=false;error=0;has_choices=false;
#if BT_MOUSE_BLE
    mouse_scan=false;
#endif
}
static void finish_scan(unsigned result){
    error=result;
    stage=result?SCAN_FAILED:SCAN_FINISHED;
    if(result){count=0;truncated=false;}
    deadline=now()+RESULT_MS;
    has_choices=keyboard_discovery_count()!=0;
}
static int start_classic(void){
    int result=gap_inquiry_start(8);
    if(result){finish_scan(result);return 500;}
    stage=SCAN_CLASSIC;deadline=now()+15000u;return 200;
}
int keyboard_discovery_start(void){
    if(keyboard_discovery_busy())return 409;
    clear_scan();
    if(++keyboard_scan_id==0)++keyboard_scan_id;
    return start_classic();
}
// Leave the shared radio free briefly for an explicit selection after a
// nonempty keyboard or mouse scan. Inspecting results cannot extend this.
bool keyboard_discovery_choosing(void){
    return has_choices && (int32_t)(deadline-now())>RESULT_MS-CHOICE_MS;
}
void keyboard_discovery_release_choice(void){has_choices=false;}
#if BT_MOUSE_BLE
bool mouse_discovery_results(void){return mouse_scan;}
bool mouse_discovery_choosing(void){return mouse_scan && keyboard_discovery_choosing();}
int mouse_discovery_start(void){
    if(keyboard_discovery_busy())return 409;
    clear_scan();
    mouse_scan=true;
    if(++mouse_scan_id==0)++mouse_scan_id;
    stage=SCAN_LE;deadline=now()+6000u;
    // Active 30 ms windows every 60 ms. Names often arrive in the scan response.
    gap_set_scan_params(1,96,48,0);
    gap_start_scan();
    return 200;
}
#endif
void keyboard_discovery_stop(void){
    if(!keyboard_discovery_busy())return;
#if BT_MOUSE_BLE
    if(stage==SCAN_LE){gap_stop_scan();finish_scan(0);return;}
#endif
    // gap_inquiry_stop can also emit an inquiry-complete event synchronously.
    int result=gap_inquiry_stop();
    if(stage==SCAN_CLASSIC || (result && stage==SCAN_FINISHED))finish_scan(result);
}
void keyboard_discovery_frame(void){
#if BT_MOUSE_BLE
    if(stage==SCAN_LE && (int32_t)(now()-deadline)>=0){
        gap_stop_scan();
        start_classic(); // retain LE results throughout inquiry
        return;
    }
#endif
    if(stage==SCAN_IDLE || (int32_t)(now()-deadline)<0)return;
    if(stage==SCAN_CLASSIC)keyboard_discovery_stop();
    else {clear_scan();stage=SCAN_IDLE;}
}

static bool contains(const uint8_t *name,unsigned len,const char *word){
    unsigned n=strlen(word);
    for(unsigned i=0;i+n<=len;i++){
        unsigned j=0;
        while(j<n && (name[i+j]|32)==(unsigned)word[j])j++;
        if(j==n)return true;
    }
    return false;
}
static scan_entry *find_entry(const uint8_t *address){
    for(unsigned i=0;i<count;i++)if(!memcmp(address,devices[i].address,6))return &devices[i];
    return NULL;
}
static uint32_t scan_id(void){
    if(stage==SCAN_IDLE)return 0;
#if BT_MOUSE_BLE
    if(mouse_scan)return mouse_scan_id;
#endif
    return keyboard_scan_id;
}
bool keyboard_discovery_matches(uint32_t id,const uint8_t address[6]){
#if BT_MOUSE_BLE
    if(mouse_scan)return false;
#endif
    if(!id || id!=keyboard_scan_id || !address || (stage!=SCAN_CLASSIC && stage!=SCAN_FINISHED)
       || (int32_t)(now()-deadline)>=0)return false;
    const scan_entry *e=find_entry(address);
    return e && e->route==CLASSIC;
}
#if BT_MOUSE_BLE
static const scan_entry *mouse_selection(const uint8_t *address){
    if(!address || !mouse_scan || stage!=SCAN_FINISHED || (int32_t)(now()-deadline)>=0)return NULL;
    const scan_entry *e=find_entry(address);
    return e && e->route!=AMBIGUOUS?e:NULL;
}
int mouse_discovery_pick(const char *args,bool available,char command[32]){
    uint32_t id=0;
    if(*args<'1'||*args>'9')return 400;
    while(*args>='0'&&*args<='9'){
        unsigned digit=*args++-'0';
        if(id>(UINT32_MAX-digit)/10u)return 400;
        id=id*10u+digit;
    }
    if(*args++!=' ' || *args<'0' || *args>'2')return 400;
    unsigned route=*args++-'0';
    if(*args++!=' ' || strlen(args)!=17)return 400;
    for(unsigned i=2;i<17;i+=3)if(args[i]!=':')return 400;
    bd_addr_t a;
    static const bd_addr_t zero={0};
    if(!sscanf_bd_addr(args,a)||!memcmp(a,zero,6))return 400;
    if(!mouse_scan || id!=mouse_scan_id)return 404;
    unsigned expected=route==2?CLASSIC:LE_PUBLIC+route;
    const scan_entry *e=keyboard_discovery_busy()?find_entry(a):mouse_selection(a);
    if(!e || e->route!=expected)return 404;
    if(!available)return 409;
    // Inquiry cancellation can synchronously deliver a final report or error.
    keyboard_discovery_stop();
    if(stage==SCAN_FAILED)return 409;
    e=mouse_selection(a);
    if(id!=mouse_scan_id || !e || e->route!=expected)return 404;
    memcpy(command,"mouse connect ",14);
    memcpy(command+14,args,18);
    return 200;
}
bool mouse_discovery_le_type(const uint8_t *address,uint8_t *type){
    const scan_entry *e=mouse_selection(address);
    if(!type || !e || e->route==CLASSIC)return false;
    *type=(uint8_t)(e->route-LE_PUBLIC);
    return true;
}
bool mouse_discovery_classic(const uint8_t *address){
    const scan_entry *e=mouse_selection(address);
    return e && e->route==CLASSIC;
}
static bool mouse_name(const uint8_t *name,unsigned n){
    return contains(name,n,"mouse")||contains(name,n,"trackball");
}
#endif
static unsigned score(unsigned route,bool named,bool hid,bool keyboard){
#if BT_MOUSE_BLE
    // A conflicting identity may not reappear as a selectable entry after eviction.
    if(route==AMBIGUOUS)return 32;
    if(mouse_scan && route!=CLASSIC)return 16+(named?2:0);
#else
    (void)route;
#endif
    return (keyboard?8:0)+(hid?4:0)+(named?2:0);
}
static unsigned priority(const scan_entry *e){
    return score(e->route,e->name[0]!=0,e->hid,e->keyboard);
}
static void add(const bd_addr_t a,const uint8_t *name,unsigned len,int rssi,
                uint32_t cod,bool hid,bool keyboard,uint8_t route){
    keyboard|=contains(name,len,"keyboard");
    scan_entry *e=find_entry(a);
#if BT_MOUSE_BLE
    if(mouse_scan){
        // The final connect command contains only an address. Never guess
        // the transport or LE address type for a conflicting identity.
        static const bd_addr_t zero={0};
        if(!memcmp(a,zero,6))return;
        if(e && e->route!=route){e->route=AMBIGUOUS;return;}
        if(route==CLASSIC && !e && !mouse_name(name,len) &&
           (keyboard || !hid || ((cod&0xfc)!=0 && !(cod&0x80))))return;
    }
#endif
    if(!e){
        if(count==MAX_DEVICES){
            truncated=true;
            unsigned candidate=score(route,len!=0,hid,keyboard);
            e=&devices[0];
            for(unsigned j=1;j<count;j++){
                scan_entry *v=&devices[j];
                if(priority(v)<priority(e)||(priority(v)==priority(e)&&v->rssi<e->rssi))e=v;
            }
            if(candidate<priority(e)||(candidate==priority(e)&&rssi<=e->rssi))return;
        }else e=&devices[count++];
        memset(e,0,sizeof *e);
        memcpy(e->address,a,6);e->route=route;
    }
    if(len){
        if(len>=sizeof e->name)len=sizeof e->name-1;
        for(unsigned j=0;j<len;j++){
            unsigned c=name[j];
            e->name[j]=(c>=32&&c<127&&c!='"'&&c!='\\')?c:'_';
        }
        e->name[len]=0;
    }
    e->rssi=rssi;e->device_class=cod;e->hid|=hid;e->keyboard|=keyboard;
}

#if BT_MOUSE_BLE
static void le_report(const uint8_t *p,uint16_t size){
    if(size<12)return;
    unsigned len=gap_event_advertising_report_get_data_length(p);
    if(len>31 || size!=12+len)return;
    // Only connectable advertising and active scan responses are useful.
    unsigned event=gap_event_advertising_report_get_advertising_event_type(p);
    if(event!=0 && event!=1 && event!=4)return;
    uint8_t type=gap_event_advertising_report_get_address_type(p);
    if(type>1)return;
    bd_addr_t a;
    gap_event_advertising_report_get_address(p,a);
    static const bd_addr_t zero={0};
    if(!memcmp(a,zero,6))return;
    const uint8_t *data=gap_event_advertising_report_get_data(p),*name=NULL;
    unsigned n=0;
    bool hint=false,other=false,nonmouse_hid=false;
    for(unsigned off=0;off<len;){
        unsigned size_ad=data[off++];
        if(!size_ad)break;
        if(size_ad>len-off)return;
        const uint8_t *v=data+off+1;
        unsigned bytes=size_ad-1;
        switch(data[off]){
        case BLUETOOTH_DATA_TYPE_SHORTENED_LOCAL_NAME:
        case BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME:
            if(bytes>n){name=v;n=bytes;}
            break;
        case BLUETOOTH_DATA_TYPE_APPEARANCE:{
            if(bytes!=2)return;
            unsigned appearance=little_endian_read_16(v,0);
            hint|=appearance==0x03c2; // HID mouse
            other|=appearance && appearance!=0x03c0 && appearance!=0x03c2;
            nonmouse_hid|=(appearance&0xffc0)==0x03c0 && appearance!=0x03c0 && appearance!=0x03c2;
            break;
        }
        case BLUETOOTH_DATA_TYPE_INCOMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS:
        case BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS:
            if(bytes&1)return;
            for(unsigned j=0;j<bytes;j+=2)
                hint|=little_endian_read_16(v,j)==ORG_BLUETOOTH_SERVICE_HUMAN_INTERFACE_DEVICE;
            break;
        case BLUETOOTH_DATA_TYPE_SERVICE_DATA_16_BIT_UUID:
            if(bytes<2)return;
            hint|=little_endian_read_16(v,0)==ORG_BLUETOOTH_SERVICE_HUMAN_INTERFACE_DEVICE;
            break;
        }
        off+=size_ad;
    }
    bool named=mouse_name(name,n);
    nonmouse_hid|=!named && (contains(name,n,"keyboard")||contains(name,n,"gamepad")||contains(name,n,"joystick"));
    scan_entry *e=find_entry(a);
    // An HID service alone may be a keyboard. Withdraw a candidate if its
    // scan response identifies a different device or contradicts its type.
    if(other||nonmouse_hid){
        if(e)e->route=AMBIGUOUS;
        // Remember explicit HID exclusions even if the service UUID is split
        // into a later scan response. Do not store ordinary non-HID broadcasts.
        else if(nonmouse_hid && count<MAX_DEVICES)add(a,NULL,0,-127,0,false,false,AMBIGUOUS);
        return;
    }
    if(!hint&&!named&&!e)return;
    add(a,name,n,(int8_t)gap_event_advertising_report_get_rssi(p),0x580,true,false,LE_PUBLIC+type);
}
#endif

bool keyboard_discovery_event(uint8_t *p,uint16_t size){
    if(size<2 || (unsigned)p[1]+2>size)return false;
    size=(uint16_t)p[1]+2;
    bd_addr_t address;
    switch(hci_event_packet_get_type(p)){
#if BT_MOUSE_BLE
    case GAP_EVENT_ADVERTISING_REPORT:
        if(stage!=SCAN_LE)return false;
        le_report(p,size);return true;
#endif
    case GAP_EVENT_INQUIRY_RESULT:{
        if(stage!=SCAN_CLASSIC)return false;
        if(size<27)return true;
        gap_event_inquiry_result_get_bd_addr(p,address);
        unsigned n=0;const uint8_t *name=NULL;
        if(gap_event_inquiry_result_get_name_available(p)){
            n=gap_event_inquiry_result_get_name_len(p);
            if(n>size-27u)return true;
            name=gap_event_inquiry_result_get_name(p);
        }
        uint32_t cod=gap_event_inquiry_result_get_class_of_device(p);
        add(address,name,n,gap_event_inquiry_result_get_rssi_available(p)?(int8_t)gap_event_inquiry_result_get_rssi(p):-127,
            cod,(cod&0x1f00)==0x0500,(cod&0x1f40)==0x0540,CLASSIC);
        return true;
    }
    case GAP_EVENT_INQUIRY_COMPLETE:
        if(stage!=SCAN_CLASSIC)return false;
        if(size>=3)finish_scan(gap_event_inquiry_complete_get_status(p));
        return true;
    default:return false;
    }
}

void keyboard_discovery_json(char *out,size_t size){
    const char *state=keyboard_discovery_busy()?"classic_scan":stage==SCAN_FINISHED?"finished":stage==SCAN_FAILED?"error":"idle";
    const char *phase="";
#if BT_MOUSE_BLE
    if(mouse_scan){
        if(stage==SCAN_LE)phase=",\"mouse_scan\":true,\"phase\":\"ble\"";
        else if(stage==SCAN_CLASSIC)phase=",\"mouse_scan\":true,\"phase\":\"classic\"";
        else phase=",\"mouse_scan\":true";
    }
#endif
    int n=snprintf(out,size,"{\"version\":3,\"capacity\":32,\"trial\":true,\"state\":\"%s\"%s,\"scan_id\":%lu,\"error\":%u,\"truncated\":%s,\"devices\":[",state,phase,(unsigned long)scan_id(),error,truncated?"true":"false");
    if(n<0||(size_t)n>=size)return;
    size_t used=n;
    unsigned order[MAX_DEVICES],visible=0;
    for(unsigned i=0;i<count;i++){
        if(devices[i].route==AMBIGUOUS)continue;
        unsigned j=visible++;
        while(j&&priority(&devices[i])>priority(&devices[order[j-1]])){order[j]=order[j-1];j--;}
        order[j]=i;
    }
    bool output_truncated=false;
    for(unsigned pos=0;pos<visible;pos++){
        scan_entry *e=&devices[order[pos]];
        char entry[256];
        int k=snprintf(entry,sizeof entry,"%s{\"address\":\"%s\",\"name\":\"%s\",\"transport\":\"%s\",\"address_type\":%u,\"class\":%lu,\"hid_hint\":%s,\"rssi\":%d}",
            pos?",":"",bd_addr_to_str(e->address),e->name,e->route==CLASSIC?"Classic":"BLE",
            e->route==LE_RANDOM?1u:0u,(unsigned long)e->device_class,e->hid?"true":"false",e->rssi);
        if(k<0||(size_t)k>=sizeof entry||used+k+32>=size){output_truncated=true;break;}
        memcpy(out+used,entry,k);used+=k;
    }
    snprintf(out+used,size-used,"],\"output_truncated\":%s}",output_truncated?"true":"false");
}

unsigned keyboard_discovery_count(void){
    unsigned visible=0;
    for(unsigned i=0;i<count;i++)visible+=devices[i].route!=AMBIGUOUS;
    return visible;
}
bool keyboard_discovery_device(unsigned index,bluetooth_setup_device_t *out){
    for(unsigned i=0;i<count;i++){
        scan_entry *e=&devices[i];
        if(e->route==AMBIGUOUS || index--!=0)continue;
        out->scan_id=scan_id();
        out->route=e->route==CLASSIC?2:e->route==LE_RANDOM?1:0;
        snprintf(out->address,sizeof out->address,"%s",bd_addr_to_str(e->address));
        snprintf(out->name,sizeof out->name,"%s",e->name);
#if BT_MOUSE_BLE
        out->ble=e->route!=CLASSIC;
#endif
        return true;
    }
    return false;
}

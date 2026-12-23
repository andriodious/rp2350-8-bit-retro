// SPDX-License-Identifier: GPL-3.0-only
#include "mouse_host.h"
#if BT_MOUSE_BLE
#include "mouse_ble.h"
#include "keyboard_discovery.h"
#include "mouse_bond_store.h"
// BLE uses a separate key store. Never put its keys in the Classic link DB.
static unsigned le_misses;
#if PRESTO_USB_LAB
static unsigned attempts,links,losses,started_ms,ready_ms,down_ms,input_ms;
static bool radio_available;
extern uint8_t lab_sm_event, lab_sm_status, lab_sm_reason, lab_hci_reason, lab_down_phase;
extern unsigned lab_pair_retries(void),lab_ble_phase(void),lab_ble_timeout(void);
#endif
static bool le_selected,le_established;
static uint8_t le_type;
#else
#define le_selected false
#endif
#include "mouse_input.h"
#include "controller_store.h"
#include "pico/time.h"
#include <stdio.h>
#include <string.h>

static bd_addr_t address;
static uint16_t cid;
static bool ready,enabled,connecting,connected,valid,bonded;
static uint32_t deadline;
static unsigned error,reports,invalid,dropped;
static uint32_t now(void){return to_ms_since_boot(get_absolute_time());}
bool mouse_host_busy(void){
#if BT_MOUSE_BLE
    if(mouse_ble_busy())return true;
#endif
    return connecting;
}
bool mouse_host_saved(void){return bonded;}
bool mouse_host_owns(const bd_addr_t a){
    static const bd_addr_t zero={0};
    return memcmp(address,zero,6)&&!memcmp(address,a,6);
}
void mouse_host_init(const btstack_link_key_db_t *db){
    link_key_t k;uint8_t type;
    bonded=mouse_store_bond(address,k,&type);
    if(bonded)db->put_link_key(address,k,(link_key_type_t)type);
    enabled=true;deadline=now()+5500;
}
bool mouse_host_save(bd_addr_t a,link_key_t k,link_key_type_t t,const btstack_link_key_db_t *db){
    if(!mouse_host_owns(a))return false;
    if(!le_selected&&enabled&&(connecting||connected)){
        mouse_store_set_bond(a,k,(uint8_t)t);
        db->put_link_key(a,k,t);bonded=true;
    }
    return true;
}
bool mouse_host_delete(bd_addr_t a){
    if(!mouse_host_owns(a))return false;
    if(!le_selected){mouse_store_forget();bonded=false;}return true;
}

// Parse once per connection. Cache offsets, never pointers into BTstack's
// movable descriptor pool. Only relative X/Y and the first three buttons.
typedef struct {uint16_t id,offset;uint8_t bits;} Field;
static Field fields[5];
static bool layout(const uint8_t *data,unsigned len){
    memset(fields,0,sizeof fields);
    if(!data||!len)return false;
    btstack_hid_usage_iterator_t it;
    btstack_hid_usage_iterator_init(&it,data,len,HID_REPORT_TYPE_INPUT);
    while(btstack_hid_usage_iterator_has_more(&it)){
        btstack_hid_usage_item_t u;
        btstack_hid_usage_iterator_get_item(&it,&u);
        if(!u.size||u.size>16||(u.descriptor_item.item_value&3)!=2)continue;
        unsigned i;
        if(u.usage_page==1 && (u.usage==48||u.usage==49) &&
           (u.descriptor_item.item_value&4) && u.global_logical_minimum<0)i=u.usage-48;
        else if(u.usage_page==9 && u.usage>=1 && u.usage<=3)i=u.usage+1;
        else continue;
        if(!fields[i].bits)fields[i]=(Field){u.report_id,u.bit_pos,u.size};
    }
    return fields[0].bits&&fields[1].bits&&fields[2].bits;
}
static MouseSample fifo[16];
static unsigned head,count;
static uint8_t raw_buttons,buttons,blocked;
// Only physical mouse reports enter this recogniser. The queue stores HID
// button bits (Select=1, Adjust=2, Menu=4) after resolving a chord.
enum { SIDE_MASK=3, MIDDLE=4, CHORD_MS=40 };
static enum { NORMAL, POSSIBLE_CHORD, MENU_CHORD, WAIT_UP } chord;
static uint32_t side_at;
static bool released=true;
static int clamp(int n){return n>2047?2047:n< -2047?-2047:n;}
static void queue_mouse(unsigned raw,int dx,int dy){
    unsigned next=raw, sides=raw&SIDE_MASK;
    if(chord==POSSIBLE_CHORD){
        // The deferred side press is still the last queue entry. Replace
        // it in place, retaining even small movements during the click.
        if((uint32_t)(now()-side_at)>=CHORD_MS || !sides || (raw&MIDDLE))
            chord=NORMAL;
        else if(sides==SIDE_MASK){
            chord=MENU_CHORD;
            fifo[(head+count-1)%16].buttons=buttons=MIDDLE;
        }else if(sides!=raw_buttons)chord=NORMAL;
    }
    if(chord==NORMAL&&raw_buttons==0){
        if(sides==SIDE_MASK)chord=MENU_CHORD;
        else if(raw==1||raw==2){chord=POSSIBLE_CHORD;side_at=now();}
    }
    if(chord==MENU_CHORD){
        // Releasing either side releases Menu. Ignore the remaining side
        // until both switches are up, including contact bounce.
        if(sides!=SIDE_MASK)chord=WAIT_UP;
        else next=MIDDLE;
    }
    if(chord==WAIT_UP){
        next=raw&MIDDLE;
        if(!sides)chord=NORMAL;
    }
    raw_buttons=raw;
    if(!dx&&!dy&&next==buttons)return;
    // Preserve clicks shorter than the 20 ms radio period. Never lose final release.
    if(!count||buttons!=next){
        if(count==16){head=(head+1)%16;count--;dropped++;}
        fifo[(head+count++)%16]=(MouseSample){0,0,next};
    }
    MouseSample *s=&fifo[(head+count-1)%16];
    s->x=clamp(s->x+dx);s->y=clamp(s->y+dy);buttons=next;
    // Start a real drag immediately, allowing two counts of switch jitter.
    if(chord==POSSIBLE_CHORD&&(s->x>2||s->x< -2||s->y>2||s->y< -2))chord=NORMAL;
}
// Classic carries an A1 prefix and an optional report ID. BTstack HIDS
// supplies the report reference ID (zero for unnumbered) before the payload.
static void decode_report(const uint8_t *p,unsigned len,bool le){
    if(!valid||!enabled||!p||len<2||len>1024||le!=le_selected||(!le&&*p!=0xa1))return;
    int delta[2]={0};unsigned next=raw_buttons;bool match=false;
    for(unsigned i=0;i<5;i++){
        Field f=fields[i];if(!f.bits)continue;
        unsigned bit=8+f.offset;
        if(le){
            unsigned id=f.id==HID_REPORT_ID_UNDEFINED?0:f.id;
            if(id!=p[0])continue;
        }else if(f.id!=HID_REPORT_ID_UNDEFINED){if(f.id!=p[1])continue;bit+=8;}
        if(bit+f.bits>len*8){invalid++;return;}
        match=true;
        unsigned v=0;
        for(unsigned j=0;j<f.bits;j++)v|=((p[(bit+j)/8]>>((bit+j)%8))&1u)<<j;
        if(i<2)delta[i]=(int)v-((v>>(f.bits-1))?(1<<f.bits):0);
        else if(v)next|=1u<<(i-2);
        else next&=~(1u<<(i-2));
    }
    if(!match)return;
    reports++;
    queue_mouse(next,delta[0],delta[1]);
}
static void report(const uint8_t *p,unsigned len){decode_report(p,len,false);}
bool mouse_take(MouseSample *out,bool accept){
    if(!accept||!valid||!enabled){
        count=0;
        chord=(raw_buttons&SIDE_MASK)?WAIT_UP:NORMAL;
        blocked=buttons=raw_buttons&MIDDLE;
        if(released)return false;
        released=true;*out=(MouseSample){0};return true;
    }
    if(!count)return false;
    if(chord==POSSIBLE_CHORD&&count==1){
        if((uint32_t)(now()-side_at)<CHORD_MS)return false;
        chord=NORMAL;
    }
    *out=fifo[head];head=(head+1)%16;count--;
    blocked&=out->buttons;
    out->buttons&=~blocked;
    released=!out->buttons;
    return true;
}
static void reset_input(void){valid=false;raw_buttons=buttons=blocked=0;count=0;chord=NORMAL;}
static void retry(unsigned ms){
    reset_input();connecting=connected=false;cid=0;deadline=now()+ms;
}
#if BT_MOUSE_BLE
bool mouse_host_restore_ble(const bd_addr_t a,uint8_t type){
    bd_addr_t other;link_key_t k;uint8_t t;
    static const bd_addr_t zero;
    if(bonded||le_selected||type>1||!memcmp(a,zero,6)||
       (type==1&&(a[0]&0xc0)!=0xc0)||
       (keyboard_store_bond(other,k,&t)&&!memcmp(other,a,6))||
       (controller_store_bond(other,k,&t)&&!memcmp(other,a,6)))return false;
    memcpy(address,a,6);
    le_type=type;
    le_selected=le_established=enabled=true;
    le_misses=error=0;
    retry(5500); // share the existing Wi-Fi gate and radio arbiter
    return true;
}
bool mouse_ble_layout(const uint8_t *desc,unsigned len){
    return le_selected&&enabled&&connecting&&layout(desc,len);
}
void mouse_ble_input(const uint8_t *p,unsigned len){
#if PRESTO_USB_LAB
    if(le_selected&&connected)input_ms=now();
#endif
    if(le_selected&&connected)decode_report(p,len,true);
}
void mouse_ble_link(bool up,unsigned status){
    if(!le_selected)return;
    error=status;
    if(up&&enabled&&connecting){
#if PRESTO_USB_LAB
        links++;ready_ms=now();
#endif
        valid=connected=le_established=true;
        le_misses=0;
        connecting=false;
    }else{
        // No repeated automatic pairing after a failed first attempt.
        if(!le_established || status==254 || status==MOUSE_BOND_LOST)enabled=false;
        // Sleep and loss of range are normal. Keep the radio free between
        // bounded retries, with the shortest wait after a live disconnect.
#if PRESTO_USB_LAB
        if(connected){losses++;down_ms=now();}
#endif
        // Short automatic probes leave Classic free between attempts.
        // Five probes total 1950 ms in 25950 ms vs 750 in 9000.
        unsigned wait=1000;
        if(enabled&&le_established&&!connected){
            if(le_misses<3)le_misses++;
            wait=le_misses==1?2500:4800;
        }
        retry(wait);
    }
}
static int connect_le(bool probe){
    reset_input();enabled=connecting=true;error=0;
#if PRESTO_USB_LAB
    attempts++;started_ms=now();
#endif
    int result=mouse_ble_connect(address,le_type,probe);
    if(result!=200&&connecting)mouse_ble_link(false,255);
    return result;
}
#endif
static void connect_mouse(void){
    reset_input();connecting=true;deadline=now()+20000;
    error=hid_host_connect(address,HID_PROTOCOL_MODE_REPORT,&cid);
    if(error)retry(30000);
}
void mouse_host_frame(bool available){
#if BT_MOUSE_BLE
    if(le_selected||mouse_ble_active()){
#if PRESTO_USB_LAB
        radio_available=ready&&available;
#endif
        mouse_ble_frame();
        if(ready&&available&&le_selected&&le_established&&enabled&&!connected&&
           !connecting&&!mouse_ble_active()&&(int32_t)(now()-deadline)>=0)connect_le(le_misses!=0||error!=0);
        return;
    }
#endif
    if(!ready||connected||(!connecting&&(!enabled||!bonded))||(int32_t)(now()-deadline)<0)return;
    if(connecting){if(cid)hid_host_disconnect(cid);error=255;retry(30000);return;}
    if(available&&bonded)connect_mouse();
}
int mouse_host_command(const char *s,bool available,const btstack_link_key_db_t *db){
#if BT_MOUSE_BLE
    if(le_selected){
        if(!strcmp(s,"disconnect")||!strcmp(s,"forget")){
            enabled=false;
            le_misses=0;
            retry(0);
            if(!strcmp(s,"forget")){
                mouse_ble_forget();
                le_selected=le_established=false;
                memset(address,0,sizeof address);
                error=0;
            }else mouse_ble_disconnect();
            return 200;
        }
        if(error==MOUSE_BOND_LOST)return 409;
        if(!strcmp(s,"reconnect")){
            if(!ready||!available||mouse_ble_active())return 409;
            le_misses=0;
            return connect_le(false);
        }
        // A failed first attempt may be replaced by a fresh scan selection.
        // Keep an established session until the user explicitly forgets it.
        if(strncmp(s,"connect ",8))return 409;
    }
    if(mouse_ble_active())return 409;
    if(!le_selected&&!strcmp(s,"forget")&&mouse_bond_error()&&!bonded){
        mouse_bond_stage(NULL);return 200;
    }
#endif
    if(!strcmp(s,"disconnect")||!strcmp(s,"forget")){
        enabled=false;reset_input();
        if(cid)hid_host_disconnect(cid);
        if(connecting)retry(30000);
        if(!strcmp(s,"forget")){
            db->delete_link_key(address);mouse_store_forget();bonded=false;
        }
        return 200;
    }
    if(connecting||connected||cid)return 409;
    if(!strcmp(s,"reconnect")){
        if(!bonded)return 404;
        enabled=true;deadline=now();return 200;
    }
    bd_addr_t a,other;link_key_t k;uint8_t type;
    if(strncmp(s,"connect ",8)||strlen(s+8)!=17||!sscanf_bd_addr(s+8,a))return 400;
    static const bd_addr_t zero={0};
    if(!memcmp(a,zero,6))return 400;
    if(!ready||!available||(bonded&&!mouse_host_owns(a)))return 409;
    if((keyboard_store_bond(other,k,&type)&&!memcmp(a,other,6))||
       (controller_store_bond(other,k,&type)&&!memcmp(a,other,6)))return 409;
#if BT_MOUSE_BLE
    // Match by raw address and the address type from the completed scan.
    // A stale or ambiguous result must not silently fall back to Classic.
    uint8_t type_from_scan;
    bool le_match=mouse_discovery_le_type(a,&type_from_scan);
    if(le_established){
        if(!le_match || type_from_scan!=le_type || memcmp(address,a,6))return 409;
        return connect_le(false); // The selected, established peer only.
    }
    if(bonded&&le_match)return 409;
    if(!bonded){
        if(le_match){
            if(le_selected&&(type_from_scan!=le_type||memcmp(address,a,6)))mouse_ble_forget();
            le_type=type_from_scan;
            memcpy(address,a,6);le_selected=true;le_established=false;
            return connect_le(false);
        }
        if(!mouse_discovery_classic(a))return 409;
        if(le_selected){mouse_ble_forget();le_selected=false;}
    }
#endif
    memcpy(address,a,6);enabled=true;connect_mouse();return error?500:200;
}
bool mouse_host_event(uint8_t *p,uint16_t size){
    if(size<2)return false;
    bd_addr_t a;
    if(p[0]==BTSTACK_EVENT_STATE&&size>=3){
        ready=btstack_event_state_get_state(p)==HCI_STATE_WORKING;
        if(!ready)retry(5500);
        return false;
    }
    if(p[0]==HCI_EVENT_PIN_CODE_REQUEST&&size>=8){
        hci_event_pin_code_request_get_bd_addr(p,a);if(!mouse_host_owns(a))return false;
        if(!le_selected&&enabled&&connecting)gap_pin_code_response(a,"0000");else gap_pin_code_negative(a);
        return true;
    }
    if(p[0]==HCI_EVENT_USER_CONFIRMATION_REQUEST&&size>=12){
        hci_event_user_confirmation_request_get_bd_addr(p,a);if(!mouse_host_owns(a))return false;
        if(!le_selected&&enabled&&connecting)gap_ssp_confirmation_response(a);else gap_ssp_confirmation_negative(a);
        return true;
    }
    if(p[0]!=HCI_EVENT_HID_META||size<5)return false;
    uint16_t id;
    switch(p[2]){
    case HID_SUBEVENT_INCOMING_CONNECTION:
        if(size<13)return true;
        hid_subevent_incoming_connection_get_address(p,a);if(!mouse_host_owns(a))return false;
        id=hid_subevent_incoming_connection_get_hid_cid(p);
        if(!enabled||!bonded||cid||connecting||connected)hid_host_decline_connection(id);
        else{
            cid=id;connecting=true;deadline=now()+20000;
            error=hid_host_accept_connection(id,HID_PROTOCOL_MODE_REPORT);
            if(error)retry(30000);
        }
        return true;
    case HID_SUBEVENT_CONNECTION_OPENED:
        if(size<15)return true;
        hid_subevent_connection_opened_get_bd_addr(p,a);if(!mouse_host_owns(a))return false;
        id=hid_subevent_connection_opened_get_hid_cid(p);
        if(!connecting||!enabled||id!=cid){
            if(!hid_subevent_connection_opened_get_status(p))hid_host_disconnect(id);
            if(id==cid)retry(30000);
            return true;
        }
        error=hid_subevent_connection_opened_get_status(p);
        if(error)retry(30000);else{connecting=false;connected=true;}
        return true;
    case HID_SUBEVENT_DESCRIPTOR_AVAILABLE:
        if(size<6)return true;
        if(!cid||hid_subevent_descriptor_available_get_hid_cid(p)!=cid)return false;
        error=hid_subevent_descriptor_available_get_status(p);
        valid=!error&&layout(hid_descriptor_storage_get_descriptor_data(cid),hid_descriptor_storage_get_descriptor_len(cid));
        if(!valid){if(!error)error=254;enabled=false;hid_host_disconnect(cid);}
        return true;
    case HID_SUBEVENT_REPORT:
        if(size<7)return true;
        if(!cid||hid_subevent_report_get_hid_cid(p)!=cid)return false;
        {unsigned n=hid_subevent_report_get_report_len(p);
         const uint8_t *data=hid_subevent_report_get_report(p);
         if(n<=size-(unsigned)(data-p))report(data,n);else invalid++;}
        return true;
    case HID_SUBEVENT_CONNECTION_CLOSED:
        if(!cid||hid_subevent_connection_closed_get_hid_cid(p)!=cid)return false;
        retry(3000);return true;
    default:return false;
    }
}
const char *mouse_host_boot_status(void){
    if(connected&&valid)return "CONNECTED";
    if(connecting||connected)return "CONNECTING";
#if BT_MOUSE_BLE
    if(le_selected&&error==MOUSE_BOND_LOST)return "PAIR AGAIN";
    if(le_selected&&le_established&&enabled)return "WAITING TO CONNECT";
#endif
    if(error==255)return "TIMED OUT";
    if(error==254||(!enabled&&error))return "FAILED";
    if(!bonded&&!le_selected)return "NOT CONFIGURED";
    if(!enabled)return "DISCONNECTED";
    return "WAITING TO CONNECT";
}
void mouse_host_state(bluetooth_setup_state_t *out){
    memset(out,0,sizeof *out);
#if BT_MOUSE_BLE
    out->ble=le_selected;out->error=error;
    out->saving=mouse_bond_pending();out->save_error=mouse_bond_error();
#endif
    if(le_selected||bonded||connected||connecting)snprintf(out->address,sizeof out->address,"%s",bd_addr_to_str(address));
    out->connected=connected&&valid;out->connecting=connecting||(connected&&!valid);
    out->remembered=bonded;out->reconnect=enabled;out->reports=reports;
#if BT_MOUSE_BLE
    if(le_selected)out->remembered=mouse_bond_saved();
#endif
}
void mouse_host_json(char *out,size_t size){
    bluetooth_setup_state_t s;mouse_host_state(&s);
    const char *session="",*storage="";
#if BT_MOUSE_BLE
    storage=s.saving?",\"saving\":true":s.save_error?",\"save_error\":true":"";
    session=le_selected&&le_established?",\"established\":true":",\"established\":false";
#endif
    snprintf(out,size,",\"bluetooth_mouse\":{\"transport\":\"%s\",\"state\":\"%s\",\"address\":\"%s\",\"remembered\":%s,\"reconnect\":%s,\"reports\":%u,\"error\":%u,\"invalid_reports\":%u,\"dropped\":%u%s%s}",
        le_selected?"BLE":"Classic",!ready?"starting":s.connected?"connected":s.connecting?"connecting":"idle",s.address,
        s.remembered?"true":"false",enabled?"true":"false",reports,error,invalid,dropped,storage,session);
}

#if PRESTO_USB_LAB && BT_MOUSE_BLE
int lab_mouse_stats(char *out,size_t size,int n){
    if(n<1 || (size_t)n>=size || out[n-1]!='}')return -1;
    uint32_t ms=now();
    int32_t left=(int32_t)(deadline-ms);
    unsigned retry_ms=le_selected&&enabled&&!connecting&&!connected&&left>0?(unsigned)left:0;
    int k=snprintf(out+n-1,size-n+1,
        ",\"ble\":{\"ms\":%u,\"phase\":%u,\"timeout_phase\":%u,\"radio_ok\":%u,"
        "\"retry_ms\":%u,\"misses\":%u,\"attempts\":%u,\"links\":%u,\"losses\":%u,"
        "\"start_ms\":%u,\"ready_ms\":%u,\"down_ms\":%u,\"input_ms\":%u,\"error\":%u,\"reports\":%u,"
        "\"pair_retries\":%u,\"security\":[%u,%u,%u,%u,%u]}}",
        (unsigned)ms,lab_ble_phase(),lab_ble_timeout(),(unsigned)radio_available,
        retry_ms,le_misses,attempts,links,losses,started_ms,ready_ms,down_ms,input_ms,error,reports,
        lab_pair_retries(),lab_sm_event,lab_sm_status,lab_sm_reason,lab_hci_reason,lab_down_phase);
    return k<0?-1:n-1+k;
}
#endif
#if PRESTO_MOUSE_ROUTER
#include "mouse_router.inc"
#endif

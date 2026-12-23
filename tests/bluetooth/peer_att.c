#include "btstack.h"
#include "ble/att_dispatch.h"
#include "mouse_gap.inc"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static btstack_packet_handler_t rx;
static unsigned clients, requests;
static att_connection_t link_att = {.mtu=23,.max_mtu=64};
static uint8_t reply[128];
static uint16_t len;
void l2cap_register_fixed_channel(btstack_packet_handler_t h,uint16_t cid){assert(cid==4);rx=h;}
void l2cap_request_can_send_fix_channel_now_event(hci_con_handle_t h,uint16_t c){assert(0);}
bool l2cap_can_send_fixed_channel_packet_now(hci_con_handle_t h,uint16_t c){return true;}
static void client(uint8_t t,uint16_t c,uint8_t*p,uint16_t n){clients++;}
static void server(uint8_t t,uint16_t c,uint8_t*p,uint16_t n){
 requests++;len=att_handle_request(&link_att,p,n,reply);
}
#define send(p) rx(ATT_DATA_PACKET,1,p,sizeof(p))
int main(void){
 uint8_t mtu[]={2,64,0},find[]={0x10,1,0,255,255,0,0x28},name[]={10,3,0},missing[]={10,4,0},write[]={18,3,0,1},notify[]={27,1,0,1};
 att_dispatch_register_client(client);
 send(mtu);send(find);send(name);send(notify);
 assert(clients==1&&!requests);
 puts("Client only: 3 peer requests unanswered, notification delivered");
 att_set_db(mouse_gap_db);att_dispatch_register_server(server);
 send(mtu);assert(len==3&&reply[0]==3);
 send(find);assert(len>=8&&reply[0]==17);
 send(name);assert(len==7&&reply[0]==11&&!memcmp(reply+1,"Presto",6));
 send(missing);assert(len==5&&reply[0]==1);
 send(write);assert(len==5&&reply[0]==1&&reply[4]==3);
 send(notify);assert(clients==2&&requests==5);
 puts("Peer handler: MTU, service, name, missing handle, read-only protection and HID routing passed");
}
bool hci_can_send_acl_le_packet_now(void){return true;}
void hci_dump_log(int level,const char *fmt,...){}

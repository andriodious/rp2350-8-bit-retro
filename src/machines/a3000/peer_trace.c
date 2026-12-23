// SPDX-License-Identifier: GPL-3.0-only
// Lab only. Never retain report data or device identifiers.
#include "btstack.h"
#include "pico/time.h"
unsigned peer_requests,peer_last_opcode,peer_last_response,peer_ms;
extern uint16_t __real_att_handle_request(att_connection_t *,uint8_t *,uint16_t,uint8_t *);
uint16_t __wrap_att_handle_request(att_connection_t *conn,uint8_t *req,uint16_t n,uint8_t *reply){
    unsigned opcode=n?req[0]:0;
    uint16_t len=__real_att_handle_request(conn,req,n,reply);
    if(n && reply){
        peer_requests++;
        peer_last_opcode=opcode;
        peer_last_response=len && len<=conn->mtu ? reply[0] : 0;
        peer_ms=to_ms_since_boot(get_absolute_time());
    }
    return len;
}

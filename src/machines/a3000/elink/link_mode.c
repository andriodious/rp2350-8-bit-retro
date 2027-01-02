#include "config.h"
#include "hardware/structs/watchdog.h"
#include "role_boot.h"
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "lwip/udp.h"
#include "lwip/netif.h"
#include "board.h"
#include "panel.h"
#ifdef LINK_NATIVE
#include "native/core.c"
#endif
static Panel state;
#ifndef LINK_RGB
static uint32_t pixels[2][240][61];
static const uint16_t *rows[2][481];
#endif
static uint32_t last,next;
int live_reply(uint8_t *);
#include "native/runtime.inc"
#ifdef LINK_RGB
#include "rgb/display.inc"
#endif
#include "presto_bluetooth.h"
#include "hardware/watchdog.h"
unsigned link_role;
extern unsigned board_touch(unsigned *,unsigned *);
extern void link_keys(void);
static void link_receive(void *ctx,struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *addr,u16_t port){
 if(p){native_rx(pcb,p,addr,port);pbuf_free(p);}
}
extern bool link_saved_join(void);
static void restart_normal(void){
 watchdog_reboot(0,0,0);
 for(;;)tight_loop_contents();
}
// A cold selection precedes all standard guest, writable media and Agent setup.
// An untouched boot falls through. Once selected, the only exit is a reset.
#include "return.h"
static LinkReturn back;
bool link_back_tap(unsigned x,unsigned y,uint32_t now){
    if(!state.back)return false;
    if(x<270 || x>=468 || y<10 || y>=70){back.armed=false;return false;}
    return_update(&back,true,now);
    if(return_confirm(&back,now))restart_normal();
    return true;
}
void link_select(size_t bytes){
 // The launcher chain-loads this image, so use the hardware reset reason.
 unsigned role=link_take_role(&watchdog_hw->scratch[0],watchdog_hw->reason!=0);
 if(!role || bytes<(8u<<20)||board_psram()!=(uint8_t*)0x11000000u)return;
 unsigned x,y;
 link_role=role;
 extern char __link_begin[],__link_end[];
 memset(__link_begin,0,(uintptr_t)__link_end-(uintptr_t)__link_begin);
 memset(screens,0,sizeof(Screen)*2);
 state.wifi="BOOTING";
 gpio_init(BOARD_BOOT_BUTTON_PIN);gpio_pull_up(BOARD_BOOT_BUTTON_PIN);
 extern void link_ring_init(uint32_t (*)[241]);
 extern uint32_t (*const link_queue)[241];
 link_ring_init(link_queue);
 init_screen();
 for(int i=0;board_touch(&x,&y);i++){if(i>=500)restart_normal();sleep_ms(10);}
 audio_set(0,25);audio_running=audio_start();
 native_start();
 if(cyw43_arch_init())restart_normal();
 cyw43_arch_enable_sta_mode();
 bool online=false,bt=false;
 uint32_t retry=0,attempts=0;
    struct udp_pcb *pcb=udp_new();
    if(!pcb || udp_bind(pcb,IP_ADDR_ANY,49221)!=ERR_OK)restart_normal();
    udp_recv(pcb,link_receive,NULL);
    while(true){
        cyw43_arch_poll();
        if((int32_t)(to_ms_since_boot(get_absolute_time())-next)>=0){
            if(online)state.wifi=cyw43_tcpip_link_status(&cyw43_state,CYW43_ITF_STA)==CYW43_LINK_UP ? ip4addr_ntoa(netif_ip4_addr(netif_default)):"DISCONNECTED";
            refresh();
        }
        uint32_t now=to_ms_since_boot(get_absolute_time());
        int status=cyw43_tcpip_link_status(&cyw43_state,CYW43_ITF_STA);
        if(status==CYW43_LINK_UP){
            if(!online){
                cyw43_wifi_pm(&cyw43_state,CYW43_NONE_PM);
                online=true;
                attempts=0;
            }
        }else{
            if(online){ online=false; retry=now+1500; state.wifi="RECONNECTING"; }
            if((int32_t)(now-retry)>=0){
                state.wifi=link_saved_join()?"AUTO JOIN":"CHECK WIFI";
                retry=now+(attempts++<2?20000:60000);
            }else if(status==CYW43_LINK_BADAUTH)state.wifi="AUTH / RETRY";
        }
        if(online&&!bt){presto_bluetooth_start();bt=true;}
        if(bt)presto_bluetooth_boot_poll();
        link_keys();
        native_loop(pcb,online,now);
        // A flight uses the existing two-pilot End handshake instead.
        bool local_exit=(!playing||fault)&&!session.wire.ended;
        return_update(&back,local_exit,now);
        state.back=local_exit?(back.armed?2:1):0;
        // Keep echoing End long enough for both pilots to see acknowledgement.
        static unsigned ending;
        if(session.wire.ended){
            if(!ending)ending=now;
            if(now-ending>(session.ack?2000u:5000u))restart_normal();
        }
    }
}

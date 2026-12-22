// SPDX-License-Identifier: GPL-3.0-only
// Exercise the firmware and SDK retry policy together. DNS, UDP, Wi-Fi and
// monotonic time are simulated. Run each case in its own process.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "trial.h"
#include "drive.h"
#include "lwip/apps/sntp.h"
#include "lwip/dns.h"
#include "lwip/timeouts.h"
#include "lwip/udp.h"

static Bus machine;
static Arm cpu;
static u32 ram[RAM_SIZE/4],rom[ROM_SIZE/4];
static uint8_t floppy[819200];
static uint64_t us;
static bool online;
static unsigned names,packets,lookups,allocations,random_value;
static const char *servers[]={"pool.ntp.org","1.pool.ntp.org"};
static bool net_boot_has_address(void){return online;}
static uint64_t time_us_64(void){return us;}
unsigned test_random(void){return random_value;}
static void select_server(u8_t slot,const char *name){
    assert(slot==0 && names<2 && !strcmp(name,servers[names]));
    names++;
    sntp_setservername(slot,name);
}
#define sntp_setservername select_server
#include "clock.c"
#undef sntp_setservername

// One SNTP timer at a time, including across fallback and successful replies.
static sys_timeout_handler pending;
static u32_t delay_ms;
static uint64_t deadline;
void sys_timeout(u32_t ms,sys_timeout_handler fn,void *arg){
    assert(!pending && !arg);
    pending=fn;delay_ms=ms;deadline=us+1000ull*ms;
}
void sys_untimeout(sys_timeout_handler fn,void *arg){
    assert(!arg);
    if(pending==fn)pending=NULL;
}
static void fire(unsigned ms){
    assert(pending && delay_ms==ms && us<=deadline);
    us=deadline;
    clock_poll(&machine);
    sys_timeout_handler fn=pending;
    pending=NULL;fn(NULL);
}

static struct udp_pcb pcb;
static udp_recv_fn receive;
static struct pbuf buf;
static _Alignas(4) u8_t msg[48],origin[8];
static ip_addr_t server;
const ip_addr_t ip_addr_any={0};
static dns_found_callback dns_pending;
static bool defer_dns;
err_t dns_gethostbyname(const char *name,ip_addr_t *addr,dns_found_callback callback,void *arg){
    assert(online && !arg && !strcmp(name,servers[lookups?1:0]));
    lookups++;
    if(defer_dns){dns_pending=callback;return ERR_INPROGRESS;}
    IP_ADDR4(addr,192,0,2,lookups==1?1:2);
    return ERR_OK;
}
struct udp_pcb *udp_new_ip_type(u8_t type){assert(online && !allocations);allocations++;return &pcb;}
void udp_recv(struct udp_pcb *p,udp_recv_fn fn,void *arg){assert(p==&pcb && !arg);receive=fn;}
void udp_remove(struct udp_pcb *p){assert(0);}
err_t udp_bind(struct udp_pcb *p,const ip_addr_t *addr,u16_t port){assert(0);return ERR_ARG;}
struct pbuf *pbuf_alloc(pbuf_layer layer,u16_t len,pbuf_type type){
    assert(len==sizeof msg);
    buf.payload=msg;buf.len=buf.tot_len=len;return &buf;
}
u8_t pbuf_free(struct pbuf *p){assert(p==&buf);return 1;}
u8_t pbuf_get_at(const struct pbuf *p,u16_t i){assert(i<sizeof msg);return msg[i];}
u16_t pbuf_copy_partial(const struct pbuf *p,void *to,u16_t len,u16_t off){
    assert(off+len<=sizeof msg);memcpy(to,msg+off,len);return len;
}
err_t udp_sendto(struct udp_pcb *p,struct pbuf *b,const ip_addr_t *ip,u16_t port){
    assert(p==&pcb && b==&buf && port==123 && online);
    memcpy(origin,msg+40,8);server=*ip;packets++;return ERR_OK;
}

static const uint32_t valid_time=1797508800u;
static void reply(bool matching){
    u32_t seconds=lwip_htonl(valid_time+2208988800u);
    memset(msg,0,sizeof msg);
    msg[0]=(4<<3)|4;msg[1]=2;
    memcpy(msg+24,origin,8);
    if(!matching)msg[24]^=1;
    memcpy(msg+40,&seconds,4);
    receive(NULL,&pcb,&buf,&server,123);
    assert(clock_synced()==matching);
    assert(pending && delay_ms==(matching?3600000u:3000u));
}
static uint64_t soft_time(void){
    uint64_t value=0;
    memcpy(&value,(uint8_t*)ram+0x80a2c,5);
    return value;
}
static void desktop(const char *image,const char *adf){
    FILE *f=fopen(image,"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
    reset_bus(&machine,&cpu,ram,rom,ROM_SIZE);
    if(*adf){
        f=fopen(adf,"rb");assert(f && fread(floppy,1,sizeof floppy,f)==sizeof floppy);
        fclose(f);assert(mount_floppy(floppy));
    }
    for(unsigned i=0;i<START_STEPS;i+=4000)advance(&cpu,4000);
    machine.live=1;
    for(unsigned i=0;i<5;i++)advance(&cpu,800000);
    assert(!machine.reason && !machine.unmapped && machine.wimp);
}

int main(int argc,char **argv){
    assert(argc>=2);
    bool boot=!strcmp(argv[1],"desktop"),fast=!strcmp(argv[1],"online");
    bool loss=!strcmp(argv[1],"loss"),late=!strcmp(argv[1],"pending");
    defer_dns=!strcmp(argv[1],"dns");
    if(boot)desktop(argv[2],argv[3]);
    const uint64_t ref=((uint64_t)valid_time+2208988800ull)*100;
    // Outside the 30 s Bluetooth gate, the clock still requires an IP address.
    for(us=0;us<90000000;us+=1000000)clock_poll(&machine);
    assert(!pending && !allocations && !names && !clock_synced());
    if(!strcmp(argv[1],"offline")){puts("Clock offline without IP passed");return 0;}
    // The desktop gets its IP after 134 s, then receives the second reply
    // at 142.25 s. Other cases cross a 32-bit microsecond wrap mid-request.
    uint64_t base=boot?134000000:(1ull<<32)-1000000;
    us=base;online=true;random_value=fast?749:0;
    clock_poll(&machine);
    assert(allocations==1 && names==1 && !packets);
    unsigned jitter=fast?999:250;
    fire(jitter);
    assert(lookups==1 && packets==(defer_dns?0:1));
    clock_set(1);assert(!clock_synced());
    if(fast)reply(true);
    us=base+1999999;clock_poll(&machine);assert(names==1);
    us++;clock_poll(&machine);assert(names==(fast?1:2));
    if(late)reply(true); // Original request still valid after retargeting.
    if(loss || boot){
        reply(false); // Bad originate timestamp must leave the retry armed.
        const unsigned waits[]={5000,10000,20000,40000,80000,160000,300000,300000};
        for(unsigned i=0;i<(boot?1:8);i++){
            fire(3000);assert(packets==1+i);
            fire(waits[i]);assert(packets==2+i);
        }
        if(boot)assert(us==142250000 && soft_time()!=ref);
        reply(true);
    }
    if(defer_dns){
        assert(dns_pending && !pending);
        defer_dns=false;dns_pending(servers[0],NULL,NULL);
        fire(5000);assert(lookups==2 && packets==1);
        reply(true);
    }
    assert(clock_synced() && allocations==1);
    clock_poll(&machine);
    if(boot)assert(soft_time()==ref);
    us+=60000000;clock_poll(&machine);
    if(boot)assert(soft_time()==ref+6000);
    assert(names==(fast?1:2) && delay_ms==3600000);
    printf("Clock %s passed (DNS lookups %u, simulated UDP requests %u)\n",argv[1],lookups,packets);
}

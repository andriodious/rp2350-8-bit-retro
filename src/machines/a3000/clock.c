#include "clock.h"
#include <time.h>
#ifndef CLOCK_TEST
#include "pico/stdlib.h"
#include "lwip/apps/sntp.h"
#include "net_if.h"
#endif
static uint64_t start_us;
static uint32_t epoch;
bool clock_synced(void){return epoch!=0;}
void clock_set(uint32_t sec){
    if(sec<1577836800u)return;
    epoch=sec;start_us=time_us_64();
}
static unsigned bcd(unsigned n){return n/10*16+n%10;}
static void rtc_calendar(Bus *b,uint64_t cs){
    time_t sec=cs/100;
    struct tm tm;
    if(!gmtime_r(&sec,&tm))return;
    unsigned y=1900+tm.tm_year;
    uint8_t *nv=b->nv;
    nv[1]=bcd(cs%100);nv[2]=bcd(tm.tm_sec);nv[3]=bcd(tm.tm_min);nv[4]=bcd(tm.tm_hour);
    nv[5]=bcd(tm.tm_mday)|((y&3)<<6);nv[6]=bcd(1+tm.tm_mon)|(tm.tm_wday<<5);
    nv[63]+=y%100+y/100-nv[192]-nv[193];
    nv[192]=y%100;nv[193]=y/100;
}
void clock_poll(Bus *b){
#ifndef CLOCK_TEST
    static bool started, fallback;
    static uint64_t started_us;
    if(!started && net_boot_has_address()){
        sntp_setoperatingmode(SNTP_OPMODE_POLL);
        started_us=time_us_64();
        sntp_setservername(0,"pool.ntp.org");
        sntp_init();
        started=true;
    }else if(started && !epoch && !fallback && time_us_64()-started_us>=2000000ull){
        // Retarget only the next scheduled lookup. A pending reply can still
        // set the clock. Keep lwIP's single retry timer and exponential backoff.
        sntp_setservername(0,"1.pool.ntp.org");
        fallback=true;
    }
#endif
    if(!epoch||b->phase)return;
    uint64_t cs=(uint64_t)epoch*100+(time_us_64()-start_us)/10000;
    rtc_calendar(b,cs);
    // RISC OS 3.11 copies the RTC to a 40-bit soft clock at reset. DHCP can
    // complete after that read. Correct only this ROM's verified workspace.
    if(b->live && b->wimp && !b->reason && b->size==ROM_SIZE){
        volatile uint8_t *p=(volatile uint8_t*)b->ram+0x80a2c;
        uint64_t now=cs+220898880000ULL,old=0;
        for(int i=4;i>=0;i--)old=(old<<8)|p[i];
        if(now>old+100 || old>now+100){
            b->learning=b->poll_phase=0;
            code_write(b,0x80a2c,5);
            for(int i=0;i<5;i++)p[i]=now>>(8*i);
        }
    }
}

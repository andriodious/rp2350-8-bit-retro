// SPDX-License-Identifier: GPL-3.0-only
// Called only from the live main loop. Never dispatch inside SD or flash polling.
#include "usb_lab.h"
#define LAB_COLD __attribute__((noinline,section(".flashdata.lab")))
_Static_assert(ARC_USB_BYTES>=960,"USB lab_buf too small");
extern unsigned peer_requests,peer_last_opcode,peer_last_response,peer_ms;
LAB_COLD int lab_stats(char *out,size_t size){
    int n=snprintf(out,size,"{\"v\":1,\"machine\":\"a3000\",\"build\":\"" DIAG_VERSION "\","
        "\"reset_hw\":%u,\"wdt_marker\":%u,\"att\":[%u,%u,%u,%u],"
        "\"mhz\":%u,\"us\":%u,\"speed\":%u,\"steps\":%u,\"frames\":%u,\"guest_us\":%u,"
        "\"render_us\":%u,\"scan_us\":%u,\"faults\":%u,\"drop\":%u,\"stall\":%u,"
        "\"dma_late\":%u,\"pointer\":[%d,%d],\"keys\":%u,\"mouse\":%u,\"ack\":%u,"
        "\"disc_errors\":%u,\"hd4\":{\"mounted\":%s,\"writable\":%s,\"reads\":%u,\"writes\":%u,\"errors\":%u}}",
        lab_reset_reason,lab_wdt_expired,peer_requests,peer_last_opcode,peer_last_response,peer_ms,
        (unsigned)clock_get_hz(clk_sys)/1000000u,(unsigned)time_us_32(),speed_pct,
        (unsigned)machine.ticks,frames,guest_us,render_us,atomic_load(&scan_us),
        (unsigned)machine.unmapped,drops,stalls,atomic_load(&audio_late),
        pointer_x(&machine),pointer_y(&machine),(unsigned)machine.keys,(unsigned)machine.mouse,
        (unsigned)machine.acks,drive_errors,hd_capacity()?"true":"false",hd_writable()?"true":"false",
        hd_reads,hd_writes,hd_errors);
    return lab_mouse_stats(out,size,n);
}
LAB_COLD void lab_row(unsigned y,uint16_t *row){
    // Use core 0's published view. Do not touch core 1's latch or DMA buffers.
    unsigned boot=atomic_load(&boot_view);
    bool menu=atomic_load(&overlay)!=0;
    compose_row((menu||boot)?y/2:y*256/480,row,boot,menu,atomic_load(&desk_request));
    for(unsigned x=0;x<480;x++){
        uint32_t v=(uint32_t)row[x]<<16;
        __asm("rbit %0, %1":"+r"(v));
        row[x]=(uint16_t)v;
    }
}
static LAB_COLD bool lab_send(const void *data,unsigned len,unsigned start){
    const uint8_t *p=data;
    while(len){
        tud_task();
        if(!tud_cdc_connected() || time_us_32()-start>3000000u)return false;
        unsigned sent=tud_cdc_write(p,len);
        p+=sent;len-=sent;
        tud_cdc_write_flush();
        watchdog_update();
#ifdef A3000_HANG_TRAP
        ht_beat0++;
#endif
    }
    return true;
}
static LAB_COLD void lab_dispatch(const char *cmd){
    char *lab_buf=(char*)board_psram()+ARC_USB_OFFSET;
    unsigned start=time_us_32();
    bool preview=!strcmp(cmd,"preview");
    if(preview||!strcmp(cmd,"shot")){
        static const char header[]="SHOT 480 480\r\n";
        if(!lab_send(preview?"SHOT 120 120\r\n":header,sizeof header-1,start))return;
        unsigned step=preview?4:1;
        uint16_t *row=(uint16_t*)lab_buf;
        for(unsigned y=0;y<480;y+=step){
            lab_row(y,row);
            if(preview)for(unsigned x=0;x<120;x++)row[x]=row[x*4];
            if(!lab_send(lab_buf,960/step,start))return;
        }
        return;
    }
    if(!strcmp(cmd,"stats")){
        memcpy(lab_buf,"LAB ",4);
        int n=lab_stats(lab_buf+4,ARC_USB_BYTES-6);
        if(n>0 && n<ARC_USB_BYTES-6){
            memcpy(lab_buf+4+n,"\r\n",2);
            lab_send(lab_buf,n+6,start);
            return;
        }
    }
    bool ok=lab_is_power(cmd)?lab_power(cmd):lab_input(cmd);
    const char *reply=ok?"LAB OK\r\n":"LAB ERR\r\n";
    lab_send(reply,strlen(reply),start);
}
static LAB_COLD void lab_poll(void){
    static char line[64];
    static unsigned used;
    static bool bad;
    if(!tud_cdc_connected()){used=0;bad=false;return;}
    for(unsigned i=0;i<64 && tud_cdc_available();i++){
        int c=tud_cdc_read_char();
        if(c=='\r'||c=='\n'){
            line[used]=0;
            bool valid=!bad && !strncmp(line,"!lab ",5);
            bad=false;used=0;
            if(!*line)continue;
            lab_dispatch(valid?line+5:"");
            return;
        }
        if(c<32||c>126||used>=sizeof line-1)bad=true;
        else line[used++]=(char)c;
    }
}

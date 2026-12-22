// SPDX-License-Identifier: GPL-3.0-only
#include <stdlib.h>
#include "bus.h"
#include "drive.h"
#if BT_MOUSE_BLE
#include "arc_bt_memory.h"
#endif
#include <stdio.h>
#include <string.h>
#ifdef A3000_LIVE_LOG
#include "pl_live.h"
#include "pl_disc.h"
static bool shadow_active;
#endif
const uint8_t *disc;
static uint8_t *writable;
static uint32_t generation;
unsigned drive_reads,drive_errors;
static void disconnect_writer(void);
static int mount_image(const uint8_t *data,uint8_t *writer){
#ifdef A3000_LIVE_LOG
 if(shadow_active || pl_guest_running())return 0;
#endif
 // E-format, 80 tracks, two heads, five 1 KiB sectors. FileCore checks the map.
 if(memcmp(data+4,"\x0a\x05\x02\x02",4)||memcmp(data+20,"\x00\x80\x0c\x00",4))return 0;
 if(disc || (active && active->live))generation++;
 disconnect_writer();disc=data;writable=writer;
 // Only the tested FileCore root layout maps to the pilot's desktop coordinates.
 const uint8_t *entry=data+0x86d;
 jameson_file=!memcmp(entry,"Jameson\r",8) && !memcmp(entry+18,"\x1c\x01\x00\x00\x02\x1b\x00",7);
 jameson_reads=0;
#ifdef A3000_LIVE_LOG
 pl_live_mount();
#endif
 return 1;
}
int mount_floppy(const uint8_t *data){return mount_image(data,NULL);}
int mount_floppy_rw(uint8_t *data){return mount_image(data,data);}
static int put(Arm*c,u32 addr,const uint8_t*src,u32 len){
 if(addr>=0x2000000 || len>0x2000000-addr)return 0;
 Bus *b=active;
 // A large synchronous FileCore read can starve audio. Keep the original
 // order for overlapping buffers, small requests and misaligned transfers.
 uintptr_t start=(uintptr_t)src,ram=(uintptr_t)b->ram;
 bool bulk=len>=4096 && !((addr|len|start)&3) &&
           (start+len<=ram || start>=ram+RAM_SIZE);
 while(len){
  volatile u32 *dst=bus_ptr(c,addr,true);if(!dst)return 0;
  if(bulk && !b->learning){
   // Never cross a MEMC mapping or physical code-page boundary.
   unsigned n=4096-(addr&4095);if(n>len)n=len;
   n&=~15u;
   unsigned off=(unsigned)(dst-b->ram)*4;
   unsigned last=off|4095u;
   if(n && last-b->reg[0]>=81920+4095 && last-b->reg[3]>=256+4095){
    code_write(b,off,n);b->poll_phase=0;
    // bus_ptr charged the first word. Preserve guest transfer counters.
    b->logical+=n/4-1;b->ramwrites+=n/4-1;
    addr+=n;len-=n;
    // Read a short burst before switching between PSRAM source and destination. Keep volatile stores.
    do{
     u32 w,x,y,z;
     memcpy(&w,src,4);memcpy(&x,src+4,4);
     memcpy(&y,src+8,4);memcpy(&z,src+12,4);
     dst[0]=w;dst[1]=x;dst[2]=y;dst[3]=z;
     src+=16;dst+=4;n-=16;
    }while(n);
    continue;
   }
  }
  if(!(addr&3)&&len>=4){u32 v;memcpy(&v,src,4);bus_put(c,addr,v,dst,0);addr+=4;src+=4;len-=4;}
  else {bus_put(c,addr,*src,dst,1);addr++;src++;len--;}
 }
 return 1;
}
#ifdef A3000_LIVE_LOG
#include "pl_shadow.inc"
#endif
static inline int media_read(Arm *c,u32 dest,u32 at,u32 len){
#ifdef A3000_LIVE_LOG
 if(shadow_active)return pl_shadow_read(c,dest,at,len);
#endif
 return put(c,dest,disc+at,len);
}
static int transfer(Arm*c,u32 addr,u32 dest,u32 len){
 if(addr>819200||len>819200-addr)return 0;
 drive_reads++;return !len||media_read(c,dest,addr,len);
}
#include "harddisc.inc"
#include "adf_transfer.inc"
static void disconnect_writer(void){writable=NULL;commander_seq=0;commander_begin(false);}
int drive_call(Arm*c){
 u32*r=c->r;
#ifndef PICO_ON_DEVICE
 static uint8_t buf[819200];
 if(!disc&&!getenv("NOADF")){FILE*f=fopen("local/ELITE.ADF","rb");if(f){if(fread(buf,1,sizeof buf,f)==sizeof buf)mount_floppy(buf);fclose(f);}}
 fprintf(stderr,"%x ",r[15]);for(int j=0;j<8;j++)fprintf(stderr,"%x ",r[j]);fprintf(stderr,"%x\n",r[14]);
#endif

 if(r[15]==0x038e673c){active->virtual_floppy=1;r[3]=hd_reader?0x101:1;return 0;}
 unsigned err=0;
#ifdef HD_TRACE
 fprintf(stderr,"%x %x %x %x %x %x %x %x\n",r[15],r[0],r[1],r[2],r[3],r[4],r[5],r[6]);
#endif
 bool hd=hd_reader && (r[2]>>29)==4;
 if(r[15]==0x038e62b4){
 switch(r[0]){
 case 0: if(hd){
     if(!hd_read(c,r[5],0xdc0,32)||!hd_read(c,r[3],r[2]&0x1fffffff,r[4]))err=0xd3;
     break;
 }
 if(!disc || !media_read(c,r[5],4,32)||!transfer(c,r[2],r[3],r[4]))err=0xd3;break;
 case 1: // FileCore MiscOp PollChanged. Report changes until the caller catches up.
     r[3]=!disc?0x48:r[2]==generation?0x11:0x94;
     r[2]=generation;break;
 case 4:r[5]=100;break;
 }
 }else{
 switch(r[1]&15){
 case 0:r[2]+=r[4];r[4]=0;break;
 case 1:if(!adf_io(c,false))err=0xd3;break;
 case 2:if(hd?!hd_writable():!writable)err=0xc9;else if(!adf_io(c,true))err=0xd3;break;
 case 5:case 6:break;
 default:err=0xc9;break;
 }
 }
 if(err){drive_errors++;if(hd)hd_errors++;}
 u32 lr=r[14];r[0]=err;set_status(c,(lr&~VBIT)|(err?VBIT:0));c->r[15]=lr&PCMASK;return 1;
}

#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "spectrum.c"
#include "pacing.h"
static uint8_t ext[262144+32],buf[150000],tapestore[64];
static unsigned hash=1;
extern const uint8_t spectrum_elite[];
void spectrum_audio(const float *s,int n){
 while(n--){uint32_t v;assert(isfinite(*s));memcpy(&v,s++,4);hash=hash*31+v;}
}
static void frame(void){for(unsigned i=0;i<20;i++)spectrum_frame_slice(i);}
static void test(unsigned v){
 char path[64];snprintf(path,sizeof path,"perf/paging-%u.z80",v);
 FILE *f=fopen(path,"rb");assert(f);
 size_t n=fread(buf,1,sizeof buf,f);fclose(f);
 assert(spectrum_load_image(path,buf,n) && spectrum_is_128());
 assert(zx.freq_hz==3546894 && zx.ay.addr==7 && zx.ay.reg[7]==63);
 assert(zx.display_ram_bank==5 && zx.cpu.pc==0x8000);
 assert(mem_readptr(&zx.mem,0x4000)==zx.ram[5] && mem_readptr(&zx.mem,0x8000)==zx.ram[2]);
 assert(zx.ram[5]==hot_ram[0] && zx.ram[2]==hot_ram[1] && zx.ram[0]==hot_ram[2]);
 for(int i=0;i<8;i++)for(int j=0;j<i;j++)assert(zx.ram[i]!=zx.ram[j]);
 unsigned seen=0;
 for(unsigned i=0;i<60;i++){
  frame();assert(zx.blink_counter==i+1 && zx.scanline_y==0);
  assert(zx.border_color==4);
  unsigned b=zx.display_ram_bank;
  assert(b==5||b==7);
  seen|=1u<<b;
  assert(lines[100].attrs[0]==69 || lines[100].attrs[0]==70);
  hash=hash*31+zx.cpu.pc+zx.cpu.r;
 }
 assert(seen==160);
 for(int i=0;i<8;i++)assert(zx.ram[i][16383]==0xa0+i);
 uint16_t pc=zx.cpu.pc;uint8_t page=zx.last_mem_config;
 assert(!spectrum_load_z80(buf,n-1));
 buf[34]=9;assert(!spectrum_load_z80(buf,n));buf[34]=v==23?3:4;
 buf[32+v+2]=3;assert(!spectrum_load_z80(buf,n));buf[32+v+2]=10;
 assert(zx.cpu.pc==pc && zx.last_mem_config==page && zx.ram[7][16383]==0xa7);
 for(int i=0;i<32;i++){
  _zx_update_memory_map_zx128(&zx,i);
  assert(mem_readptr(&zx.mem,0xc000)==zx.ram[i&7]);
  assert(mem_readptr(&zx.mem,0)==zx.rom[(i>>4)&1]);
  assert(zx.display_ram_bank==((i&8)?7:5));
  uint8_t rom=mem_rd(&zx.mem,0);mem_wr(&zx.mem,0,~rom);assert(rom==mem_rd(&zx.mem,0));
  mem_wr(&zx.mem,0xd000,i);assert(zx.ram[i&7][4096]==i);
  if((i&7)==5)assert(mem_rd(&zx.mem,0x5000)==i);
  if((i&7)==2)assert(mem_rd(&zx.mem,0x9000)==i);
 }
 buf[35]=63;assert(spectrum_load_z80(buf,n));_zx_update_memory_map_zx128(&zx,0);
 assert(zx.memory_paging_disabled && zx.last_mem_config==63 && zx.display_ram_bank==7);
 spectrum_reset();assert(!zx.memory_paging_disabled && !zx.last_mem_config && zx.display_ram_bank==5);
 for(int i=0;i<8;i++)assert(!zx.ram[i][16383]);
 // Program the AY through OUT (C),A with a running tone.
 uint8_t tone[]={1,0xfd,0xff,0x3e,8,0xed,0x79,6,0xbf,0x3e,15,0xed,0x79,0x18,0xf1};
 memcpy(zx.ram[2],tone,sizeof tone);zx.pins=z80_prefetch(&zx.cpu,0x8000);
 frame();assert(zx.ay.reg[8]==15 && zx.tick_count==70908);
 for(unsigned i=245824;i<sizeof ext;i++)assert(ext[i]==0x5a);
 uint8_t tap[]={2,0,0,0};spectrum_media_storage(tapestore,sizeof tapestore);
 assert(spectrum_load_image("test.tap",tap,sizeof tap)&&!spectrum_is_128());
 assert(spectrum_load_z80(buf,n)&&spectrum_load_sna(spectrum_elite,49179)&&!spectrum_is_128());
 assert(zx.cpu.pc==0xd463);
 printf("PASS ext=%u banks, aliases, paging lock, screens, AY, reset, malformed input, 48K return, hash %08x\n",v,hash);
}
static void test_sna(void){
 for(unsigned top=0;top<8;top++){
  memset(buf,0,sizeof buf);buf[23]=42;buf[49179]=0x34;buf[49180]=0x88;buf[49181]=top|8;
  unsigned order[9]={5,2,top},count=3;
  for(unsigned b=0;b<8;b++)if(b!=5 && b!=2 && b!=top)order[count++]=b;
  for(unsigned i=0;i<count;i++)memset(buf+(i<3?27:31)+i*16384,order[i]+1,16384);
  unsigned size=31+count*16384;
  assert(spectrum_load_image("p4.sna",buf,size) && spectrum_is_128());
  assert(zx.cpu.sp==42 && zx.cpu.pc==0x8834 && zx.display_ram_bank==7);
  for(unsigned b=0;b<8;b++)assert(zx.ram[b][0]==b+1 && zx.ram[b][16383]==b+1);
  assert(mem_rd(&zx.mem,0xc000)==top+1);
  buf[49182]=1;assert(!spectrum_load_sna(buf,size));buf[49182]=0;
  assert(!spectrum_load_sna(buf,size-1));
  if(count==9){buf[27+32768]^=1;assert(!spectrum_load_sna(buf,size));}
  assert(zx.cpu.pc==0x8834);
 }
 puts("PASS 128K SNA all eight windows, both lengths, aliases and TR-DOS rejection");
}
int main(void){
 memset(ext,0x5a,sizeof ext);spectrum_init(ext);
 test(23);test(54);test(55);test_sna();
 for(unsigned fast=0;fast<2;fast++){
  unsigned speed=fast?22181:20310;
  uint64_t now=0,due=0,old=0;
  for(unsigned i=0;now<30200000;i++){
   now+=19968ull*10000/speed;old+=19968;
   due=spectrum_deadline(due,now,19968,true);
  }
  assert(old-now>30000000);
  now+=9000;due=spectrum_deadline(due,now,19968,false);
  assert(due>=now && due-now<=19968);
  printf("PASS Turbo %u old delay %llu us, new %llu us\n",speed,(unsigned long long)(old-now),(unsigned long long)(due-now));
 }
}

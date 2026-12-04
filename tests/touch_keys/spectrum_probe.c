#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../src/machines/spectrum/spectrum.c"
#include "api.h"
void spectrum_audio(const float*p,int n){}
void machine_key(int code,bool down){spectrum_key(code,down);}
void machine_break(void){spectrum_reset();}
void api_reply(api_req_t*r,int code,const char*fmt,...){r->code=code;}
#include "queue_under_test.inc"
static uint8_t ext[262144],ext_save[262144],hot_save[sizeof hot_ram];
static zx_t saved;
extern const uint8_t spectrum_elite[];
extern const unsigned spectrum_elite_size;
static void frames(int n){while(n--){api_frame();spectrum_exec(20000);}}
static void restore(void){zx=saved;memcpy(ext,ext_save,sizeof ext);memcpy(hot_ram,hot_save,sizeof hot_ram);}
static unsigned hash(void){unsigned h=2166136261u;for(int y=136;y<156;y++){spectrum_render_line(y,zx.fb+y*512);for(int x=40;x<300;x++)h=(h^zx.fb[y*512+x])*16777619u;}return h;}
static void shot(const char*name){FILE*f=fopen(name,"wb");assert(f);fprintf(f,"P6\n320 256\n255\n");for(int y=0;y<256;y++){spectrum_render_line(y,zx.fb+y*512);for(int x=0;x<320;x++){unsigned p=zx.fb[y*512+x],v=p&8?255:205;unsigned char rgb[]={p&2?v:0,p&4?v:0,p&1?v:0};fwrite(rgb,1,3,f);}}fclose(f);}
int main(int argc,char**argv){spectrum_init(ext);assert(spectrum_load_sna(spectrum_elite,spectrum_elite_size));frames(1500);
 saved=zx;memcpy(ext_save,ext,sizeof ext);memcpy(hot_save,hot_ram,sizeof hot_ram);
 shot("results/key-timing/spectrum-before.ppm");
 int changed=0;
 for(int phase=0;phase<100;phase++){
  restore();frames(phase+120);unsigned control=hash();if(phase==0)shot("results/key-timing/spectrum-control.ppm");
  restore();frames(phase);api_touch_keys("d26 u26");frames(120);unsigned pressed=hash();changed+=pressed!=control;assert(pressed==0x3987e8d9);
  printf("SPECTRUM %d %08x %08x\n",phase,control,pressed);
  if(phase==0)shot("results/key-timing/spectrum-after.ppm");
 }
 printf("N changed prompt region in %d/100 phases\n",changed);assert(changed==100);
 for(unsigned phase=0;phase<50;phase++){
  spectrum_reset();frames(200+phase);
  api_touch_keys("d5 u5 d5 u5 d0 d5 u5 u0");frames(200);
  unsigned e=word(address_space+23641),w=word(address_space+23649);
  assert(w-e==5 && !memcmp(address_space+e,"aaA\r\x80",5));
  for(unsigned k=0;k<8;k++)assert(!zx.physical_keys[k]);
 }
 puts("PASS: 50 BASIC phases produce exactly aaA, with no held modifiers");
 shot("results/key-timing/spectrum-typing.ppm");
}

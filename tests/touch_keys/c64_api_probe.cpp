#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <unistd.h>
#include <sys/wait.h>
static bool keys[64];
extern "C" {
#include "api.h"
void *psram_malloc(size_t n){return malloc(n);}void psram_free(void*p){free(p);}void *psram_realloc(void*p,size_t n){return realloc(p,n);}
void c64_keyboard_poll(uint8_t*a,uint8_t*b,uint8_t*j){memset(a,255,8);memset(b,255,8);*j=255;for(unsigned c=0;c<64;c++)if(keys[c]){a[c/8]&=~(1u<<(c%8));b[c%8]&=~(1u<<(c/8));}}
uint8_t input_get_joystick2(){return 255;}void sid_add_sample(int16_t,int16_t){}int sid_get_buffer_fill(){return 0;}
void c64_init();bool c64_run_frame();uint8_t*c64_get_ram();uint8_t*c64_get_framebuffer();void c64_disk_set(uint8_t*,size_t);void c64_mount_disk(const uint8_t*,uint32_t,const char*);void c64_reset();
void machine_key(int c,bool d){assert(c>=0&&c<64);keys[c]=d;}
void machine_break(void){c64_reset();}
void api_reply(api_req_t*r,int code,const char*fmt,...){r->code=code;}
#include "queue_under_test.inc"
}
static void frames(unsigned n){while(n--){api_frame();c64_run_frame();}}
int main(int argc,char**argv){
 c64_init();
 if(argc>2){
  frames(250);
  for(unsigned phase=0;phase<50;phase++){
   pid_t pid=fork();assert(pid>=0);
   if(!pid){
    frames(phase);
    const char*s="da ua da ua df da ua uf";
    if(!strcmp(argv[2],"web")){api_req_t r={};r.args=s;r.json=true;cmd_keys(&r);}else api_touch_keys(s);
    frames(150);uint8_t*r=c64_get_ram();
    assert(r[0x400+240]==1 && r[0x400+241]==1 && r[0x400+242]==0x41);
    assert((r[0x400+243]&0x7f)==32 && r[0x400+244]==32);
    for(bool k:keys)assert(!k);
    _exit(0);
   }
   int status;waitpid(pid,&status,0);assert(WIFEXITED(status)&&!WEXITSTATUS(status));
  }
  puts("PASS: 50 C64 BASIC phases produce exactly AA + shifted A; all keys released");
  return 0;
 }
 FILE*f=fopen(argv[1],"rb");assert(f);uint8_t*disk=(uint8_t*)malloc(174848);assert(fread(disk,1,174848,f)==174848);fclose(f);
 c64_disk_set(disk,174848);c64_mount_disk(disk,174848,"presto.d64");c64_reset();const char*typing="LOAD\"*\",8,1\rRUN\r";
 for(unsigned frame=0;frame<5000;frame++){frames(1);if(frame>=100&&*typing){uint8_t*r=c64_get_ram();if(r[198]<10){r[631+r[198]]=*typing++;r[198]++;}}}
 fflush(stdout);
 for(unsigned phase=0;phase<100;phase++){
  pid_t pid=fork();assert(pid>=0);
  if(!pid){
   frames(phase);api_touch_keys("d27 u27");frames(120);
   uint8_t*p=c64_get_framebuffer();unsigned h=2166136261u;
   for(unsigned y=150;y<168;y++)for(unsigned x=40;x<340;x++)h=(h^p[y*384+x])*16777619u;
   printf("C64_API %u %08x\n",phase,h);assert(h==0x7284dc6a);
   for(bool k:keys)assert(!k);
   fflush(stdout);_exit(0);
  }
  int status;waitpid(pid,&status,0);assert(WIFEXITED(status)&&!WEXITSTATUS(status));
 }
 puts("PASS: all 100 C64 title phases reach next prompt; all keys released");
}

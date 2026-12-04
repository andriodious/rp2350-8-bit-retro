#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <unistd.h>
#include <sys/wait.h>
static bool n_down;static unsigned frame, observed;
extern "C" {
void *psram_malloc(size_t n){return malloc(n);}void psram_free(void*p){free(p);}void *psram_realloc(void*p,size_t n){return realloc(p,n);}
void c64_keyboard_poll(uint8_t*a,uint8_t*b,uint8_t*j){memset(a,255,8);memset(b,255,8);*j=255;if(n_down){a[4]&=~128;b[7]&=~16;observed++;}}
uint8_t input_get_joystick2(){return 255;}void sid_add_sample(int16_t,int16_t){}int sid_get_buffer_fill(){return 0;}
void c64_init();bool c64_run_frame();uint8_t*c64_get_ram();uint8_t*c64_get_framebuffer();void c64_disk_set(uint8_t*,size_t);void c64_mount_disk(const uint8_t*,uint32_t,const char*);void c64_reset();
}
static void shot(const char*name){FILE*f=fopen(name,"wb");fwrite(c64_get_framebuffer(),1,384*272,f);fclose(f);}
int main(int argc,char**argv){c64_init();FILE*f=fopen(argv[1],"rb");assert(f);uint8_t*disk=(uint8_t*)malloc(174848);assert(fread(disk,1,174848,f)==174848);fclose(f);c64_disk_set(disk,174848);c64_mount_disk(disk,174848,"presto.d64");c64_reset();const char*typing="LOAD\"*\",8,1\rRUN\r";
 unsigned press=argc>2?atoi(argv[2]):0;
 for(frame=0;frame<5000;frame++){n_down=press && frame>=press && frame<press+3;c64_run_frame();if(frame>=100&&*typing){uint8_t*r=c64_get_ram();if(r[198]<10){r[631+r[198]]=*typing++;r[198]++;}}if(frame==4999)shot("results/key-timing/c64-before.raw");}
 fflush(stdout);
 for(unsigned phase=0;phase<(argc>4?1u:100u);phase++){
  pid_t pid=fork();assert(pid>=0);
  if(!pid){
   unsigned hold=argc>3?atoi(argv[3]):3;
   for(unsigned i=0;i<phase+120;i++){n_down=i>=phase && i<phase+hold;c64_run_frame();}
   uint8_t*p=c64_get_framebuffer();unsigned h=2166136261u;
   for(unsigned y=150;y<168;y++)for(unsigned x=40;x<340;x++)h=(h^p[y*384+x])*16777619u;
   printf("C64_PHASE %u %u %08x\n",hold,phase,h);
   if(!phase){char path[120];snprintf(path,sizeof path,"results/key-timing/c64-after-%u.raw",hold);shot(path);}
   fflush(stdout);_exit(0);
  }
  int status;waitpid(pid,&status,0);assert(WIFEXITED(status)&&!WEXITSTATUS(status));
 }
}

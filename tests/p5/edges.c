#include <assert.h>
#include <stdio.h>
#include "spectrum.c"
static unsigned h=2166136261u, audible;
static void mix(const void *p,unsigned n){
 const uint8_t *s=p;
 while(n--)h=(h^*s++)*16777619u;
}
void spectrum_audio(const float *p,int n){
 mix(p,n*sizeof *p);
 for(int i=0;i<n;i++)if(p[i]!=0)audible++;
}
#define MIX(x) mix(&(x),sizeof(x))
int main(void){
 static uint8_t ext[262144],image[140000];
 FILE *f=fopen("perf/sound.z80","rb");assert(f);
 unsigned size=fread(image,1,sizeof image,f);fclose(f);
 spectrum_init(ext);assert(spectrum_load_z80(image,size));
 // Exercise unsigned timer wrap and sample/event coincidences.
 zx.ay.tick=UINT32_MAX-37;
 zx.tick_count=UINT32_MAX-69;
 uint32_t seed=91;
 for(unsigned j=0;j<90000;j++){
  seed=1664525u*seed+1013904223u;
  if(j%97==0)ay38910_set_register(&zx.ay,(seed>>16)%14,seed>>24);
  zx_exec_ticks(&zx,j<4096 ? j%33 : 1+(seed>>24));
  MIX(zx.cpu);MIX(zx.pins);MIX(zx.tick_count);MIX(zx.ay.tick);MIX(zx.ay.sample_counter);
  MIX(zx.ay.sample);MIX(zx.ay.noise);MIX(zx.ay.env);MIX(zx.ay.tone);
  MIX(zx.last_mem_config);MIX(zx.display_ram_bank);MIX(zx.audio.sample_pos);
  if(j%1000==999)printf("%u %08x\n",j,h);
 }
 assert(audible>1000);
 for(int i=0;i<8;i++)assert(zx.ram[i][16383]==(i|(i&1?8:0)));
 printf("nonzero samples %u\n",audible);
}

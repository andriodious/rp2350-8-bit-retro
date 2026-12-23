#include <assert.h>
#include <stdio.h>
#include "spectrum.c"
static uint8_t external[262144], image[160000];
extern const uint8_t spectrum_elite[];
#ifdef SPECTRUM_ROM128
const uint8_t spectrum_rom128[32768]={[0]=42,[16384]=89};
#endif
void spectrum_audio(const float *s,int n){(void)s;(void)n;}
int main(void){
 spectrum_init(external);
 assert(!spectrum_is_128() && spectrum_preferred_kb()==48);
 FILE *f=fopen("perf/paging-54.z80","rb");assert(f);
 size_t n=fread(image,1,sizeof image,f);fclose(f);
 assert(spectrum_load_image("test.z80",image,n));
 assert(spectrum_is_128() && spectrum_preferred_kb()==48);
 for(int i=0;i<20;i++){
  assert(spectrum_start_basic(128) && spectrum_is_128());
  assert(spectrum_preferred_kb()==128 && !spectrum_paging());
#ifdef SPECTRUM_ROM128
  assert(spectrum_has_128_rom() && zx.rom[0][0]==42 && zx.rom[1][0]==89);
#else
  assert(!spectrum_has_128_rom() && !memcmp(zx.rom[0],zx.rom[1],16384));
#endif
  for(int b=0;b<8;b++){
   for(int j=0;j<16384;j++)assert(!zx.ram[b][j]);
   memset(zx.ram[b],123,16384);
  }
  assert(!spectrum_start_basic(64) && zx.ram[7][0]==123);
  assert(spectrum_load_sna(spectrum_elite,49179) && !spectrum_is_128());
  assert(spectrum_preferred_kb()==128);
  tape.mounted=true;autoload_us=42;zx.physical_keys[2]=1;web_joystick=1;
  assert(spectrum_start_basic(48) && !spectrum_is_128());
  assert(!tape.mounted && !autoload_us && !web_joystick && !zx.physical_keys[2]);
  assert(!memcmp(zx.rom[0],spectrum_rom,16384));
 }
 puts("PASS P6 model switches, RAM, ROMs, media and input");
}

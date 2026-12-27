#include <assert.h>
#include <stdio.h>
#include "spectrum.c"
void spectrum_audio(const float *p,int n){(void)p;(void)n;}
extern const uint8_t spectrum_elite[];
static uint8_t ext[262144],cache[49152];
static int mode;
static bool reader(const char *path,uint8_t *dst){
 int id=!strcmp(path,"/roms/spectrum/48.rom")?1:
        !strcmp(path,"/roms/spectrum/128-0.rom")?2:
        !strcmp(path,"/roms/spectrum/128-1.rom")?3:0;
 assert(id);
 memset(dst,0xff,16384);
 if(mode==0 || (mode==1 && id==3) || (mode==4 && id==1))return false;
 if(mode!=2)dst[0]=mode==3?1:id;
 return true;
}
int main(void){
 for(mode=0;mode<=5;mode++){
  spectrum_init(ext);
  spectrum_probe_roms(cache,reader);
  bool sd=mode!=0 && mode!=2 && mode!=4;
  assert(!spectrum_is_128() && spectrum_preferred_kb()==48);
  assert(!strcmp(spectrum_rom_source(),sd?"SD":"OpenSE"));
  assert(spectrum_has_128_rom()==(mode>=4));
  assert(spectrum_start_basic(128));
  assert(!strcmp(spectrum_rom_source(),mode>=4?"SD":"OpenSE"));
  if(mode>=4){
   assert(mem_rd(&zx.mem,0)==2);
   _zx_update_memory_map_zx128(&zx,16);
   assert(mem_rd(&zx.mem,0)==3);
  }
  assert(spectrum_load_sna(spectrum_elite,49179));
  assert(!spectrum_is_128() && spectrum_preferred_kb()==128);
  assert(mem_rd(&zx.mem,0)==(sd?1:spectrum_rom[0]));
  tape.mounted=true;reset_model(false);
  assert(!memcmp(hot_rom,spectrum_rom,16384));
  assert(!strcmp(spectrum_rom_source(),"OpenSE"));
  assert(spectrum_load_sna(spectrum_elite,49179));
  assert(mem_rd(&zx.mem,0)==(sd?1:spectrum_rom[0]));
 }
 puts("PASS missing, incomplete, uniform, duplicate, 128-only and full SD sets, paging, tape and snapshot transitions");
}

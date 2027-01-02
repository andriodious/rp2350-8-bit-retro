#pragma once
#include <stdint.h>
static inline uint16_t rgb565(unsigned c){
 return ((c&15)*31/15<<11)|(((c>>4)&15)*63/15<<5)|(((c>>8)&15)*31/15);
}
static inline uint16_t pin_order(uint16_t rgb){
#if defined(__arm__)
 uint32_t v=(uint32_t)rgb<<16;
 __asm("rbit %0,%1":"+r"(v)); return v;
#else
 unsigned v=0;
 for(int i=0;i<16;i++)v=v*2+((rgb>>i)&1);
 return v;
#endif
}
static inline uint16_t game_colour(unsigned i,const uint32_t *vid){
 unsigned c=(vid[i&15]&0x737)|((i&16)>>1)|((i&96)<<1)|((i&128)<<4);
 return pin_order(rgb565(c));
}
static inline __attribute__((always_inline)) void expand_line(const uint32_t *src,const uint16_t *lut,uint32_t *dst){
 for(int i=0;i<80;i++){
  uint32_t w=*src++;
  uint32_t a=lut[w&255],b=lut[w>>8&255],c=lut[w>>16&255],d=lut[w>>24];
  *dst++=a|(a<<16);*dst++=b|(c<<16);*dst++=d|(d<<16);
 }
}

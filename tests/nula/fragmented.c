#include "../../src/machines/beeb/nula/framebuffer.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
static unsigned live,limit;
static void *take(void *c,size_t n){
 if(n>4096 || live>=limit)return NULL;
 live++;return malloc(n);
}
static void give(void *c,void *p){assert(live);live--;free(p);}
int main(void){
 struct nula_fb_ops o={.try_psram=take,.free_psram=give};
 struct nula_framebuffer f={0};
 for(limit=0;limit<64;limit++){
  assert(!nula_fb_prepare(&f,&o));assert(!live&&!f.pixels);
 }
 assert(nula_fb_prepare(&f,&o));
 uint32_t row[240],out[240];
 for(unsigned y=0;y<256;y++){
  memset(row,y,sizeof row);nula_fb_write_row(&f,y,row);
 }
 for(unsigned y=0;y<480;y++){
  unsigned r=y*256/480;
  memset(row,r,sizeof row);nula_fb_read_row(&f,r,out);
  assert(!memcmp(f.rows[y],out,sizeof row));
  assert(((const uint32_t*)f.rows[y])[240]==0);
  for(unsigned i=0;i<240;i++)assert(nula_fb_pin_order(((const uint32_t*)f.rows[y])[i])==row[i]);
 }
 assert(nula_fb_release(&f,&o,NULL)&&!live);
 puts("PASS fragmented 4K allocation, rollback at all 64 boundaries, 480 rows");
}

#include "pico/multicore.h"
#include "presto_nula_display.h"
#include "rgb/colour.h"
#include <stdatomic.h>
typedef struct {
 union {uint32_t menu[240][61];uint32_t indices[256][80];};
 uint16_t lut[256];
 bool status;
 unsigned guest,seq,wave;int32_t xyz[3];
} Screen;
// Link owns PSRAM only on a fresh, exclusive boot. No normal guest is suspended.
#define screens ((Screen *)0x11710000u)
_Static_assert(sizeof(Screen)*2<=0x30000,"screen bound");
static atomic_uint published,reading,started;
static unsigned latched;
static unsigned displayed_guest;
#ifndef LINK_SYNC
static unsigned updated_rows;
#endif
static unsigned pending[2][8],lastbase=~0u;
static bool previous_status=true;
static unsigned lastrestore;
static const uint16_t *initial[481],*geometry[481];
extern uint32_t *const link_pairs;
extern uint16_t *const link_palette;
static uint32_t *status_pairs;
static uint16_t *active_palette;
static bool active_menu, cached_menu[2];
extern uint32_t (*const link_top)[14][241];
extern uint16_t (*const link_colours)[256];
static uint32_t (*top_rows)[14][241];
static uint16_t (*top_lut)[256];
// Producer owns the unpublished bank until the release of published.
static void prepare_top(unsigned bank){
 const Screen *s=&screens[bank];
 cached_menu[bank]=s->status;
 if(!s->status)memcpy(top_lut[bank],s->lut,sizeof s->lut);
 for(unsigned y=0;y<14;y++){
  uint32_t *out=top_rows[bank][y];
  if(s->status){
   const uint8_t *src=(const uint8_t*)s->menu[y];
   for(int x=0;x<240;x++)out[x]=status_pairs[src[x]];
  }else expand_line(s->indices[y],top_lut[bank],out);
  out[240]=0;
 }
}
bool __not_in_flash_func(link_latch_menu)(void){
 unsigned old=latched;
 latched=atomic_load(&published);
 active_menu=cached_menu[latched];
 if(!active_menu && old!=latched)
  for(unsigned i=0;i<256;i++)active_palette[i]=top_lut[latched][i];
 atomic_store(&reading,latched);
 return active_menu;
}
int __not_in_flash_func(link_scan)(unsigned y,void *dst){
 if(y<14){// Preserve the public 16-bit destination alignment and 480-pixel bound.
  const uint32_t *src=top_rows[latched][y];
  volatile uint16_t *pixels=dst;
  for(unsigned x=0;x<240;x++){uint32_t pair=src[x];pixels[2*x]=pair;pixels[2*x+1]=pair>>16;}
  return 1;}
 const Screen *s=&screens[latched];
 if(active_menu){
  const uint8_t *src=(const uint8_t*)s->menu[y];
  uint32_t *out=dst;
  for(int i=0;i<240;i++)out[i]=status_pairs[src[i]];
 }else expand_line(s->indices[y],active_palette,dst);
 return 1;
}
static void display_core(void){

 board_display_init(initial);
 board_display_nula_reader(link_scan);
 atomic_store(&started,board_display_switch_nula(true,geometry)?1:2);
 while(true)tight_loop_contents();
}
static void init_screen(void){
 status_pairs=link_pairs;active_palette=link_palette;active_menu=true;
 for(unsigned i=0;i<256;i++){
  unsigned c=(i&1?0xf00:0)|(i&2?0xf0:0)|(i&4?15:0);
  status_pairs[i]=pin_order(rgb565(c))|(i>=16?status_pairs[i>>4]<<16:0);
 }
 for(int y=0;y<480;y++){
  initial[y]=(const uint16_t*)screens[0].menu[y/2];
  geometry[y]=(const uint16_t*)screens[1].indices[y*256/480];
 }
 screens[0].status=true;
 render(screens[0].menu,&state);
 top_rows=link_top;top_lut=link_colours;prepare_top(0);
 multicore_launch_core1(display_core);
 while(!atomic_load(&started))tight_loop_contents();
 board_display_backlight(255);
}
#ifdef LINK_SYNC
_Static_assert((5u<<20)+sizeof(Savepoint)<=0x708000,"checkpoint overlap");
_Static_assert(0x740000+0x40000<=0x800000-BOARD_STATUS_BYTES,"reserved status rows");
#ifdef LINK_HYPER
#include "../hyper/flash.h"
#ifdef LINK_SHIELD
#include "../shield/banner.h"
#endif
#endif
#endif
static void refresh(void){
 uint32_t now=to_ms_since_boot(get_absolute_time());
 next=now+1;
 unsigned current=atomic_load(&published);
 if(atomic_load(&started)!=1||atomic_load(&reading)!=current)return;
#ifdef LINK_SYNC
 // Scanner history export is private to the diagnostic build.
#endif
 Screen *s=&screens[current^1];
 state.seconds=now/1000;state.age=now-last;
 s->status=status_view||fault||frame<2180||m.reg[0]>RAM_SIZE-81920||m.vid[56]!=0xe000007c;
#ifdef LINK_FINISH
 if(finish_active){
  s->status=false;
  memset(s->indices,0,sizeof s->indices);
  const uint16_t colours[]={0x0022,0x42d1,0xd1e2,0xfd46,0x67fa,0xfffc};
  for(int i=0;i<6;i++)s->lut[i]=pin_order(colours[i]);
  finish_draw((uint8_t*)s->indices,ROLE==21?1:2,now,center_x,center_y);
  s->seq=0;memset(s->xyz,0,sizeof s->xyz);
  memset(pending,255,sizeof pending);previous_status=true;
  prepare_top(current^1);atomic_store(&published,current^1);next=now+20;return;
 }
#endif
 if(s->status){
  render(s->menu,&state);next=now+80;
 }else{
#ifdef LINK_HYPER
  static bool clear_jump[2];
  static unsigned last_overlay;
  if(!previous_status&&displayed_guest==frame&&(!jump.phase||now-last_overlay<40))return;
  last_overlay=now;
  if(clear_jump[current^1]||(jump.phase&&now-departure<800))
   memset(pending[current^1],255,sizeof pending[0]);
  clear_jump[current^1]=jump.phase&&now-departure<800;
  pending[current^1][0]|=0x1ffc0u;
#else
  if(!previous_status&&displayed_guest==frame)return;
#endif
  for(unsigned i=0;i<256;i++)s->lut[i]=game_colour(i,m.vid);
  if(lastrestore!=recoveries||previous_status||m.reg[0]!=lastbase||frame<displayed_guest)
   memset(pending,255,sizeof pending);
  lastrestore=recoveries;lastbase=m.reg[0];
  const uint8_t *src=(const uint8_t*)m.ram+lastbase;
#ifdef LINK_SYNC
  // Reload the complete instrument before overlaying the next pair.
  pending[current^1][6]|=0xfffff800u;pending[current^1][7]|=0x7fffu;
#endif
  for(unsigned g=0;g<8;g++){
   // Each SRAM buffer must receive changes since its own last presentation.
#ifdef LINK_SYNC
   if(m.dirty[g])guest_drawn++;
#endif
   pending[0][g]|=m.dirty[g];pending[1][g]|=m.dirty[g];m.dirty[g]=0;
   unsigned mask=pending[current^1][g];pending[current^1][g]=0;
   while(mask){
    unsigned y=g*32+__builtin_ctz(mask);mask&=mask-1;
    memcpy(s->indices[y],src+320*y,320);updated_rows++;
   }
  }
  displayed_guest=frame;
  s->guest=frame;s->seq=peer.seq;s->wave=world.generation;
#ifdef LINK_SYNC
#ifdef LINK_HYPER
  if(jump.phase){
   jump_overlay((uint8_t*)s->indices,s->lut,now,sweep.view[ROLE==239].ship);
   s->seq=0;
  }else
#endif
  if(sweep.id&&seen&&now-received<1200&&!peer.error){
   const Bearing *v=&sweep.view[ROLE==239];
   draw_scope((uint8_t*)s->indices,v);
#ifdef LINK_ORDNANCE
#ifdef LINK_SHIELD
   alert_banner((uint8_t*)s->indices,src,s->lut);
#else
   // Refresh the overlay from guest RAM even on unchanged rows.
   for(int j=0;j<7;j++){
    uint8_t *row=(uint8_t*)s->indices+320*(8+j)+112;
    memcpy(row,src+320*(8+j)+112,96);
    if(opponent.active&&!isolated){
     const char *msg="INCOMING MISSILE";
     memset(row,0,96);
     for(int n=0;msg[n];n++)for(int i=0;i<5;i++)
      if(glyphs[strchr(alphabet,msg[n])-alphabet][j]&(16>>i))row[6*n+i]=255;
    }
   }
#endif
#endif
   memcpy(s->xyz,v->ship,sizeof s->xyz);
   s->wave=sweep.wave;s->seq=sweep.id;
  }else{s->seq=0;memset(s->xyz,0,sizeof s->xyz);}
#else
  for(int j=0;j<3;j++)s->xyz[j]=(int32_t)get(0x6ef14+152+4*j);
#endif
 }
 previous_status=s->status;
 prepare_top(current^1);atomic_store(&published,current^1);
}

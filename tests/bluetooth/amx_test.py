"""Exercise the two real VIA implementations with emulated AMX edges."""
from pathlib import Path
import subprocess,tempfile,sys
root=Path(__file__).resolve().parents[2]
src=root/'src'
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'test.c'
 for core in ['beebjit','kc-beeb']:
  folder=src/'cores'/core
  extra=[]
  if core=='beebjit':
   # Exclude the unrelated system VIA keyboard/sound callback.
   code=(folder/'via.c').read_text().replace('    via_update_port_a(p_via);','    abort();')
   extra=[str(folder/'timing.c')]
   test="""
void *util_mallocz(size_t n){return calloc(1,n);}
void util_free(void *p){free(p);}
void util_bail(const char *s,...){abort();}
void log_do_log(int m,int s,const char *fmt,...){abort();}
struct state_6502 *bbc_get_6502(struct bbc_struct *b){return NULL;}
static int irq;
void state_6502_set_irq_level(struct state_6502 *p,int i,int level){irq=level;}
int main(void){
 struct timing_struct *t=timing_create(1);
 struct via_struct v={.id=k_via_user,.p_timing=t,.IER=24,.peripheral_b=255};
 beeb_amx_input(&v,(MouseSample){3,-1,1},true);
 timing_advance_time_delta(t,999);assert(!irq);
 timing_advance_time_delta(t,1);assert(irq&&v.IFR==152&&amx.x==2);
 timing_advance_time_delta(t,1000);assert(amx.x==2);
 assert(via_read_ORB(&v)==223&&!irq);
 timing_advance_time_delta(t,1000);assert(amx.x==1&&v.IFR==144);
 via_read_ORB(&v);
 timing_advance_time_delta(t,1000);assert(!amx.x&&!timing_timer_is_running(t,amx_timer));
 via_read_ORB(&v);v.PCR=0x70;
 beeb_amx_input(&v,(MouseSample){-4,1,2},true);
 timing_advance_time_delta(t,1000);assert(v.IFR==152);
 assert(via_read_ORB(&v)==124&&v.IFR==136);
 via_clear_interrupt(&v,8);assert(!irq);
 beeb_amx_input(&v,(MouseSample){0},false);
 assert(!timing_timer_is_running(t,amx_timer)&&v.peripheral_b==255);
 timing_destroy(t);
}
"""
  else:
   code=(folder/'machine.c').read_text().split('#include "via.c"')[1].split('#endif')[0]+'#endif\n'
   code='#include "via.c"\n'+code
   test="""
int main(void){
 struct via v={0};via_reset(&v);v.ier=24;
 for(unsigned i=0;i<128;i+=16){
   v.pcr=i;v.peripheral_b=223;
   master_mouse_edges(&v,24);assert(v.irq&&v.ifr==152);
   assert(via_read(&v,0)==223);
   assert(v.ifr==((i&32)?136:0));
   via_write(&v,13,24);assert(!v.irq);
 }
}
"""
  p.write_text('#include <stdlib.h>\n#include <assert.h>\n'+code+test)
  subprocess.run(['cc','-O2','-ffunction-sections','-Wl,-dead_strip' if sys.platform=='darwin' else '-Wl,--gc-sections','-fsanitize=address,undefined','-DPRESTO_MOUSE_ROUTER=1','-I',folder,'-I',src/'boards/presto',p,*extra,'-o',p.with_suffix('')],check=True)
  subprocess.run([p.with_suffix('')],check=True)
  print(core,'AMX edges and acknowledgement passed')

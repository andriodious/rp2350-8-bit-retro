"""Run the real frame loop against a deterministic clock and check status fields."""
from pathlib import Path
import json
import subprocess
import tempfile

src = (Path(__file__).resolve().parents[2] / 'src/machines/spectrum/main.c').read_text()
status = src[src.index('static unsigned load0'):src.index('static void submit_line')]
loop = src[src.index(' uint64_t due=time_us_64()'):]
loop = loop[:loop.index('\n}', loop.index('if(elapsed>=1000000)'))]
loop = loop.replace('for(;;)', 'for(int i_frame=0;i_frame<100;i_frame++)')
code = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static unsigned completed, submitted, queue[8], render_us;
static unsigned ticks, reads, polls, entered, exited, shown, slices;
static bool hold, turbo=true;
static uint32_t time_us_32(void) { ++reads; return ticks; }
static uint64_t time_us_64(void) { return ticks; }
static void spectrum_profile_get(uint32_t *p) { memset(p,0,5*sizeof *p); }
static const char *spectrum_tape_state(void) { return "stopped"; }
static const char *spectrum_tape_error(void) { return ""; }
static unsigned spectrum_tape_block(void) { return 1; }
static unsigned spectrum_tape_blocks(void) { return 7; }
static bool spectrum_diag_recovery(void) { return false; }
static void spectrum_diag_begin(void) { ++entered; }
static void spectrum_diag_end(void) { ++exited; }
static void spectrum_diag_status(char *d, uint32_t n) { snprintf(d,n,",\"ok\":true"); }
static void spectrum_exec(unsigned us) {
    assert(us==(slices%20==19?968:1000));
    assert(entered==slices+1 && exited==slices && polls==slices);
    slices++;
    ticks+=us;
}
static void frontend_poll(void) { polls++; }
static void frontend_frame(void) { shown++; }
static void sleep_us(unsigned n) { assert(0); }
''' + status + '\nint main(void) {\n' + loop + r'''
    assert(slices==2000 && exited==slices && polls==slices && shown==100);
    assert(ticks==1996800 && speed==100 && load0==100 && load1==0);
    char dst[1024];
    spectrum_status_json(dst,sizeof dst);
    printf("{\"reads\":%u%s}\n",reads,dst);
}
'''
with tempfile.TemporaryDirectory() as temp:
    exe = Path(temp) / 'spectrum'
    for mode in range(3):
        flags = ['-DSPECTRUM_PROFILE', '-DSPECTRUM_TICK_PROFILE'][:mode]
        subprocess.run(['cc','-std=c11','-x','c','-fsanitize=address,undefined',
                        *flags, '-o',str(exe),'-'], input=code,text=True,check=True)
        data = json.loads(subprocess.check_output([exe]))
        assert data['ok'] and data['spectrum_tape']['blocks'] == 7
        if mode:
            assert data['spectrum_profile']['tick_sampling'] == (mode == 2)
            assert data['reads'] == baseline + 8400
        else:
            assert 'spectrum_profile' not in data and not data['spectrum_pipeline']['profiling']
            baseline = data['reads']
print('PASS Spectrum 100 frames per mode, 84 timer reads avoided per release frame')

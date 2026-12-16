"""Exercise real PSRAM code with a register model. No electrical or timing simulation."""
from pathlib import Path
import tempfile, subprocess, os
root=Path(__file__).resolve().parents[2]
machine=root/'src/machines/c64'
regs=Path(os.environ.get('PICO_SDK_PATH',root/'deps/pico-sdk'))/'src/rp2350/hardware_regs/include'
trace=(machine/'reset_trace.c').read_text().replace('__attribute__((section(".uninitialized_data.c64_trace")))','')
# Replace only the linker symbols, hardware addresses, tx observation and readback fault injection.
trace=trace[:trace.index('extern const uint32_t __psram_first')]
board=(root/'src/boards/presto/presto_psram.c').read_text()
board=board[board.index('#define PSRAM_CS_PIN'):]
board=board.replace('(volatile uint32_t *) 0x15000000','memory')
board=board.replace('    size_t size = PSRAM_BYTES;', '''    if (bad >= 0) nocache[at[bad]] ^= 1;
    size_t size = PSRAM_BYTES;''')
board=board.replace('    while (qmi_hw->direct_csr & QMI_DIRECT_CSR_BUSY_BITS) {}\n}', '''    observe(cmd, quad);
    while (qmi_hw->direct_csr & QMI_DIRECT_CSR_BUSY_BITS) {}
}''')
prefix=r'''
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <setjmp.h>
#include <stdio.h>
#define _u(x) x##u
#include "hardware/regs/qmi.h"
#include "hardware/regs/xip.h"
typedef unsigned uint;
static struct { uint32_t scratch[8]; } hw;
#define watchdog_hw (&hw)
#define __no_inline_not_in_flash_func(name) name
#define count_of(a) (sizeof(a)/sizeof((a)[0]))
static struct { uint32_t direct_csr,direct_tx;
    struct { uint32_t timing,rfmt,rcmd,wfmt,wcmd; } m[2]; } qmi;
static struct {uint32_t ctrl;} xip;
#define qmi_hw (&qmi)
#define xip_ctrl_hw (&xip)
static uint32_t memory[(8<<20)/4], image[60], ram[60];
static int bad, tx, mode, irq, waited;
static jmp_buf fault;
static void panic(const char *reason) {(void)reason;longjmp(fault,1);}
static unsigned save_and_disable_interrupts(void){assert(!irq);irq=1;return 42;}
static void restore_interrupts(unsigned i){assert(i==42 && irq && !qmi.direct_csr);irq=0;}
static void busy_wait_at_least_cycles(unsigned n){assert(irq && tx==3 && n>=12500);waited=1;}
#define GPIO_FUNC_XIP_CS1 13
static void gpio_set_function(unsigned n, unsigned fn){assert(n==47 && fn==13);}
#define clk_sys 1
static unsigned clock_get_hz(unsigned c){assert(c==1);return 250000000;}
static void startup_diag_mark(unsigned n){assert(n==3);}
'''
mocks=r'''
bool c64_trace_check_setup(void){return same_words(ram,image,sizeof(image));}
static void hw_set_bits(uint32_t *p,uint32_t mask) {
    assert(p==&xip.ctrl && mask==0x800 && irq && !qmi.direct_csr);
    assert(c64_trace_decode(c64_trace_word)==147);
    *p |= mask;
}
static void observe(unsigned cmd, bool quad) {
    unsigned sequence[]={0xf5,0x66,0x99,0x35};
    assert(irq && tx<4 && cmd==sequence[tx] && quad==(tx==0));
    assert(c64_trace_decode(c64_trace_word)==142u+tx);
    assert(qmi.direct_csr & QMI_DIRECT_CSR_EN_BITS);
    assert(qmi.direct_csr & QMI_DIRECT_CSR_AUTO_CS1N_BITS);
    assert((qmi.direct_tx&255)==cmd && (qmi.direct_tx&QMI_DIRECT_TX_NOPUSH_BITS));
    if(quad)mode=0;
    else assert(!mode);
    if(cmd==0x35){assert(waited);mode=1;}
    ++tx;
}
'''
tests=r'''
int main(void) {
    for(unsigned i=1;i<=255;i++){
        uint32_t word=c64_trace_encode(i);
        for(unsigned bit=0;bit<32;bit++)
            assert(!c64_trace_decode(word^(1u<<bit)));
        c64_trace_word=word;
        c64_trace_begin(true);
        assert(c64_trace_previous==i && c64_trace_decode(c64_trace_word)==10);
    }
    for(unsigned i=140;i<=149;i++){
        hw.scratch[0]=C64_DIAG_MAGIC|262;
        c64_trace_begin(false);c64_trace_stage(i);
        assert(hw.scratch[0]==(C64_DIAG_MAGIC|262));
        c64_trace_begin(true);c64_trace_stage(i);
        assert(hw.scratch[0]==(C64_DIAG_MAGIC|i));
    }
    c64_trace_word=0;
    c64_trace_begin(true);
    assert(c64_trace_previous==0);
    for(int i=0;i<60;i++){
        ram[i]=1;
        if(!setjmp(fault)){board_psram_init();assert(false);}
        assert(tx==0 && hw.scratch[0]==(C64_DIAG_MAGIC|140));
        ram[i]=0;
    }
    for(int n=0;n<1200;n++){
        bad=(n/2)%6-1;
        mode=n&1;tx=waited=0;xip.ctrl=131;
        qmi.m[0].rcmd=235;
        memory[1u<<18]=0xd6412345;
        assert(board_psram_init()==(bad<0?PSRAM_BYTES:0));
        assert(board_psram_size()==(bad<0?PSRAM_BYTES:0));
        assert(hw.scratch[0]==(C64_DIAG_MAGIC|148));
        assert(!irq && tx==4 && mode && xip.ctrl==2179);
        assert(qmi.m[1].rcmd==235 && qmi.m[1].wcmd==56 && qmi.m[0].rcmd==235);
        assert(memory[1u<<18]==0xd6412345);
    }
    puts("PASS: 8160 bit flips, trace retention and recovery, 60 code mismatches, 1200 PSRAM setups across two initial modes and five readback faults");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    (d/'hardware/structs').mkdir(parents=True)
    (d/'hardware/structs/watchdog.h').touch()
    (d/'test.c').write_text('\n'.join([prefix,trace,mocks,board,tests]))
    subprocess.run(['cc','-std=c11','-O2','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                    '-DC64_RESET_TRACE=1','-I'+tmp,'-I'+str(regs),'-I'+str(machine),
                    '-I'+str(root/'src/common'),str(d/'test.c'),'-o',str(d/'test')],check=True)
    subprocess.run([d/'test'],check=True)

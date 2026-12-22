#!/usr/bin/env python3
"""Prepare optional 1581 firmware sources in the CMake build directory."""
import argparse, json, shutil, subprocess, sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--trx64',type=Path,required=True)
p.add_argument('--idle-sram',action='store_true')
p.add_argument('--drive-profile',action='store_true')
p.add_argument('--drive-timing',action='store_true')
p.add_argument('--flush-lines',type=int,choices=[1,4,8,16],default=1)
p.add_argument('--sid-fast-state',action='store_true')
p.add_argument('--sid-hot-code',action='store_true')
p.add_argument('--delay-loop',action='store_true')
p.add_argument('--job-scan',action='store_true')
p.add_argument('--serial-wait',action='store_true')
a=p.parse_args();out=a.output.resolve()
if not a.trx64.exists():
 subprocess.run(['git','clone','https://github.com/Jondalar/TRX64',str(a.trx64)],check=True)
 subprocess.run(['git','-C',str(a.trx64),'checkout','--detach','a86341c8b2add9841dab1a8340fb76d71121e1e3'],check=True)
if out.exists():
 if not (out/'.generated-1581').is_file():raise SystemExit('Refusing to replace unmarked output')
 shutil.rmtree(out)
out.mkdir(parents=True);(out/'.generated-1581').touch()
subprocess.run([sys.executable,str(HERE.parent/'bridge/prepare.py'),str(out)],check=True)
subprocess.run([sys.executable,str(HERE.parent/'portable/prepare.py'),'--trx64',str(a.trx64),'--output',str(out/'portable')],check=True)
core=out/'core'
def change(name,old,new):
 f=core/name;s=f.read_text();assert s.count(old)==1,(name,s.count(old));f.write_text(s.replace(old,new))
# The 1541 also includes CPU_emulline.h. Keep its instruction loop intact.
# Apply the audited changes to the private generated sources only.
subprocess.run(['git','apply','--no-index','--whitespace=error',
                str(HERE/'presto-core.patch')], cwd=core, check=True)
change('rp2350/C64_rp2350.cpp','Kernal = BuiltinKernalROM;','Kernal = c64_fast_reset_rom;')
change('CPUC64.h','\tconst uint8_t * kernal_rom;', '\tconst uint8_t * kernal_rom;') # existence guard
# Explicit setter keeps the CPU ROM pointer and C64 owner in step on media changes.
change('CPUC64.h','\tMOS6510(C64 * c64,', '\tvoid SetKernal(const uint8_t *rom) { kernal_rom = rom; }\n\tMOS6510(C64 * c64,')
change('CIA.cpp','(retro_drive_read() & 0xc0)','(retro_drive_active() ? (retro_drive_read() & 0xc0) : ((the_cpu_1541->CalcIECLines() & 0x30) << 2))')
change('CIA.cpp','retro_drive_write(~inv_out);','if (retro_drive_active()) retro_drive_write(~inv_out);')
change('rp2350/C64_rp2350.cpp','retro_drive_tick(CYCLES_PER_LINE - cycles_left);','retro_drive_add_cycles(CYCLES_PER_LINE - cycles_left);')
# Every serial read/write still catches up immediately in the bridge. Only
# otherwise-unobserved scanline flushes are batched; frames always end caught up.
change('rp2350/C64_rp2350.cpp','retro_drive_flush();',
       f'if (retro_drive_active() && (((line_count + 1) % {a.flush_lines}) == 0 || (vic_flags & VIC_VBLANK) || line_count + 1 == MAX_LINES_PER_FRAME)) retro_drive_flush();')
# Poll transport after completed CPU/drive work, never from a Rust borrow or opcode.
change('rp2350/C64_rp2350.cpp','        line_count++;', '        line_count++;\n#if C64_1581_NET_SLICES\n        if (retro_drive_enabled) retro_drive_network_poll();\n#endif')
change('rp2350/C64_rp2350.cpp','void C64::Reset(bool clear_memory)\n{','void C64::Reset(bool clear_memory)\n{\n    retro_drive_reset();')
change('rp2350/C64_rp2350.cpp','    TheC64->MountDrive8(false, filename);','''    retro_drive_close();
    if (data && size == 819200 && retro_drive_init(retro_1581_rom,32768,data,size)) {
        TheC64->UnmountDrive8();
        TheC64->Kernal = BuiltinKernalROM;
        TheC64->TheCPU->SetKernal(TheC64->Kernal);
        return;
    }
    TheC64->Kernal = c64_fast_reset_rom;
    TheC64->TheCPU->SetKernal(TheC64->Kernal);
    TheC64->MountDrive8(false, filename);''')
change('rp2350/C64_rp2350.cpp','void c64_unmount_disk(void) {','''void c64_unmount_disk(void) {
    retro_drive_close();
    if (TheC64) {TheC64->Kernal=c64_fast_reset_rom;TheC64->TheCPU->SetKernal(TheC64->Kernal);}''')
if a.sid_fast_state:
 # The class-specific allocator moves only the small renderer object. Waveform
 # tables, C64 RAM, SID maths, register ordering and sample cadence are unchanged.
 change('rp2350/SID_rp2350.cpp', 'class DigitalRenderer : public SIDRenderer {',
        'extern "C" void *c64_sid_state_alloc(size_t);\nextern "C" void c64_sid_state_free(void *);\nclass DigitalRenderer : public SIDRenderer {')
 change('rp2350/SID_rp2350.cpp', '    DigitalRenderer(MOS6581 *sid);',
        '    static void *operator new(size_t n) { return c64_sid_state_alloc(n); }\n    static void operator delete(void *p) noexcept { c64_sid_state_free(p); }\n    DigitalRenderer(MOS6581 *sid);')
 # The RP2350 renderer emits PCM immediately. These two raster histories
 # have no readers. Keep the upstream dependency unchanged and guard edits.
 sid='rp2350/SID_rp2350.cpp'
 for start,end in [
    ('    // Sample buffer for raster-synced playback','    // Fractional sample counting'),
    ('    sample_in_ptr = 0;', '    sample_accum = 0;'),
    ('    // Record registers for sample playback','    // Fractional sample counting'),
 ]:
    source=(core/sid).read_text()
    pos=source.index(start)
    change(sid,source[pos:source.index(end,pos)],'')
 change(sid,'constexpr size_t SAMPLE_BUF_SIZE = TOTAL_RASTERS * 2;  // Double buffered','')
 # Refresh coefficients only when their SID registers change. Keep the
 # original floating-point expression, including its rounding at reset.
 change(sid,'    // Debug: track sample generation rate\n    calc_filter();','')
 change(sid,'    filter_cutoff = 0.0f;\n    filter_resonance = 0.0f;', '    calc_filter();')
 for write in ['f_fc = (f_fc & 0x7f8) | (byte & 7);','f_fc = (f_fc & 7) | (byte << 3);']:
    change(sid,write,write+'\n            filter_cutoff = 0.1f + ((float)f_fc / 2048.0f) * 0.8f;')
 change(sid,'f_res = byte >> 4;', 'f_res = byte >> 4;\n            filter_resonance = 1.0f + (float)f_res / 15.0f;')
 change(sid,'filter_cutoff = (float)f_fc / 2048.0f;', 'filter_cutoff = 0.1f + ((float)f_fc / 2048.0f) * 0.8f;')
 change(sid,'float cutoff = 0.1f + filter_cutoff * 0.8f;', 'const float cutoff = filter_cutoff;')
if a.sid_hot_code:
 change('rp2350/SID_rp2350.cpp', 'void DigitalRenderer::EmulateLine()',
        '#if defined(__arm__) || defined(__thumb__)\n__attribute__((section(".time_critical.c64_sid_line")))\n#endif\nvoid DigitalRenderer::EmulateLine()')
 # SDK copies time_critical sections to SRAM at startup. Keep sample arithmetic
 # identical and prevent inlining from silently leaving a flash copy in callers.
 change('rp2350/SID_rp2350.cpp', 'int16_t DigitalRenderer::calc_single_sample()',
        '#if defined(__arm__) || defined(__thumb__)\n__attribute__((noinline, section(".time_critical.c64_sid_sample")))\n#else\n__attribute__((noinline))\n#endif\nint16_t DigitalRenderer::calc_single_sample()')
rust=out/'rust';(rust/'src').mkdir(parents=True)
(rust/'src/lib.rs').write_bytes((HERE/'lib.rs').read_bytes())
(rust/'Cargo.toml').write_text('''[package]
name="retro-1581-firmware"
version="0.0.1"
edition="2021"
license="GPL-3.0-or-later"
[lib]
crate-type=["staticlib"]
[profile.release]
panic="abort"
opt-level=2
codegen-units=1
[dependencies]
retro-drive1581={path="../portable"}
''')

if a.idle_sram:
 p=rust/'Cargo.toml'
 p.write_text(p.read_text().replace('retro-drive1581={path="../portable"}', 'retro-drive1581={path="../portable",features=["idle-sram"]}'))

# The frame profiler only needs totals. Full drive sampling includes them.
defaults = ["drive-profile"] if a.drive_profile else (["drive-timing"] if a.drive_timing else [])
with (rust/'Cargo.toml').open('a') as manifest:
 manifest.write('\n[features]\ndrive-timing=[]\ndrive-profile=["drive-timing","retro-drive1581/drive-profile"]\n')
 manifest.write('default='+json.dumps(defaults)+'\n')

features = [name for enabled, name in [(a.delay_loop,"delay-loop"),
    (a.job_scan,"job-scan"),(a.serial_wait,"serial-wait")] if enabled]
if features:
 p=out/'portable/Cargo.toml'
 p.write_text(p.read_text().replace('[features]', '[features]\ndefault='+json.dumps(features)))

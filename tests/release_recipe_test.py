"""Run the release wrapper with fake build tools; check machine option routing."""
from pathlib import Path
import tempfile,subprocess,os,sys,json
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as temp:
 p=Path(temp);bin=p/'bin';bin.mkdir();log=p/'calls.jsonl'
 code='#!'+sys.executable+'\n'+'''import os,sys,json
from pathlib import Path
name=Path(sys.argv[0]).name
if name=='cmake':
 with open(os.environ['RECIPE_CALLS'],'a') as f:f.write(json.dumps(sys.argv[1:])+'\\n')
elif name=='ninja':
 out=Path(sys.argv[sys.argv.index('-C')+1]);out.mkdir(parents=True,exist_ok=True)
 (out/'presto_launcher.uf2').write_bytes(b'test only')
elif len(sys.argv)>1 and sys.argv[1].endswith('dual_boot_uf2.py'):
 assert '--a3000' in sys.argv and sys.argv[sys.argv.index('--a3000')+1].endswith('/a3000/a3000.uf2')
 assert '--app' not in sys.argv and '--save' not in sys.argv
 Path(sys.argv[-1]).write_bytes(b'test only')
else:
 os.execv(REAL_PYTHON,[REAL_PYTHON,*sys.argv[1:]])
'''.replace('REAL_PYTHON',repr(sys.executable))
 for name in ('cmake','ninja','python3'):
  tool=bin/name;tool.write_text(code);tool.chmod(0o755)
 env=dict(os.environ,PATH=str(bin)+os.pathsep+os.environ['PATH'],RECIPE_CALLS=str(log))
 for key in ('OS_CMAKE_ARGS','BEEB_CMAKE_ARGS','C64_CMAKE_ARGS','LAUNCHER_CMAKE_ARGS','EXTRA_OS_CMAKE_ARGS','SDK_CMAKE_ARGS'):env.pop(key,None)
 subprocess.run(['sh',str(root/'scripts/build-five-test.sh'),str(p/'build')],env=env,check=True,capture_output=True)
 calls=[json.loads(line) for line in log.read_text().splitlines()]
 machines={next(a.split('=',1)[1] for a in args if a.startswith('-DMACHINE=')):args for args in calls if any(a.startswith('-DMACHINE=') for a in args)}
 assert set(machines)=={'master','beeb','c64','spectrum'}
 arc,=[args for args in calls if any(a.endswith('/src/machines/a3000') for a in args)]
 assert '-DA3000_TEST_266=ON' in arc and '-DA3000_HANG_TRAP=ON' in arc
 launcher,=[args for args in calls if any(a.endswith('/src/launcher') for a in args)]
 assert '-DLAUNCHER_C64_GUARD=ON' in launcher
 for args in calls:
  assert not any(a.endswith(('_DIAG=ON','_TRACE=ON','_PROFILE=ON','BANK_COPY_TRIAL=ON')) for a in args)
 for machine,args in machines.items():
  for flag in ('PRESTO_NULA_DISPLAY_EXPERIMENT','BEEBJIT_ADAPTIVE_BANKS','PRESTO_BEEB_FAST_READS','BEEBJIT_HOT_MAP','BEEBJIT_BANK_COPY_WORDS'):
   assert ('-D'+flag+'=ON' in args)==(machine=='beeb'),flag
  for flag in ('-DC64_SRAM_VIDEO=ON','-DC64_SRAM_CHIPS=ON','-DC64_RENDER_OVERLAP=OFF'):
   assert (flag in args)==(machine=='c64'),flag
  assert '-DLAUNCHER_C64_GUARD=ON' not in args
  for flag in ('-DC64_WATCHDOG=ON','-DBT_KEYBOARD_CLASSIC=ON','-DBOOT_STATUS_TRIAL=ON','-DSTARTUP_DIAG=OFF','-DWEBDIAG=OFF'):assert flag in args
 print('PASS: five-machine recipe includes A3000 at 266 MHz, excludes plugin and saves and retains input and watchdog support')

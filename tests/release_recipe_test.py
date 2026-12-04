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
 Path(sys.argv[-1]).write_bytes(b'test only')
else:
 os.execv(REAL_PYTHON,[REAL_PYTHON,*sys.argv[1:]])
'''.replace('REAL_PYTHON',repr(sys.executable))
 for name in ('cmake','ninja','python3'):
  tool=bin/name;tool.write_text(code);tool.chmod(0o755)
 env=dict(os.environ,PATH=str(bin)+os.pathsep+os.environ['PATH'],RECIPE_CALLS=str(log))
 for key in ('OS_CMAKE_ARGS','BEEB_CMAKE_ARGS','EXTRA_OS_CMAKE_ARGS','SDK_CMAKE_ARGS'):env.pop(key,None)
 subprocess.run(['sh',str(root/'scripts/build-release-four.sh'),str(p/'build')],env=env,check=True,capture_output=True)
 calls=[json.loads(line) for line in log.read_text().splitlines()]
 machines={next(a.split('=',1)[1] for a in args if a.startswith('-DMACHINE=')):args for args in calls if any(a.startswith('-DMACHINE=') for a in args)}
 assert set(machines)=={'master','beeb','c64','spectrum'}
 for machine,args in machines.items():
  assert ('-DPRESTO_NULA_DISPLAY_EXPERIMENT=ON' in args)==(machine=='beeb')
  assert ('-DBEEBJIT_ADAPTIVE_BANKS=ON' in args)==(machine=='beeb')
  for flag in ('-DC64_ABORT_DIAG=ON','-DC64_RUNTIME_DIAG=ON','-DBT_KEYBOARD_CLASSIC=ON','-DBOOT_STATUS_TRIAL=ON'):assert flag in args
 print('PASS: release wrapper enables BBC features only for BBC; all four targets retain release input/status/diagnostic flags')

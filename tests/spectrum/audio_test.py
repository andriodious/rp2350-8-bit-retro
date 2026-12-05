"""Spectrum PWM silence regression using real driver code and mocked hardware."""
from pathlib import Path
import subprocess,tempfile,json,hashlib
root=Path(__file__).resolve().parents[2]
reports=[]
with tempfile.TemporaryDirectory(prefix='spectrum-silence-') as d:
 for diag in (0,1):
  exe=Path(d)/'test'
  subprocess.run(['cc','-std=c11','-O2','-g','-Wall','-Wextra','-fsanitize=address,undefined','-fno-omit-frame-pointer',f'-DWEBDIAG={diag}','-I'+str(root/'tests/c64/audio_host/include'),str(root/'tests/spectrum/audio_silence.c'),'-o',str(exe)],check=True)
  result=subprocess.run([str(exe)],check=True,capture_output=True,text=True)
  reports.append(dict(webdiag=bool(diag),result=result.stdout.strip()))
print(json.dumps(dict(source_sha256=hashlib.sha256((root/'src/machines/spectrum/audio.c').read_bytes()).hexdigest(),sanitizers=['address','undefined'],runs=reports),indent=2))

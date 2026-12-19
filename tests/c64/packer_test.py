"""Check slot placement, overflow rejection and mandatory five-machine packaging."""
import importlib.util,json,pathlib,subprocess,sys,tempfile
root=pathlib.Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('packer',root/'tools/dual_boot_uf2.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as td:
 t=pathlib.Path(td)
 for i,n in enumerate(('launcher','master','beeb','c64','spectrum','a3000')):m.write(t/(n+'.uf2'),[(m.FLASH,bytes([i])*256)])
 args=[sys.executable,str(root/'tools/dual_boot_uf2.py'),str(root/'src/launcher/partitions.json'),*[str(t/(n+'.uf2')) for n in ('launcher','master','beeb')]]
 assert subprocess.run(args+[str(t/'out.uf2')],capture_output=True).returncode!=0
 assert subprocess.run(args+['--c64',str(t/'c64.uf2'),str(t/'out.uf2')],capture_output=True).returncode!=0
 args+=['--spectrum',str(t/'spectrum.uf2')]
 missing=subprocess.run(args+['--c64',str(t/'c64.uf2'),str(t/'out.uf2')],capture_output=True)
 assert missing.returncode!=0 and b'--a3000' in missing.stderr
 args+=['--a3000',str(t/'a3000.uf2')]
 subprocess.run(args+['--c64',str(t/'c64.uf2'),str(t/'out.uf2')],check=True,capture_output=True)
 blocks=m.blocks(t/'out.uf2');assert [a-m.FLASH for a,b in blocks]==[0,32*1024,4128*1024,8224*1024,12320*1024,13344*1024]
 assert [b[0] for a,b in blocks]==[0,1,2,3,4,5]
 for name,limit in [('master',4096),('beeb',4096),('c64',4096),('spectrum',1024),('a3000',992)]:
  file=t/(name+'.uf2')
  for delta in (-256,0):
   m.write(file,[(m.FLASH,b'X'*256),(m.FLASH+limit*1024+delta,b'Y'*256)])
   result=subprocess.run(args+['--c64',str(t/'c64.uf2'),str(t/'out.uf2')],capture_output=True)
   if delta: assert result.returncode==0,result.stderr
   else: assert result.returncode!=0 and b"doesn't fit slot" in result.stderr
  m.write(file,[(m.FLASH,b'Z'*256)])
 try:m.write(t/'bad.uf2',[(m.FLASH,b'X'*256),(m.FLASH,b'Y'*256)])
 except SystemExit:pass
 else:raise AssertionError('overlap accepted')
print('UF2 slot placement and bounds: passed')

import ctypes as c,json
from pathlib import Path
l=c.CDLL(str(Path('results/key-timing/libmaster.dylib').resolve()))
l.beeb_new.argtypes=[c.c_char_p,c.c_char_p];l.beeb_new.restype=c.c_void_p
l.beeb_frames.argtypes=[c.c_void_p,c.c_int]
l.beeb_ram.argtypes=[c.c_void_p];l.beeb_ram.restype=c.POINTER(c.c_ubyte)
l.beeb_key.argtypes=[c.c_void_p,c.c_int,c.c_int]
l.beeb_state_size.restype=c.c_size_t
l.beeb_save.argtypes=[c.c_void_p,c.c_void_p];l.beeb_load.argtypes=[c.c_void_p,c.c_void_p]
roms=b'../c64-integration/presto-multimachine/roms/mos3.20'
l.touch_frames.argtypes=[c.c_void_p,c.c_int]
l.touch_command.argtypes=[c.c_void_p,c.c_char_p]
l.touch_basic.argtypes=[c.c_void_p]
results=[]
for title,disc in [('builtin','../clean-github-20261116/discs/elite-master-flicker-free-sng47.ssd'),('solid','/Users/anightin/Downloads/solid-elite-bbc-master.ssd')]:
 b=l.beeb_new(roms,disc.encode());assert b
 l.beeb_frames(b,1500)
 ram=l.beeb_ram(b)
 print(title,'initial',hex(ram[0x85]),hex(ram[0x81]),flush=True)
 snapshot=c.create_string_buffer(l.beeb_state_size());l.beeb_save(b,snapshot)
 for hold in [5]:
  rows=[]
  for phase in range(100):
   l.beeb_load(b,snapshot);l.touch_frames(b,phase)
   l.touch_command(b,b"d55 u55");l.touch_frames(b,120)
   rows.append([phase,ram[0x85],ram[0x81]])
  from collections import Counter
  print(title,hold,Counter(tuple(x[1:]) for x in rows),flush=True)
  results.append(dict(game=title,hold=hold,rows=rows))
Path('results/key-timing/master-api.json').write_text(json.dumps(results,indent=2))

assert all(row[1:]==[32,0] for result in results for row in result["rows"])
print("PASS: production touch queue accepts all 200 Master title phases without skipping",flush=True)
for phase in range(50):
 l.touch_basic(b);l.touch_frames(b,phase)
 l.touch_command(b,b"d41 u41 d41 u41 d0 d41 u41 u0")
 l.touch_frames(b,150)
 ram=l.beeb_ram(b)
 text=bytes(ram[0x7c00:0x7fe8])
 assert b">AAa " in text,text
print("PASS: 50 Master BASIC phases produce exactly AAa",flush=True)

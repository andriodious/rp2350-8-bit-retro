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
results=[]
for title,disc in [('builtin','../clean-github-20261116/discs/elite-master-flicker-free-sng47.ssd'),('solid','/Users/anightin/Downloads/solid-elite-bbc-master.ssd')]:
 b=l.beeb_new(roms,disc.encode());assert b
 l.beeb_frames(b,1500)
 ram=l.beeb_ram(b)
 print(title,'initial',hex(ram[0x85]),hex(ram[0x81]),flush=True)
 snapshot=c.create_string_buffer(l.beeb_state_size());l.beeb_save(b,snapshot)
 for hold in [3,10]:
  rows=[]
  for phase in range(100):
   l.beeb_load(b,snapshot);l.beeb_frames(b,phase)
   l.beeb_key(b,0x55,1);l.beeb_frames(b,hold);l.beeb_key(b,0x55,0);l.beeb_frames(b,120)
   rows.append([phase,ram[0x85],ram[0x81]])
  from collections import Counter
  print(title,hold,Counter(tuple(x[1:]) for x in rows),flush=True)
  results.append(dict(game=title,hold=hold,rows=rows))
Path('results/key-timing/master.json').write_text(json.dumps(results,indent=2))

exec(open('tests/touch_keys/master_probe.py').read().split('results=[]')[0])
l.beeb_shot.argtypes=[c.c_void_p,c.c_void_p,c.c_int];l.beeb_shot.restype=c.c_int
for name,disc in [('master-builtin','../clean-github-20261116/discs/elite-master-flicker-free-sng47.ssd'),('master-solid','/Users/anightin/Downloads/solid-elite-bbc-master.ssd')]:
 b=l.beeb_new(roms,disc.encode());l.beeb_frames(b,1500)
 buf=(c.c_ubyte*(1024*625))();w=l.beeb_shot(b,buf,2);h=l.beeb_shot_height();print(name,w,h)
 rgb=bytes(v for px in buf[:w*h] for v in ((255 if px&1 else 0),(255 if px&2 else 0),(255 if px&4 else 0)))
 Path('results/key-timing/'+name+'.ppm').write_bytes(f'P6\n{w} {h}\n255\n'.encode()+rgb)
 Path('results/key-timing/'+name+'.ram').write_bytes(bytes(l.beeb_ram(b)[:65536]))

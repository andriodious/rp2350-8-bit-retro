"""Generate a deterministic RAM-only 128K tone, noise and paging stress case."""
from pathlib import Path
from struct import pack
header = bytearray(86)
header[8:10]=pack('<H',0xbff0)
header[30:34]=pack('<HH',54,0x8000)
header[34]=4
banks=[bytearray(16384) for _ in range(8)]
code=bytearray([0xf3])  # DI
def write(reg,value):
    code.extend([1,253,255,62,reg,237,121,6,191,62,value,237,121])
for reg,value in enumerate([73,1,94,1,25,2,9,0,10,16,8,32,0,10]):
    write(reg,value)
start=len(code)
for n in range(8):
    # Map a page, touch the top window and change tone period and noise.
    code.extend([1,253,127,62,n|(8 if n&1 else 0),237,121,50,255,255])
    write(0,30+n*23)
    write(6,1+n*3)
    code.extend([6,120,16,254])
code.extend([195,*pack('<H',0x8000+start)])
banks[2][:len(code)]=code
for i,bank in enumerate(banks):
    header.extend([255,255,i+3])
    header.extend(bank)
Path('perf/sound.z80').write_bytes(header)

"""Generate an original RAM-only Spectrum 128K paging and display check."""
from pathlib import Path
from struct import pack
banks=[bytearray(16384) for _ in range(8)]
code=bytearray([0xf3,1,0xfd,0x7f])  # DI, LD BC,7FFD
def page(n): code.extend([0x3e,n,0xed,0x79])
for n in range(8):
    page(n)
    code.extend([0x3e,0xa0+n,0x32,0xff,0xff])
fail=[]
for n in range(8):
    page(n)
    code.extend([0x3a,0xff,0xff,0xfe,0xa0+n,0xc2])
    fail.append(len(code))
    code.extend([0,0])
loop=len(code)
for n in (5,15):
    page(n)
    code.extend([0x3e,4,0xd3,0xfe,0x11,0x00,0x80,0x1b,0x7a,0xb3,0x20,0xfb])
code.extend([0xc3,*pack('<H',0x8000+loop)])
for offset in fail:code[offset:offset+2]=pack('<H',0x8000+len(code))
code.extend([0x3e,2,0xd3,0xfe,0x76])
banks[2][:len(code)]=code
for bank,ink,rows in [(5,5,[31,16,16,30,1,1,30]),(7,6,[31,1,2,4,8,8,8])]:
    screen=banks[bank]
    screen[6144:6912]=bytes([64+ink])*768
    for y in range(112):
        sy=40+y
        base=((sy&192)<<5)|((sy&7)<<8)|((sy&56)<<2)
        for x in range(80):
            if rows[y//16] & (16>>(x//16)):screen[base+11+x//8]|=128>>(x%8)
def snapshot(v):
    h=bytearray(32+v)
    h[8:10]=pack('<H',0xbff0)
    h[30:34]=pack('<HH',v,0x8000)
    h[34]=3 if v==23 else 4
    h[38]=7
    h[39+7]=63
    for i in [7,0,4,6,1,2,5,3]:
        if v==23 or i in (2,5,7):
            h.extend([255,255,i+3]);h.extend(banks[i])
        else:
            block=bytes([237,237,255,0])*64+bytes([237,237,64,0])
            h.extend(pack('<HB',len(block),i+3));h.extend(block)
    return h
for v in (23,54,55):
    Path(f'perf/paging-{v}.z80').write_bytes(snapshot(v))

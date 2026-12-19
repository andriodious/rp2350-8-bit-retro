"""Compare every programmed block with its payload and protect user flash."""
from pathlib import Path
import json, struct, sys
root=Path(__file__).resolve().parents[2]
build=Path(sys.argv[1])
def blocks(path):
    data=path.read_bytes()
    assert len(data)%512==0
    for off in range(0,len(data),512):
        m0,m1,flags,addr,n,i,count,family=struct.unpack_from('<8I',data,off)
        assert m0==0x0a324655 and m1==0x9e5d5157
        assert struct.unpack_from('<I',data,off+508)[0]==0x0ab16f30
        chunk=data[off+32:off+32+n]
        if flags&0x8000 and chunk==b'\xef'*n:continue
        assert n==256 and addr%256==0
        yield addr-0x10000000,chunk
parts=json.loads((root/'src/launcher/partitions.json').read_text())['partitions']
expected={}
for p in [dict(name='launcher',start='0K',size='32K')]+parts:
    if p['name']=='app':continue
    start,size=[int(p[k][:-1])*1024 for k in ('start','size')]
    image,=(build/p['name']).glob('*.uf2')
    for off,data in blocks(image):
        assert 0<=off<=size-256 and start+off not in expected
        expected[start+off]=data
actual=list(blocks(build/'rp2350-8-bit-retro-presto.uf2'))
assert len(actual)==len(expected) and dict(actual)==expected
assert max(expected)+256<=14*1024*1024
print('All',len(actual),'blocks match the launcher and five payloads. App and user data untouched.')

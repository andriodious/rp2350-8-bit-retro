"""Estimate advance() cycles per ARM2 step from counters shared by USB and QEMU.
Run with build-five/r04/local as the argument. No third-party dependencies.
"""
import json
import sys
from pathlib import Path
from statistics import mean, pstdev

root = Path(sys.argv[1])
keys = 'thumb slopes alu motion columns poll_steps decodes slow'.split()

def delta(a,b,k):
    return (int(b[k])-int(a[k])) % 2**32

def hardware(tag):
    rows = [json.loads(s) for s in (root/f'hang{tag}.jsonl').open() if s.endswith('\n')]
    rows = [x for x in rows if (x['disc_reads'],x['disc_crc'],x['mode13']) ==
            ('268','b894e371','1')]
    out = []
    steps = 0
    for a,b in zip(rows,rows[1:]):
        assert all(x['SYS']=='250000000' and x['trap']=='none' and x['muted']=='0'
                   and x['vol']=='3' for x in (a,b))
        assert 1490000 < delta(a,b,'host_us') < 1510000
        n = delta(a,b,'steps')
        out.append(([delta(a,b,k)/n for k in keys],250*delta(a,b,'guest_us')/n,n))
        steps += n
        if steps >= 2990000000:
            break
    return out

def fit(data):
    # Standardised ridge regression with a fixed unit penalty. Leave intercept free.
    cols = list(zip(*(x for x,y,n in data)))
    centre = [mean(c) for c in cols]
    scale = [pstdev(c) or 1 for c in cols]
    def features(x):
        return [1]+[(v-m)/s for v,m,s in zip(x,centre,scale)]
    size = len(keys)+1
    matrix = [[float(i==j and i>0) for j in range(size+1)] for i in range(size)]
    for x,y,n in data:
        z = features(x)
        for i,a in enumerate(z):
            for j,b in enumerate(z+[y]):
                matrix[i][j] += a*b
    for i in range(size):
        pivot = matrix[i][i]
        assert pivot > 1e-10
        matrix[i] = [x/pivot for x in matrix[i]]
        for j in range(size):
            if j!=i:
                matrix[j] = [a-matrix[j][i]*b for a,b in zip(matrix[j],matrix[i])]
    def predict(x):
        return sum(row[-1]*v for row,v in zip(matrix,features(x)))
    return predict

def score(label,train,test):
    model = fit(train)
    baseline = mean(y for x,y,n in train)
    actual = sum(n*y for x,y,n in test)
    pred = sum(n*model(x) for x,y,n in test)
    print(label,'intervals',len(test),'constant MAE, model MAE (cycles/step), time bias %',
          *(round(x,3) for x in (mean(abs(y-baseline) for x,y,n in test),
          mean(abs(y-model(x)) for x,y,n in test),100*(pred/actual-1))))

def replay(path):
    rows = [list(map(int,s.split()[1:])) for s in path.read_text().splitlines()
            if s.startswith('Replay ')]
    assert len(rows)==3 and all(len(r)==22 and r[0]==4000000 for r in rows)
    return [v/12000000 for v in rows[-1][15:21]+[sum(r[k] for r in rows) for k in (2,3)]]

old,new = hardware('26'),hardware('27')
score('R26 first half to second',old[:180],old[180:])
score('R26 to R27 without software correction',old,new)
if len(new)>61:
    score('R27 opening to later',new[:60],new[60:])
# Compare observed workload against 4M-step replay checkpoints. Distances are
# RMS deviations in units of R26 USB feature standard deviations.
scale = [pstdev(c) or 1 for c in zip(*(x for x,y,n in old))]
def distance(x,y):
    return mean(((a-b)/s)**2 for a,b,s in zip(x,y,scale))**0.5

model = fit(old)
points = []
paths = sorted(root.glob('cal27-*.out'))
assert len(paths)==10
if '--extended' in sys.argv:
    paths += sorted(root.glob('extra27-*.out'))
    assert len(paths)==35
for path in paths:
    x = replay(path)
    nearest = min(distance(x,z) for z,y,n in old)
    print(path.stem,'nearest USB distance',round(nearest,2),
          'R26 cycles/step',round(model(x),2) if nearest<1 else 'outside sample')
    prev = [0]*6
    for line in path.read_text().splitlines():
        if line.startswith('Replay '):
            r = list(map(int,line.split()[1:]))
            counts = [(a-b)%2**32 for a,b in zip(r[15:21],prev)]
            points.append([v/r[0] for v in counts+r[2:4]])
            prev = r[15:21]
assert len(points)==3*len(paths)
for tag,data in [('26',old),('27',new)]:
    gaps = [(min(distance(x,z) for z in points),n*y,y,x) for x,y,n in data]
    print(tag,'guest time % with nearest RMS distance > 0.5 and > 1',
          *[round(100*sum(t for d,t,y,x in gaps if d>cut)/sum(t for d,t,y,x in gaps),2)
            for cut in (0.5,1)])
    for i in sorted(range(len(gaps)),key=lambda i:gaps[i][0],reverse=True)[:3]:
        d,t,y,x = gaps[i]
        print(i,'distance',round(d,2),'cycles',round(y,2),'counter %',*[round(v*100,2) for v in x])

"""Compare archived Starfighter USB logs and matched M33 replays. Run with r04/local as argument."""
import argparse
import json
from pathlib import Path
from math import dist

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('root', type=Path)
parser.add_argument('--candidate', help='replay prefix for a new R27-based optimisation')
parser.add_argument('--extended', action='store_true', help='include 25 paired scenes for R27 and later')
parser.add_argument('--validate28', action='store_true', help='score the candidate against hang28.jsonl without refitting')
parser.add_argument('--next', help='compare this replay prefix with R28 using its measured USB workload')
parser.add_argument('--motion-chain', action='store_true',
                    help='allow only motion path coverage to change beyond the state fields')
args = parser.parse_args()
if args.next and not (args.validate28 and args.extended):
    parser.error('--next requires --extended --validate28 and the R28 candidate')
if args.validate28 and not args.candidate:
    parser.error('--validate28 requires --candidate')
root = args.root
fields = 'thumb slopes alu motion columns poll_steps indexed'.split()
# Normalise by typical percentage-point differences between workloads.
scale = (20, 6, 0.7, 0.4, 4, 15)
def mix(counts, steps):
    return [100*v/steps/s for v, s in zip(counts, scale)]  # indexed duplicates thumb

def rows(tag, name):
    lines = (root / f'{tag}-{name}.out').read_text().splitlines()
    data = [list(map(int, l.split()[1:])) for l in lines if l.startswith('Replay ')]
    assert len(data) == 3 and all(r[0] == 4000000 and not any(r[4:6]) for r in data)
    if tag in ('cal27','paired27','extra27'):
        assert next(l.split()[1:] for l in lines if l.startswith('Initial ')) == ['0']*7
    return data

samples = {}
for scene in 's23-4 s23-5 1400000 s23-7 s23-10 s23-16 100000 400000 700000 1100000'.split():
    prev = [0]*7
    trial = rows(args.candidate,scene) if args.candidate else rows('final27',scene)
    for z,a,b,c,m in zip(trial,*(rows(tag, scene) for tag in ('ref26','focus26','final27','cal27'))):
        assert z[4:15] == a[4:] == b[4:] == c[4:] == m[4:15] and len(m)==22
        counts = [(v-u) % 2**32 for u,v in zip(prev,m[15:])]
        prev = m[15:]
        samples[tuple(b[6:])] = mix(counts,b[0]), b[1]/a[1], c[1]/b[1], z[1]/c[1]

def delta(a,b,key):
    return (int(b[key])-int(a[key])) % 2**32

def load(tag, mhz):
    records = [json.loads(l) for l in (root / f'hang{tag}.jsonl').open() if l.endswith('\n')]
    data = [r for r in records if (r['disc_crc'],r['disc_reads'],r['mode13'])==('b894e371','268','1')]
    for i,row in enumerate(data):
        if delta(data[0],row,'steps')>=2990000000:
            data = data[:i+1]
            break
    assert all(int(r['SYS'])==mhz*10**6 and r['trap']=='none' and r['vol']=='3' and r['muted']=='0' for r in data)
    for a,b in zip(data,data[1:]):
        assert 1490000 < delta(a,b,'host_us') < 1510000
        assert not any(delta(a,b,k) for k in 'drop stall faults disc_errors dma_late'.split())
    return data

def project(data, target, index, neighbours=3, factor=1, clock=False, cap=True, pool=samples):
    actual = estimate = active = paced = 0
    left = target
    for a,b in zip(data,data[1:]):
        n = delta(a,b,'steps')
        weight = min(left,n)/n
        x = mix([delta(a,b,k) for k in fields],n)
        near = sorted(pool.values(),key=lambda r:dist(x,r[0]))[:neighbours]
        ratio = 250/266 if clock else sum(r[index] for r in near)/len(near)
        host,guest,wait = (delta(a,b,k) for k in ('host_us','guest_us','paced_us'))
        actual += weight*host
        active += weight*guest
        paced += weight*wait
        # Preserve observed waits, charge savings only to advance(), cap at 8 Msteps/s.
        estimate += weight*max(n/8 if cap else 0,host-guest*(1-ratio)*factor)
        left -= min(left,n)
        if not left:
            return actual,estimate,active,paced
    raise ValueError('capture too short')

logs = [load('25',250),load('26',250),load('26-266',266)]
print('unique checkpoints',len(samples))
for target in (550000000, 2990000000):
    print('steps',target)
    times = [project(d,target,1)[0] for d in logs]
    for d in logs:
        t,_,g,p = project(d,target,1)
        print('seconds, speed %, guest s, paced s',*(round(v,3) for v in (t/1e6,target*12.5/t,g/1e6,p/1e6)))
    print('266 predicted seconds',project(logs[1],target,1,clock=True)[1]/1e6)
    for k in (1,3,5):
        t,p,*_ = project(logs[0],target,1,k)
        factor = (t-times[1])/(t-p)
        print('k, R26 predicted %, realised savings fraction',k,target*12.5/p,factor)
        for n in (target,delta(logs[1][0],logs[1][60],'steps')):
            print(n,'R27 raw and adjusted %',*[n*12.5/project(logs[1],n,2,k,f)[1] for f in (1,factor)])

d = logs[1]
i = min(range(56),key=lambda i:delta(d[i],d[i+5],'steps')/delta(d[i],d[i+5],'host_us'))
slow = d[i:i+6]
clock_factor = (times[1]-times[2])/(times[1]-project(d,target,1,clock=True)[1])
for segment,n in ((d,target),(d,delta(d[0],d[60],'steps')),(slow,delta(slow[0],slow[-1],'steps'))):
    t,p,g,w = project(segment,n,2)
    print('R26 %, R27 %, clock sensitivity %, further throughput needed %',
          n*12.5/t,n*12.5/p,n*12.5/project(segment,n,2,factor=clock_factor)[1],100*(p/(n/8)-1))

# Optional validation against hardware. Compare fixed intervals in guest steps
# separately from the slowest sliding wall-clock window.
def elapsed(data, steps):
    us = 0
    for a,b in zip(data,data[1:]):
        n = delta(a,b,'steps')
        if steps <= n:
            return us + delta(a,b,'host_us') * steps/n
        us += delta(a,b,'host_us')
        steps -= n
    return None

if args.extended:
    paths = sorted(root.glob('extra27-*.out'))
    assert len(paths)==25
    for path in paths:
        scene = path.stem[len('extra27-'):]
        prev = [0]*7
        for b,c,z in zip(rows('extra27',scene),rows('paired27',scene),
                         rows(args.candidate or 'paired27',scene)):
            assert b[4:] == c[4:] and len(b)==22 and z[4:15]==c[4:15]
            counts = [(v-u) % 2**32 for u,v in zip(prev,b[15:])]
            prev = b[15:]
            samples.setdefault(tuple(b[6:15]),(mix(counts,b[0]),None,c[1]/b[1],z[1]/c[1]))
    print('extended unique checkpoints',len(samples))

if (root/'hang27.jsonl').exists() and (root/'hang27.jsonl').stat().st_size:
    candidate = load('27',250)
    observed = load('28',250) if args.validate28 else []
    captured = delta(observed[0],observed[-1],'steps') if observed else 0
    if args.validate28:
        print('R28 validated samples, steps',len(observed),captured)
    start = delta(d[0],slow[0],'steps')
    end = start + delta(slow[0],slow[-1],'steps')
    for name,data in zip(('R26','R26-266','R27'),[d,logs[2],candidate]):
        if len(data)<61:
            print(name,'waiting for demo',len(data))
            continue
        speeds = [12.5*delta(a,b,'steps')/delta(a,b,'host_us')
                  for a,b in zip(data[:56],data[5:61])]
        print(name,'opening and slowest %',12.5*delta(data[0],data[60],'steps')/
              delta(data[0],data[60],'host_us'),min(speeds))
        for lo,hi in [(0,561697600),(start,end),(0,2990000000)]:
            finish = elapsed(data,hi)
            if finish is not None:
                duration = finish-elapsed(data,lo)
                print(name,lo,hi,'seconds',duration/1e6,'%',12.5*(hi-lo)/duration)

    # Fit only the opening. Use the independent R26 clock experiment to
    # estimate how much faster execution turns into extra pacing by phase.
    opening = 561697600
    total = 2990000000
    available = delta(candidate[0],candidate[-1],'steps') if candidate else 0

    def period(data,lo,hi,index,cap=False,pool=samples):
        def totals(n):
            return project(data,n,index,cap=cap,pool=pool) if n else (0,0,0,0)
        wall,model,guest,wait = (b-a for a,b in zip(totals(lo),totals(hi)))
        return wall,guest,wait,wall-guest-wait,wall-model

    if available >= opening:
        base = period(d,0,opening,2)
        measured = period(candidate,0,opening,2)
        transfer = (base[1]-measured[1])/base[4]
        print('opening guest savings transfer',transfer)

        validation_errors = []
        later_errors = []
        opening_ratio = None
        def evaluate(lo,hi):
            global opening_ratio
            a,g,p,o,saving = period(d,lo,hi,2)
            original = a-period(d,lo,hi,2,cap=True)[4]
            b,h,q,r,trial = period(candidate,lo,hi,3)
            _,fast,wait,_,_ = period(logs[2],lo,hi,2)
            lost = min(1,max(0,(wait-p)/(g-fast))) if g>fast else 0
            budget = (hi-lo)/8
            def corrected(wall,raw):
                return max(budget,wall-raw*transfer*(1-lost))
            def speed_pct(t):
                return 100*budget/t
            print('steps',lo,hi,'guest saved, extra pace, other change, raw guest forecast (s)',
                  *(round(v/1e6,4) for v in (g-h,q-p,r-o,saving)))
            print('pace fraction, original, revised, actual %',
                  *(round(v,3) for v in (lost, speed_pct(original),
                                         speed_pct(corrected(a,saving)),speed_pct(b))))
            if args.candidate:
                print(args.candidate,'estimated %',round(speed_pct(corrected(b,trial)),3),
                      'seconds',round(corrected(b,trial)/1e6,3),
                      'uncorrected %',round(speed_pct(b-trial),3))
                if captured >= hi:
                    wall,active,paced,other,_ = period(observed,lo,hi,3)
                    forecast = corrected(b,trial)
                    print('R28 seconds, %, gain %, actual minus forecast pp',
                          *(round(v,4) for v in (wall/1e6,speed_pct(wall),100*(b/wall-1),
                                                 speed_pct(wall)-speed_pct(forecast))))
                    print('R28 guest saved, extra pace, other change, wall saved, forecast guest saved (s)',
                          *(round(v/1e6,4) for v in (h-active,paced-q,other-r,b-wall,trial*transfer)))
                    if hi-lo == width:
                        validation_errors.append(abs(wall-forecast)/1e6)
                    if lo == 0 and hi == opening and b > forecast:
                        opening_ratio = (b-wall)/(b-forecast)
                        print('R28 opening fraction of predicted wall saving',round(opening_ratio,5))
                    # Two windows had already been inspected when this
                    # diagnostic was proposed. Score only subsequent windows.
                    if opening_ratio is not None and hi-lo == width and lo >= opening+2*width:
                        adjusted = max(budget,b-opening_ratio*(b-forecast))
                        later_errors.append((abs(wall-forecast)/1e6,abs(wall-adjusted)/1e6))
                if opening_ratio is not None and lo == 0 and hi == total:
                    adjusted = max(budget,b-opening_ratio*(b-corrected(b,trial)))
                    print('R28 opening-adjusted full seconds, %',round(adjusted/1e6,3),
                          round(speed_pct(adjusted),3))
            return (abs(original-b),abs(corrected(a,saving)-b))

        width = 300000000
        evaluate(0,opening)
        if args.candidate:
            # Same guest work as the lowest R26 opening window. The
            # minimum over a new run can occur at another point.
            evaluate(start,end)
        errors = [evaluate(lo,lo+width) for lo in range(opening,min(available,total)-width+1,width)]
        if validation_errors:
            print('R28 independent windows, mean absolute error (s)',len(validation_errors),
                  round(sum(validation_errors)/len(validation_errors),4))
        if later_errors:
            print('R28 later windows, original and opening-adjusted MAE (s)',len(later_errors),
                  *(round(sum(e)/len(e),4) for e in zip(*later_errors)))
        if errors:
            print('non-overlapping test windows',len(errors),'mean absolute errors in seconds',
                  *(sum(e)/len(e)/1e6 for e in zip(*errors)))
        if available >= total:
            evaluate(opening,total)
            evaluate(0,total)

        if args.next:
            if captured < total:
                raise ValueError('R28 capture incomplete')
            # Compare paired runs on the R28 counter mix. Repeated snapshots
            # must not overweight a single guest checkpoint.
            paired = {}
            for path in sorted(root.glob(f'{args.candidate}-*.out')):
                name = path.stem[len(args.candidate)+1:]
                prev = [0]*len(fields)
                for x,y in zip(rows(args.candidate,name),rows(args.next,name)):
                    assert len(x)==len(y)==22
                    # The longer motion path can cover more of the same guest
                    # work. Match architectural state and all other counters.
                    assert x[4:18]==y[4:18] and x[19:]==y[19:]
                    assert x[18]==y[18] or (args.motion_chain and y[18]>=x[18])
                    counts = [(v-u)%2**32 for u,v in zip(prev,x[15:])]
                    prev = x[15:]
                    paired.setdefault(tuple(x[6:15]), (mix(counts,x[0]),y[1]/x[1]))
            if len(paired)!=len(samples):
                raise ValueError('incomplete paired replays')
            def estimate_next(lo,hi):
                old,guest,wait,_,raw = period(candidate,lo,hi,3)
                wall,active,pace,_,_ = period(observed,lo,hi,3)
                # A single overall conversion is more stable than fitting
                # a fraction to a short heavy segment with little waiting.
                return old,wall,raw,guest-active,pace-wait
            prior,current,raw,active_gain,added_wait = estimate_next(0,total)
            print('R29 unique pairs, guest transfer, extra wait fraction, net transfer',
                  len(paired),active_gain/raw,added_wait/active_gain,(prior-current)/raw)
            for lo,hi in [(0,opening),(start,end),(0,total)]:
                old,wall,raw_local,_,_ = estimate_next(lo,hi)
                trial = period(observed,lo,hi,1,pool=paired)[4]
                for label,f in [('overall',(prior-current)/raw),('phase',(old-wall)/raw_local)]:
                    seconds = max((hi-lo)/8,wall-trial*f)/1e6
                    print('R29',label,lo,hi,round(seconds,4),round((hi-lo)/80000/seconds,4))

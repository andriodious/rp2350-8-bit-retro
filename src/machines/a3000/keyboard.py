"""Generate physical, panel and browser keys from the same A3000 layout."""
import json,sys
from pathlib import Path
keys=[]
def row(y,x,labels,hids,scans,widths=None,dark=False):
    assert len(labels.split())==len(hids)==len(scans)
    for i,(label,hid,scan) in enumerate(zip(labels.split(),hids,scans)):
        w=(widths or {}).get(i,4)
        keys.append([label,hid,scan,x,y,w,2 if y==0 and 1<=scan<=12 else int(dark or len(label)>1)])
        x+=w
def span(a,n):return range(a,a+n)
row(0,0,'Esc',[41],[0])
for i in range(3):row(0,7+18*i,' '.join('F%d'%(i*4+j+1) for j in range(4)),span(58+i*4,4),span(1+i*4,4))
row(0,62,'Prt Scr Brk',span(70,3),span(13,3))
row(1,0,'` 1 2 3 4 5 6 7 8 9 0 - = £ BS',[53,*span(30,10),45,46,100,42],span(16,15))
row(2,0,'Tab Q W E R T Y U I O P [ ] '+chr(92),[43,*[ord(c)-61 for c in 'QWERTYUIOP'],47,48,49],span(38,14),{0:6,13:6})
row(3,0,"Ctrl A S D F G H J K L ; ' Return",[224,*[ord(c)-61 for c in 'ASDFGHJKL'],51,52,40],span(59,13),{0:7,12:9})
row(4,0,'Shift Z X C V B N M , . / Shift',[225,*[ord(c)-61 for c in 'ZXCVBNM'],54,55,56,229],[76,*span(78,11)],{0:9,11:11})
row(5,0,'Caps',[57],[93],{0:6})
row(5,10,'Alt Space Alt',[226,44,230],span(94,3),{0:6,1:28,2:6})
row(5,54,'Ctrl',[228],[97],{0:6})
row(1,62,'Ins Home PgU',span(73,3),span(31,3))
row(2,62,'Del Copy PgD',span(76,3),span(52,3))
row(4,66,'↑',[82],[89],dark=True)
row(5,62,'← ↓ →',[80,81,79],span(98,3),dark=True)
row(1,76,'Num / * #',[83,84,85,103],span(34,4),dark=True)
row(2,76,'7 8 9 -',[95,96,97,86],span(55,4),dark=True)
row(3,76,'4 5 6 +',[92,93,94,87],span(72,4),dark=True)
row(4,76,'1 2 3',span(89,3),span(90,3),dark=True)
row(5,76,'0 .',[98,99],span(101,2),{0:8},True)
row(4,88,'Ent',[88],[103])
assert len(keys)==len(set(k[1] for k in keys))==len(set(k[2] for k in keys))==103
out=Path(sys.argv[1])
with (out/'arc_targets.inc').open('w') as f:
    for label,hid,scan,x,y,w,col in keys:
        label={'↑':'UP','↓':'DOWN','→':'RIGHT','←':'LEFT','£':'POUND'}.get(label,label)
        if x>=76:label='PAD '+label
        print('{%s,%d},'%(json.dumps(label.upper()),scan),file=f)
with (out/'keyboard.inc').open('w') as f:
    for label,hid,scan,x,y,w,col in keys:
        label={'↑':'^','↓':'V','→':'>','←':'<','£':'L','\\':'/'}.get(label,label)
        print('{%s,%d,%d,%d,%d,%d,%d},'%(json.dumps(label.upper()),hid,scan,x,y,w,col),file=f)
(out/'a3000.html').write_text(Path(sys.argv[2]).read_text().replace('/*LAYOUT*/[]',json.dumps(keys)))

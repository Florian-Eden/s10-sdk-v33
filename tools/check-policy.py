"""Independently verify the per-frame numeric outputs in both SDK tests."""
from pathlib import Path
import csv,math,hashlib,sys
base=Path(sys.argv[1])
def rows(variant,kp,kd):
    f=base/(variant+'.csv')
    with f.open() as stream:
        r=csv.reader(stream)
        assert next(r)==['frame','joint','kp','pos','kd','vel','tau']
        lines=list(r)
    assert len(lines)==181*16
    for rownum,row in enumerate(lines):
        n,j=divmod(rownum,16)
        assert len(row)==7 and [int(v) for v in row[:2]]==[n,j]
        p,pos,d,vel,tau=map(float,row[2:])
        assert all(math.isfinite(x) for x in [p,pos,d,vel,tau])
        step=n%180
        assert abs(p - kp[j%4]*(.2+.8*step/150 if step<150 else 1))<2.5e-5
        assert abs(d - kd[j%4]*(1.5 if step<150 else 1))<1.5e-6
        if n==180:assert row[2:]==lines[j][2:]
    print('PASS',variant,len(lines),'joint records, 150 transition + 30 steady + 1 re-entry frames')
    print('frame 150 kp',[round(float(row[2]),5) for row in lines[2400:2404]])
    print('frame 150 kd',[round(float(row[4]),5) for row in lines[2400:2404]])
    print('SHA-256',hashlib.sha256(f.read_bytes()).hexdigest())
    return lines
a=rows('default',[80,80,80,0],[2,2,2,.8])
b=rows('changed',[81,82,83,0],[2.1,2.2,2.3,.9])
delta=max(abs(float(x[i])-float(y[i])) for x,y in zip(a,b) for i in [3,5,6])
print('Largest position, velocity or feedforward difference:',delta)
assert delta<1e-5 and any(x[2]!=y[2] for x,y in zip(a,b)) and all(x[4]!=y[4] for x,y in zip(a,b))
print('PASS Policy gain changes confirmed in outputs from the original S10 policy and ONNX model.')

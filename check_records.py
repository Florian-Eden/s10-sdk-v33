"""Recalculate the paired timings, coverage and gains using only records.zip and Python."""
from pathlib import Path
from statistics import median
from zipfile import ZipFile
import hashlib, json, math
if not __debug__:
    raise SystemExit("Do not use -O.")
root = Path(__file__).resolve().parent
def digest(p):
    return hashlib.sha256((root/p).read_bytes()).hexdigest()
def read(name):
    return json.loads(archive.read(name + '.json'))
def matched(label, value):
    assert refs.setdefault(label, value) == value, label
def graph_and_sim(arm):
    g = read('tests/'+arm+'-graph')
    exe = 'lib/s10_sdk_deploy/rl_deploy'
    path = '03-'+arm+'/'
    assert g.pop('exe') == read(path+'inc/install')[exe]
    assert len(g)==39 and g['exit']==0 and g['joints']==16
    matched('graph',g)
    for mode,phase,kp,kd in [('default','full',[80,80,80,0],[2,2,2,.8]),
                             ('changed','inc',[81,82,83,0],[2.1,2.2,2.3,.9])]:
        k='tests/'+arm+'-'+mode
        log=archive.read(k+'.log').decode()
        assert all(s in log for s in ['CDR round trips 22 PASS',read(path+phase+'/install')[exe],
                                      'isolated net:', 'stage 4', 'exit 0', 'PASS '+mode])
        ramps=[]
        stable=0
        for _,joints in read(k):
            assert len(joints)==16 and all(len(j)==5 and all(map(math.isfinite,j)) for j in joints)
            wheel=joints[3][2]
            if abs(wheel-kd[3]*1.5)<1e-6:
                i=round((joints[0][0]/kp[0]-.2)*150/.8)
                assert 0<=i<150 and not stable
                ramps.append(i)
                scale,damping=.2+.8*i/150,1.5
            elif abs(wheel-kd[3])<1e-6:
                scale,damping=1,1
                stable+=1
            else:
                continue
            for n,j in enumerate(joints):
                assert math.isclose(j[0],kp[n%4]*scale,rel_tol=2e-6,abs_tol=1e-6)
                assert math.isclose(j[2],kd[n%4]*damping,rel_tol=2e-6,abs_tol=1e-6)
        assert ramps==list(range(150)) and stable>=20
        print(arm,mode,'16 joints',len(ramps),'ramp frames',stable,'steady frames')
refs={}
with ZipFile(root/'records.zip') as archive:
    assert archive.testzip() is None
    env=read('environment')
    assert digest('candidate.patch')==env['patch_sha256']
    assert digest('colcon_s10.sh')==env['launcher_sha256']
    rows=read('summary')['runs']
    assert len(rows)==4
    for i,row in enumerate(rows,1):
        assert row['round']==i and row['order']==(['base','v33'] if i%2 else ['v33','base'])
        for arm in row['order']:
            path=f'{i:02}-{arm}/'
            assert archive.read(path+'gains.diff').count(b'\n+')==3
            for phase in ['full','inc']:
                q=path+phase+'/'
                info=read(q+'time')
                assert info['status']==0 and info['launcher_sha256']==env['launcher_sha256']
                assert info['preexisting']==(['src'] if phase=='full' else ['build','install','log','src'])
                assert info['wall_ns']/1e9==row[arm][phase]
                matched('command',info['child'][3:])
                assert b'2 packages finished' in archive.read(q+'colcon.log')
                matched('paths',sorted(read(q+'install')))
            orig=read(path+'full/object_hashes')
            now=read(path+'inc/object_hashes')
            assert orig.keys()==now.keys() and len(orig)==(177 if arm=='base' else 62)
            changed=[k for k in orig if orig[k]!=now[k]]
            assert changed==(['build/s10_sdk_deploy/CMakeFiles/rl_deploy.dir/main.cpp.o'] if arm=='base' else [])
            exe='lib/s10_sdk_deploy/rl_deploy'
            a,b=[read(path+p+'/install')[exe] for p in ('full','inc')]
            assert a!=b
            if arm=='v33':
                diff=read(path+'section_check')
                assert (a,b)==(diff['initial'],diff['verified'])
            gen=read(path+'generation')
            api=read(path+'symbols')
            inputs=read(path+'expanded')
            assert len(gen)==501 and sum(map(len,api.values()))==833 and len(inputs['generated'])==171
            matched('generation',gen)
            matched('exports',api)
            matched('generated sources',inputs['generated'])
    for phase,maximum in [('full',.20),('inc',.10)]:
        a,b=[median(row[arm][phase] for row in rows) for arm in ('base','v33')]
        assert all(row['v33'][phase]<=row['base'][phase]*maximum for row in rows)
        print(f'{phase}  {a:.6f} s -> {b:.6f} s  {b/a:.4%}  4/4')
    for arm in ('base','v33'):
        graph_and_sim(arm)
    print('PASS',len(refs['paths']),'installed paths, 501 generated files, 833 exports, 39 ROS checks')

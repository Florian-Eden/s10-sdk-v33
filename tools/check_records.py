"""Recompute the published ratios and every changed-object list offline."""
import json,re,statistics,subprocess,sys,hashlib,os
from pathlib import Path
if not __debug__:sys.exit('Do not disable assertions')
root=Path(__file__).resolve().parents[1]
os.chdir(root)
records=root/'records'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text())
def manifest(name):
    return {line[66:]:line[:64] for line in (records/(name+'.sha256')).read_text().splitlines()}
up=manifest('upstream')
candidate=manifest('pure129')
assert len(up)==4463 and len(candidate)==4479
assert {str(p):sha(p) for p in Path('src').rglob('*') if p.is_file()}==candidate
assert set(up)<=set(candidate)
assert {k for k in up if up[k]!=candidate[k]}=={'src/drdds/CMakeLists.txt','src/S10_sdk_deploy/CMakeLists.txt'}
assert all('/cmake/' in k for k in candidate.keys()-up.keys())
data={}
end=0
control=read(records/'up81/full/time.json')
for tag in ('up81','wideprev1','widefast1','widefast2','wideprev2','up82'):
    folder=records/tag
    times=[]
    snapshots=[]
    upstream=tag.startswith('up')
    assert (folder/'kp-kd.diff').read_text().splitlines()[2:]==(records/'up81/kp-kd.diff').read_text().splitlines()[2:]
    for phase in ('full','inc'):
        stage=folder/phase
        t=read(stage/'time.json')
        assert t['status']==0 and t['phase']==phase and t['start']>end
        assert t['cmd']==control['cmd'] and t['env']==control['env']
        assert t['existing']==([] if phase=='full' else ['build','install','log'])
        assert t['env']['CCACHE_DISABLE']=='1' and t['env']['CMAKE_BUILD_PARALLEL_LEVEL']=='16'
        assert '-DCMAKE_BUILD_TYPE=Release' in t['cmd'] and '-DBUILD_PLATFORM=arm' in t['cmd']
        assert [float(v) for v in re.findall(r'^RESULT 0 ([0-9.]+)',(folder/(tag+'-'+phase+'.log')).read_text(),re.M)]==[t['wall']]
        end=t['start']+t['wall']
        snap=read(stage/'snapshot.json')
        assert len(snap['obj'])==(219 if upstream else 51)
        assert len(snap['interfaces'])==21
        assert snap['src_delta']==([] if phase=='full' else ['src/S10_sdk_deploy/run_policy/s10_policy_runner.hpp'])
        times.append(t['wall'])
        snapshots.append(snap)
    full,inc=snapshots
    assert full['sha256']!=inc['sha256'] and full['obj'].keys()==inc['obj'].keys()
    delta=[k for k,v in full['obj'].items() if inc['obj'][k]!=v]
    assert delta==inc['changed'] and len(delta)==1 and delta[0].endswith('/main.cpp.o' if upstream else '/gains.cpp.o')
    assert full['pch']==inc['pch']
    for stem in ['drdds','s10_sdk_deploy']:
        a,b=[(folder/phase/(stem+'-ninja.log')).read_bytes() for phase in ['full','inc']]
        assert b.startswith(a)
        if stem==('s10_sdk_deploy' if upstream else 'drdds'):
            jobs=[r.split('\t')[3] for r in b[len(a):].decode().splitlines()]
            assert [f'build/{stem}/'+j for j in jobs if j.endswith('.o')]==delta
            assert any(j.endswith('rl_deploy') for j in jobs)
    for variant in ('default','changed'):
        assert sha(folder/(variant+'.csv'))==sha(records/'up81'/(variant+'.csv'))
    print(tag,'%.6f %.6f'%tuple(times),delta)
    data[tag]=times
for i,phase in enumerate(('full','inc')):
    a,b=[statistics.median(data[prefix+d][i] for d in '12') for prefix in ['up8','widefast']]
    print(phase,'upstream %.6fs, Pure129 %.6fs, %.4f%%'%(a,b,100*b/a))
subprocess.run([sys.executable,'-B','tools/check-policy.py',str(records/'widefast1')],check=True)

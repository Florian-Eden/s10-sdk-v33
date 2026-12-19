"""Run a clean build and a real gain edit in a disposable source copy."""
from pathlib import Path
import difflib,hashlib,json,os,re,shutil,subprocess as sp,sys
root=Path(__file__).resolve().parents[1]
os.chdir(root)
if not __debug__ or sys.argv[1:] not in (['upstream'],['pure129']):
    sys.exit('Use python3 -B tools/measure_pair.py upstream (or pure129) without -O')
kind=sys.argv[1]
if any(Path(k).exists() for k in ['proof','build','install','log']):sys.exit('Use a clean workspace copy')
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def inventory():
    return {str(p):digest(p) for p in Path('src').rglob('*') if p.is_file()}
def objects():
    return {str(p):[p.stat().st_mtime_ns,digest(p)] for p in Path('build').rglob('*.o')}
def check():
    sp.run(['python3','-B','tools/verify_rk3588.py'],check=True)
def build(phase):
    p=Path('proof')/(phase+'.log')
    with p.open('xb') as f:r=sp.run(['bash','tools/build_rk3588.sh'],stdout=f,stderr=sp.STDOUT)
    print(p,flush=True)
    if r.returncode:
        print(p.read_text(errors='replace')[-3500:])
        r.check_returncode()
    vals=re.findall(r'^COLCON WALL SECONDS ([0-9.]+) STATUS 0$',p.read_text(),re.M)
    assert len(vals)==1
    print(phase,vals[0],flush=True)
    return float(vals[0])
def pinned(name):
    return {l[66:]:l[:64] for l in Path('records/'+name+'.sha256').read_text().splitlines()}
assert inventory()==pinned(kind)
src=Path('src/S10_sdk_deploy/run_policy/s10_policy_runner.hpp')
app=Path('install/lib/s10_sdk_deploy/rl_deploy')
out=Path('proof')
out.mkdir()
default=src.read_text()
edited=default
for a,b in [('Vec4f(80, 80, 80, 0.)','Vec4f(81, 82, 83, 0.)'),('Vec4f(2, 2, 2, 0.8)','Vec4f(2.1, 2.2, 2.3, 0.9)')]:
    assert edited.count(a)==1
    edited=edited.replace(a,b)
full=build('full')
before=objects()
base=digest(app)
if kind=='pure129':
    check()
    gain,=[k for k in before if k.endswith('/gains.cpp.o')]
    shutil.copyfile(gain,out/'default.o')
assert inventory()==pinned(kind)
(out/'kp-kd.diff').write_text(''.join(difflib.unified_diff(default.splitlines(True),edited.splitlines(True),str(src),str(src))))
src.write_text(edited)
inc=build('inc')
after=objects()
changed=[k for k in before if before[k]!=after[k]]
assert inventory()=={**pinned(kind),str(src):hashlib.sha256(edited.encode()).hexdigest()}
assert base!=digest(app) and before.keys()==after.keys()
assert len(changed)==1 and changed[0].endswith('/main.cpp.o' if kind=='upstream' else '/gains.cpp.o'),changed
if kind=='pure129':check()
result=dict(case=kind,full=full,inc=inc,default_elf=base,changed_elf=digest(app),changed=changed)
(out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
print(result)

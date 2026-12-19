"""Build two copies per variant on the same ARM64 machine without modifying the checkout."""
import json,os,shutil,statistics,subprocess as sp,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
if not __debug__ or len(sys.argv)!=2:sys.exit('Usage: python3 -B tools/compare.py NEW_OUTPUT_DIRECTORY')
out=Path(sys.argv[1]).resolve()
if out==root or root in out.parents:
    sys.exit('Please use a new directory outside the input folders')
out.mkdir(mode=0o700)
result={'upstream':[],'pure129':[]}
for index,kind in enumerate(('upstream','pure129','pure129','upstream'),1):
    d=out/(str(index)+'-'+kind)
    print('Workspace',d,flush=True)
    for k in ['src','tools','records']:
        shutil.copytree(root/k,d/k,symlinks=True)
    if kind=='upstream':
        for args in (['--check'],[]):
            sp.run(['git','apply','--reverse',*args,root/'build-only.patch'],cwd=d,check=True)
    sp.run([sys.executable,'-B','tools/measure_pair.py',kind],cwd=d,check=True)
    sample=json.loads((d/'proof/result.json').read_text())
    assert sample['case']==kind
    result[kind].append(sample)
for key in ['full','inc']:
    a,b=[statistics.median(v[key] for v in result[tag]) for tag in ['upstream','pure129']]
    print(key,'upstream %.6fs Pure129 %.6fs %.4f%%'%(a,b,b*100/a))
(out/'all.json').write_text(json.dumps(result,indent=2)+'\n')
print('All workspaces preserved under',out)

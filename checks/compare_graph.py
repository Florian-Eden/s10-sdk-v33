#!/usr/bin/env python3
"""Check the observed S10 node behavior against a freshly probed reference."""
import json
import sys
from pathlib import Path

def load(path):
    data=json.loads(Path(path).read_text())
    exe=data.pop('exe')
    assert data['exit']==0 and data['joints']==16 and len(data['services'])==6, (path,exe)
    assert data['stamp_from_clock'] and len(data['event_warning'])==2
    print(path,exe,len(data),'checks')
    return data

original=load(sys.argv[1])
for arg in sys.argv[2:]:
    current=load(arg)
    delta=sorted(k for k in original.keys() | current.keys() if original.get(k)!=current.get(k))
    if delta: raise SystemExit('MISMATCH '+str(delta))
print('PASS')

"""Extract one contiguous block into its own C++ unit, retaining every original expression."""
import hashlib
import os
from pathlib import Path
import re
import sys
import tempfile

SHAPE = 'ac56d79987c8ee74626dae55e31c469ad65dc7f25bc63cae3703dd4515532417'
MATRIX = re.compile(rb'(k[pd]_ = Vec4f\()([^()\r\n]+)(\)\.replicate)')
NUMBER = re.compile(rb'[+-]?(?:0|[1-9][0-9]{0,7})(?:\.[0-9]{0,20}[fF]?)?')
DECL = b'extern "C" void s10_init_gains(types::VecXf& kp_, types::VecXf& kd_)'
CALL = b'        ::s10_init_gains(kp_, kd_);\n'
MARK = b'class S10PolicyRunner : public PolicyRunnerBase {'

def put(path, data):
    if path.is_file() and path.read_bytes() == data:
        return
    fd, tmp = tempfile.mkstemp(dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
        os.replace(tmp, path)
    finally:
        Path(tmp).unlink(missing_ok=True)

def split(data):
    if hashlib.sha256(MATRIX.sub(rb'\1@\3', data)).hexdigest() != SHAPE:
        return data, b'// Standard single-unit compilation.\n'
    rows = list(MATRIX.finditer(data))
    for row in rows:
        values = [t.strip(b' \t') for t in row[2].split(b',')]
        if len(values)!=4 or not all(NUMBER.fullmatch(t) for t in values):
            return data,b'// Standard single-unit compilation.\n'
    begin = data.rindex(b'\n',0,rows[0].start())+1
    end = data.index(b'\n',rows[1].end())+1
    block = data[begin:end]
    view = (data[:begin]+CALL+data[end:]).replace(MARK,DECL+b';\n'+MARK)
    digest = hashlib.sha256(data).hexdigest().encode()
    unit = (b'#include "common_types.h"\nusing namespace types;\n'+DECL+b' {\n'+block+b'}\n'
            b'extern "C" __typeof__(s10_init_gains) s10_source_'+digest+
            b' __attribute__((alias("s10_init_gains")));\n')
    restored = view.replace(DECL+b';\n',b'').replace(CALL,block)
    if restored != data or unit.count(block)!=1:
        raise RuntimeError('Unable to reproduce the original policy source')
    return view,unit

if __name__=='__main__':
    source,folder=map(Path,sys.argv[1:])
    view,unit=split(source.read_bytes())
    put(folder/'gains.cpp',unit)
    put(folder/source.name,view)

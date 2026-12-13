#!/usr/bin/env python3
"""Run fresh paired S10 builds. Only the explicitly selected graph changes."""
import argparse
import difflib
import hashlib
import json
import os
from pathlib import Path
import resource
import shlex
import shutil
import statistics
import subprocess as sp
import time
from datetime import datetime, timezone

import re, struct
if not __debug__:
    raise SystemExit('Use Python without -O so that all checks are active.')
HERE = Path(__file__).resolve().parent
BASE = 'aebe93a7db39ecfec01af40ba269b8456b733d94'
PATCH = HERE / 'candidate.patch'
SDK = Path('src/S10_sdk_deploy')
EXE = Path('install/lib/s10_sdk_deploy/rl_deploy')
EDITS = {
    'base': ('s10_policy_runner.hpp', [('Vec4f(80, 80, 80, 0.)', 'Vec4f(81, 82, 83, 0.)'),
                                      ('Vec4f(2, 2, 2, 0.8)', 'Vec4f(2.1, 2.2, 2.3, 0.9)')]),
}

def require(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + '\n')


def cmd(*args, cwd=HERE):
    return sp.check_output(args, cwd=cwd, text=True).strip()


def checkout(w, fast):
    w.mkdir()
    # git archive does not include .git, ignored output or untracked files.
    with sp.Popen(['git', 'archive', BASE, SDK, 'src/drdds'], cwd=UPSTREAM, stdout=sp.PIPE) as git:
        sp.run(['tar', '-xf', '-'], cwd=w, stdin=git.stdout, check=True)
        require(git.wait() == 0, 'git archive')
    if fast:
        for extra in (['--check'], []):
            sp.run(['git', 'apply', '--whitespace=error', *extra, PATCH], cwd=w, check=True)
    require(sorted(p.name for p in w.iterdir()) == ['src'], 'workspace is not clean')


def hashes(path):
    return {str(p.relative_to(path)): sha(p) for p in sorted(path.rglob('*')) if p.is_file()}


BEFORE='S10_KP(80, 80, 80, 0.f)\nS10_KD(2, 2, 2, 0.8f)\n'
AFTER='S10_KP(81, 82, 83, 0.f)\nS10_KD(2.1f, 2.2f, 2.3f, 0.9f)\n'
def section_offsets(table):
    offsets={}
    for line in table.splitlines():
        m=re.search(r'\]\s+\.s10_(kp|kd)\s+PROGBITS\s+\w+\s+([a-f0-9]+)\s+0*10\s+00\s+A\s+0\s+0\s+\d+$',line)
        if m:
            assert m[1] not in offsets
            offsets[m[1]]=int(m[2],16)
    assert set(offsets)=={'kp','kd'} and abs(offsets['kp']-offsets['kd'])>=16
    return offsets

def build(w, out, variant, phase):
    out.mkdir()
    launcher=Path(__file__).with_name('colcon_s10.sh').resolve()
    a=[str(launcher)]
    require(not any(k in os.environ for k in ('COLCON_EXTENSION_BLOCKLIST','CFLAGS','CXXFLAGS')),'clean CLI')
    before = {p.parent.name: p.read_text().splitlines() for p in w.glob('build/*/.ninja_log')}
    require(bool(before) == (phase == 'inc'), 'build directory lifecycle')
    metadata = {'cwd': str(w), 'command': shlex.join(a), 'variant': variant, 'phase': phase,
                'start_utc': datetime.now(timezone.utc).isoformat(), 'load': os.getloadavg(),
                'preexisting': sorted(p.name for p in w.iterdir())}
    with (out / 'colcon.log').open('wb') as log:
        prev = resource.getrusage(resource.RUSAGE_CHILDREN)
        start = time.perf_counter_ns()
        ret = sp.run(a, cwd=w, stdout=log, stderr=sp.STDOUT)
        elapsed = time.perf_counter_ns() - start
        now = resource.getrusage(resource.RUSAGE_CHILDREN)
    metadata.update(wall_ns=elapsed, status=ret.returncode, user_s=now.ru_utime-prev.ru_utime,
                    sys_s=now.ru_stime-prev.ru_stime)
    write(out / 'time.json', metadata)
    print(w.name, phase, f'{elapsed/1e9:.6f}', ret.returncode, flush=True)
    ret.check_returncode()
    import ast
    line=(w/'log/latest_build/logger_all.log').read_text().splitlines()[0]
    child=ast.literal_eval(line.split('Command line arguments: ',1)[1])
    (out/'argv.log').write_text(line+'\n')
    require(child[0]==shutil.which('colcon') and child[1:4]==['--log-base',str(w/'log'),'build'],'real colcon argv')
    metadata.update(launcher_sha256=sha(launcher),child=child)
    write(out/'time.json',metadata)
    changed = []
    for log in sorted(w.glob('build/*/.ninja_log')):
        pkg = log.parent.name
        lines = log.read_text().splitlines()
        old = before.get(pkg, [lines[0]])
        require(lines[:len(old)] == old, 'unexpected ninja recompact')
        for line in lines[len(old):]:
            b, e, _, name, _ = line.split('\t')
            changed.append(f'{pkg}\t{b}\t{e}\t{name}')
        shutil.copy(log, out / (pkg + '.ninja_log'))
        shutil.copy(w / 'log/latest_build' / pkg / 'streams.log', out / (pkg + '.streams.log'))
        if phase == 'full':
            for f in ['compile_commands.json', 'CMakeCache.txt', 'build.ninja']:
                shutil.copy(log.parent / f, out / (pkg + '.' + f))
            (out / (pkg + '.commands')).write_text(cmd('ninja', '-t', 'commands', cwd=log.parent) + '\n')
    (out / 'executed.tsv').write_text('package\tstart_ms\tend_ms\toutput\n' + '\n'.join(changed) + '\n')
    objects = [line.split('\t')[-1] for line in changed if line.endswith('.o')]
    (out / 'objects.txt').write_text('\n'.join(objects) + '\n')
    if phase == 'inc':
        if variant=='base':
            require(len(objects)==1 and Path(objects[0]).name=='main.cpp.o','upstream edit')
        else:
            require(variant=='v33' and not objects,'pack gains only')
            outputs=[x.split('\t')[-1] for x in changed]
            require('kp.bin' not in outputs and 'kd.bin' not in outputs and 's10_link' not in outputs,'both arrays')
        require(any(x.endswith('\trl_deploy') for x in changed),'new executable')
    files = hashes(w / 'install')
    write(out / 'install.json', files)
    write(out / 'object_hashes.json', {str(p.relative_to(w)): [p.stat().st_mtime_ns, sha(p)]
                                     for p in sorted(w.glob('build/**/*.o'))})
    return elapsed / 1e9, files

def run(work,out,arm):
    out.mkdir()
    checkout(work,arm!='base')
    require([f.name for f in work.iterdir()]==['src'],'clean')
    initial=hashes(work/'src')
    write(out/'sources.json',initial)
    path=SDK/'run_policy'/('s10_policy_runner.hpp' if arm=='base' else 's10_gains.def')
    src=work/path
    old=new=src.read_text()
    if arm=='base':
        for a,b in EDITS['base'][1]:
            require(new.count(a)==1,a)
            new=new.replace(a,b)
    else:
        require(old==BEFORE,'gains')
        new=AFTER
    require(arm in ('base','v33'),'same two-package CLI')
    full,a=build(work,out/'full',arm,'full')
    if arm=='v33':
        program=work/EXE
        image=bytearray(program.read_bytes())
        table=sp.check_output(['readelf','-SW',program],text=True)
        (out/'sections.txt').write_text(table)
        offsets=section_offsets(table)
        for key,numbers in [('kp',[80,80,80,0]),('kd',[2,2,2,.8])]:
            index=offsets[key]
            assert image[index:index+16]==struct.pack('<4f',*numbers)
    if out.name.startswith(SIM_PAIR):
        (out/'default').mkdir()
        shutil.copy2(work/EXE,out/'default/rl_deploy')
    time.sleep(1.05)
    src.write_text(new)
    inc,b=build(work,out/'inc',arm,'inc')
    if arm=='v33':
        for key,numbers in [('kp',[81,82,83,0]),('kd',[2.1,2.2,2.3,.9])]:
            struct.pack_into('<4f',image,offsets[key],*numbers)
        assert image==program.read_bytes()
        write(out/'section_check.json',dict(offsets=offsets,initial=a[str(EXE.relative_to('install'))],verified=sha(program)))
    (out/'gains.diff').write_text(''.join(difflib.unified_diff(old.splitlines(True),new.splitlines(True),'a/'+str(path),'b/'+str(path))))
    final=hashes(work/'src')
    write(out/'sources_after.json',final)
    require({k for k in set(initial)|set(final) if initial.get(k)!=final.get(k)}=={str(path.relative_to('src'))},'source diff')
    require(a.keys()==b.keys() and a[str(EXE.relative_to('install'))]!=b[str(EXE.relative_to('install'))],'installed executable')
    return dict(full=full,inc=inc)
def main():
    global UPSTREAM, SIM_PAIR
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('upstream', type=Path, help='Local Git clone containing the pinned upstream commit')
    ap.add_argument('output', type=Path, help='New directory outside the checkout')
    ap.add_argument('--pairs', type=int, choices=range(1, 5), default=4)
    ap.add_argument('--jobs', type=int, default=48)
    ap.add_argument('--simulate', action='store_true', help='Run isolated checks after timing')
    args = ap.parse_args()
    UPSTREAM = args.upstream.resolve(strict=True)
    dest = args.output.resolve()
    require(args.jobs > 0 and not dest.exists(), 'use a positive job count and a new output directory')
    require(not dest.is_relative_to(UPSTREAM), 'choose a separate output directory')
    require(cmd('git','rev-parse',BASE+'^{commit}',cwd=UPSTREAM)==BASE,'missing pinned upstream')
    require(sha(PATCH)=='32b3563c09b0fe1efe7160f6e16769ac7f3c5639ce90be960a6998c6186b3204','patch mismatch')
    require(sha(HERE/'colcon_s10.sh')=='92f5624d764ae1641f3d0ec2549f2497c2d40396ecda26ead4482e5c5c2ccb80','launcher mismatch')
    require(os.getenv('ROS_DISTRO') == 'humble', 'source ROS 2 Humble before running')
    require(not any(k in os.environ for k in ('CFLAGS','CXXFLAGS','LDFLAGS','COLCON_DEFAULTS_FILE',
            'CMAKE_CXX_COMPILER_LAUNCHER','CMAKE_C_COMPILER_LAUNCHER','COLCON_EXTENSION_BLOCKLIST')),
            'run from a clean shell without flag, compiler launcher or colcon overrides')
    os.environ.update(CMAKE_BUILD_PARALLEL_LEVEL=str(args.jobs),MAKEFLAGS='-j'+str(args.jobs),
                      CC='/usr/bin/gcc',CXX='/usr/bin/g++',CMAKE_GENERATOR='Ninja',
                      CCACHE_DISABLE='1',GIT_CEILING_DIRECTORIES=str(dest),
                      PYTHONDONTWRITEBYTECODE='1',GIT_TERMINAL_PROMPT='0')
    SIM_PAIR = '%02d-' % min(3,args.pairs)
    proof = dest/'proof'
    proof.mkdir(parents=True)
    write(proof/'environment.json',dict(base=BASE,patch_sha256=sha(PATCH),jobs=args.jobs,
          tools={name:cmd(name,'--version').splitlines()[0] for name in ('gcc','g++','ld','cmake','ninja','python3','git')},
          ros=os.getenv('ROS_DISTRO'),platform=cmd('uname','-srm')))
    rows=[]
    for i in range(args.pairs):
        order=['base','v33'][::(-1 if i%2 else 1)]
        row={'round':i+1,'order':order}
        for arm in order:
            key='%02d-%s'%(i+1,arm)
            row[arm]=run(dest/key,proof/key,arm)
        rows.append(row)
        write(proof/'summary.json',dict(runs=rows))
    for step in ('full','inc'):
        ref,opt=[statistics.median(row[arm][step] for row in rows) for arm in ('base','v33')]
        print(f'{step} median seconds: upstream {ref:.6f}, v33 {opt:.6f}, ratio {opt/ref:.4%}', flush=True)
    if args.simulate:
        sp.run(['bash',HERE/'checks/simulate.sh',dest,SIM_PAIR],check=True)
    print('Logs and results:',proof)

if __name__=='__main__':
    main()

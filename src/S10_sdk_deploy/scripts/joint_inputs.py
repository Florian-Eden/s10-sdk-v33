"""Expose the child graph's real files and compiler dependencies to the enclosing Ninja."""
import os
import re
import sys

program, tree, name = sys.argv[1:]
def queries():
    # The two read-only Ninja queries can run concurrently after s10_ready.
    # Anonymous output files avoid large pipes blocking each other. Always
    # join all children, even if the second spawn or either query fails.
    slots = int(os.environ.get('CMAKE_BUILD_PARALLEL_LEVEL') or '1')
    with os.fdopen(os.memfd_create('graph'), 'r') as graph, os.fdopen(os.memfd_create('deps'), 'r') as deps:
        jobs=[]
        try:
            for data, args in ((graph, ['graph','s10_ready','build.ninja']), (deps, ['deps'])):
                pid=os.posix_spawn(program, [program,'-C',tree,'-t',*args], os.environ,
                                   file_actions=[(os.POSIX_SPAWN_DUP2, data.fileno(), 1)])
                jobs.append(pid)
                if slots < 3 and os.waitpid(jobs.pop(), 0)[1]:
                    raise ValueError('failed child query')
        finally:
            statuses=[os.waitpid(pid, 0)[1] for pid in jobs]
        if any(statuses):
            raise ValueError('failed parallel child query')
        graph.seek(0)
        deps.seek(0)
        return graph.read(),deps.read()

valid_path = re.compile(r'[a-zA-Z0-9_./+-]+')
def absolute(path):
    if not valid_path.fullmatch(path):
        raise ValueError('unsupported path')
    if path.startswith('/') and '/.' not in path and '//' not in path and not path.endswith('/'):
        return path
    return os.path.normpath(os.path.join(tree, path))

def dependencies():
    # Read the declared child edges including CMake's own regeneration
    # inputs. Never trust guessed headers or only a list of local sources.
    graph,deps=queries()
    if not graph.startswith('digraph ninja {') or not graph.strip().endswith('}'):
        raise ValueError('unknown graph format')
    files={absolute(p) for p in ('.ninja_deps','.ninja_log','build.ninja','CMakeFiles/rules.ninja')}
    for line in graph.splitlines():
        if ' -> ' in line or not line.startswith('"'):
            continue
        m=re.fullmatch(r'"0x[0-9a-fA-F]+" \[label="([^"]+)"(, shape=ellipse)?\]',line)
        if not m:
            raise ValueError('unknown graph node')
        p,rule=m.groups()
        if rule or p.startswith('cmake_object_order_depends_target_') or p in (
                's10_ready','s10/s10_ready','s10/CMakeFiles/s10_ready','s10/s10_core','s10/s10_transport'):
            continue
        files.add(absolute(p))
    objects={f for f in files if f.endswith('.o')}
    if not objects or not {absolute('s10/objects.rsp'),absolute('s10/ready.stamp'),
            absolute('s10/s10_gain_data'),absolute('CMakeCache.txt')} <= files:
        raise ValueError('incomplete object graph')
    found=set()
    headers=set()
    for block in deps.rstrip('\n').split('\n\n'):
        header,*paths=block.split('\n    ')
        target,sep,meta=header.partition(': #deps ')
        if not sep:
            raise ValueError('unknown dependency record')
        target=absolute(target)
        if target not in objects:
            continue
        if not meta.endswith('(VALID)') or meta.split(',')[0]!=str(len(paths)) or not paths:
            raise ValueError('stale dependencies')
        found.add(target)
        headers.update(paths)
    files.update(absolute(p) for p in headers)
    if objects!=found or any(not os.path.exists(p) for p in files):
        raise ValueError('missing input')
    # Already explicit outputs of this edge. Do not introduce a cycle.
    return files-{absolute('s10/ready.stamp'),absolute('s10/s10_gain_data')}

try:
    paths=dependencies()
except (OSError, ValueError, AttributeError, NotImplementedError) as error:
    print('Fallback to checking the child build on every invocation:', error)
    paths={'s10.always_check_child'}
with open(name+'.d','w') as out:
    print(name+':', *sorted(paths), file=out)
with open(name,'w') as out:
    print(len(paths),file=out)

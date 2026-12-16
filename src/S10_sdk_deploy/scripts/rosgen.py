"""Humble: generate the drdds interface tree once, using the installed ROSIDL templates."""
import os
import sys
import time
from pathlib import Path
import json

if sys.flags.no_site:
    # Include Ubuntu's packaged Empy and Lark if they aren't in PYTHONPATH.
    sys.path.append('/usr/lib/python3/dist-packages')

start = time.perf_counter()
def mark(label):
    if os.environ.get('TIMINGS'):
        print('rosgen', label, round(time.perf_counter()-start, 4), flush=True)

# Within this invocation only, parse each installed template just once.
# Empy still renders every interface with its own variables and interpreter.
from functools import lru_cache
import em

@lru_cache(None)
def tokens(prefix, data):
    return tuple(iter(em.Scanner(prefix, data).one, None))

class TemplateEngine(em.Interpreter):
    def parse(self, scanner, locals=None):
        try:
            program = tokens(self.prefix, scanner.rest())
        except em.TransientParseError:
            return super().parse(scanner, locals)
        scanner.advance(len(scanner))
        for token in program:
            token.run(self, locals)

@lru_cache(None)
def code(text, mode):
    return compile(text.lstrip(' \t') if mode == 'eval' else text, '<emp>', mode)

em.Interpreter = TemplateEngine
em.eval = lambda text, g, l=None: eval(code(text, 'eval'), g, l)
em._exec = lambda text, g, l=None: exec(code(text, 'exec'), g, l)


if __name__ == '__main__' and sys.argv[1:2] == ['--adapt']:
    # Keep the installed adapter, arguments, diagnostics and all IDL templates.
    # No language generator or IDL parser is needed for this conversion.
    from rosidl_adapter.main import main
    sys.exit(main(sys.argv[2:]))

from rosidl_adapter.msg import MSG_TYPE_TO_IDL, get_include_file
from rosidl_adapter.parser import parse_message_string, parse_service_string
from rosidl_adapter.resource import expand_template
from rosidl_parser import definition as d
mark('imports')

def annotate(node, spec):
    text = spec.annotations.get('comment')
    if text:
        node.annotations.append(d.Annotation('verbatim', dict(language='comment', text='\n'.join(text))))
    if 'unit' in spec.annotations:
        node.annotations.append(d.Annotation('unit', dict(value=spec.annotations['unit'])))


def structure(spec, kind):
    if not spec.fields or spec.constants:
        raise ValueError('use standard rosidl for empty messages or constants')
    node = d.Structure(d.NamespacedType(['drdds', kind], spec.msg_name))
    annotate(node, spec)
    for field in spec.fields:
        t = field.type
        if field.default_value is not None or t.is_upper_bound or t.string_upper_bound:
            raise ValueError('use standard rosidl for defaults and bounded sequences')
        if not t.is_primitive_type():
            value = d.NamespacedType([t.pkg_name, 'msg'], t.type)
        elif t.type == 'string':
            value = d.UnboundedString()
        else:
            value = d.BasicType(MSG_TYPE_TO_IDL[t.type])
        if t.is_array:
            value = d.Array(value, t.array_size) if t.array_size else d.UnboundedSequence(value)
        member = d.Member(value, field.name)
        annotate(member, field)
        node.members.append(member)
    return d.Message(node)


def adapt(src, rel, out, write_idl, deferred=None):
    kind = rel.suffix[1:]
    parse = parse_message_string if kind == 'msg' else parse_service_string
    data = parse('drdds', rel.stem, (src / rel).read_text())
    idl = out / rel.with_suffix('.idl')
    def emit():
        expand_template(kind + '.idl.em', dict(pkg_name='drdds', relative_input_file=str(rel), **{kind:data}),
                    idl, encoding='iso-8859-1')
    if write_idl:
        emit()
    elif deferred is not None:
        deferred.append(emit)
    if kind == 'msg':
        content = structure(data, kind)
        fields = data.fields
    else:
        content = d.Service(d.NamespacedType(['drdds','srv'],rel.stem),
                            structure(data.request, kind), structure(data.response, kind))
        fields = data.request.fields + data.response.fields
    includes = {get_include_file(f.type) for f in fields}
    tree = d.IdlContent()
    tree.elements.extend(d.Include(f) for f in sorted(includes - {None}))
    tree.elements.append(content)
    return idl, tree


def parallel(tasks, jobs):
    running = set()
    fail = False
    def finish():
        pid, status = os.wait()
        running.remove(pid)
        return status != 0
    for task in tasks:
        if len(running) >= jobs and finish():
            fail = True
            break
        pid = os.fork()
        if not pid:
            try:
                task()
            except BaseException:
                import traceback
                traceback.print_exc()
                os._exit(1)
            os._exit(0)
        running.add(pid)
    while running:
        fail |= finish()
    if fail:
        raise RuntimeError('interface generation failed')


def generate(src, build, ros, jobs, group, shared=None):
    native = group == 'native'
    def early(pkg):
        return pkg.endswith('_cpp') or pkg in ('generator_c','typesupport_fastrtps_c')
    idldir = build / 'rosidl_adapter/drdds'
    if shared is None:
        files = sorted(src.glob('msg/*.msg')) + sorted(src.glob('srv/*.srv'))
        schemas = dict(adapt(src, file.relative_to(src), idldir, not native) for file in files)
    else:
        files, schemas, outputs = shared
        if not native:
            for emit in outputs:
                emit()
    if not native:
        (idldir.parent / 'ready').touch()
    def parse(locator):
        return d.IdlFile(locator, schemas[locator.get_absolute_path()])
    for path in ros.glob('share/rosidl_*/resource/*__visibility_control.h*.in'):
        if early(path.parent.parent.name.removeprefix('rosidl_')) != native:
            continue
        dst = build / path.parent.parent.name / 'drdds/msg' / path.stem
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_text(path.read_text().replace('@PROJECT_NAME@', 'drdds')
                       .replace('@PROJECT_NAME_UPPER@', 'DRDDS'))
    if not native:
        pkg_init = build / 'rosidl_generator_py/drdds/__init__.py'
        pkg_init.parent.mkdir(parents=True, exist_ok=True)
        pkg_init.write_text('')
    mark('idl')
    # These three Humble consumers import parse_idl_file by name. Resolve
    # the IDLs from the trees just constructed from the .msg/.srv sources,
    # without loading an unused second grammar. Limit the injection to
    # these imports in the private generator process.
    from types import ModuleType
    key = 'rosidl_parser.parser'
    resolver = ModuleType(key)
    resolver.parse_idl_file = parse
    sys.modules.setdefault(key, resolver)
    try:
        import rosidl_cmake
        import rosidl_generator_rs
        from rosidl_generator_py import generate_py_impl
    finally:
        if sys.modules.get(key) is resolver:
            del sys.modules[key]
    for consumer in (rosidl_cmake, rosidl_generator_rs, generate_py_impl):
        consumer.parse_idl_file = parse
    from rosidl_generator_rs import generate_rs
    from rosidl_generator_cpp import generate_cpp
    from rosidl_generator_c import generate_c
    from rosidl_typesupport_cpp import generate_cpp as ts_cpp
    from rosidl_typesupport_c import generate_c as ts_c
    from rosidl_typesupport_fastrtps_cpp import generate_cpp as rtps_cpp
    from rosidl_typesupport_fastrtps_c import generate_typesupport_fastrtps_c as rtps_c
    from rosidl_typesupport_introspection_cpp import generate_cpp as intro_cpp
    from rosidl_typesupport_introspection_c import generate_c as intro_c
    backends = ['rosidl_typesupport_fastrtps_', 'rosidl_typesupport_introspection_']
    impl = [b+'c' for b in backends]+['rosidl_typesupport_c']
    inputs = [str(idldir)+':'+str(f.relative_to(idldir)) for f in schemas]
    deps = [name+':'+str(p) for name in ['builtin_interfaces','geometry_msgs','sensor_msgs','std_msgs']
            for p in (ros/'share'/name).glob('**/*.idl')]
    from xml.etree import ElementTree
    version = ElementTree.parse(src/'package.xml').findtext('version')
    # The native branch reads the package sources and builds its own in-memory
    # IDL tree. Only the other branch writes physical IDLs for installation.
    dependencies = files if native else schemas
    def args(pkg, name, subset):
        fp = build / (name+'.json')
        fp.write_text(json.dumps(dict(
            package_name='drdds', package_version=version, template_dir=str(ros/'share'/pkg/'resource'),
            output_dir=str(build/pkg/'drdds'), idl_tuples=subset,
            ros_interface_dependencies=deps, target_dependencies=[str(f) for f in dependencies])))
        return str(fp)
    tasks = []
    def add(pkg, fn, *extra, split=1):
        if early(pkg) != native:
            return
        pkg = 'rosidl_'+pkg
        for i in range(split):
            label = pkg+'_'+str(i)
            fp = args(pkg,label,inputs[i::split])
            def run(fn=fn, fp=fp, label=label):
                fn(fp, *extra)
                mark(label)
            tasks.append(run)
    add('generator_cpp',generate_cpp,split=3)
    add('generator_c',generate_c,split=2)
    add('typesupport_fastrtps_cpp',rtps_cpp,split=2)
    add('typesupport_fastrtps_c',rtps_c,split=2)
    add('typesupport_introspection_cpp',intro_cpp)
    add('typesupport_introspection_c',intro_c,split=2)
    add('typesupport_cpp',ts_cpp,[b+'cpp' for b in backends])
    add('typesupport_c',ts_c,impl[:2])
    def generate_python(all_args, typesupport):
        render = generate_py_impl.generate_files
        def batches(path, mapping):
            def one(i):
                subset = args('rosidl_generator_py', 'py_group_'+str(i), inputs[i::3])
                render(subset, mapping)
            parallel([lambda j=i: one(j) for i in range(3)], 3)
            return sorted(str(f) for f in (build/'rosidl_generator_py/drdds').glob('*/*')
                          if f.suffix in ('.py', '.c') and f.name != '__init__.py')
        if jobs >= 5:
            generate_py_impl.generate_files = batches
        generate_py_impl.generate_py(all_args, typesupport)
    add('generator_py',generate_python,impl)
    if not native:
        tasks.insert(0, tasks.pop())
    add('generator_rs',generate_rs,';'.join(impl))
    mark('args')
    # The Python task may fork three inner workers.
    parallel(tasks, jobs if native or jobs < 5 else jobs-2)
    mark('done')


if __name__ == '__main__':
    paths = [Path(p).resolve() for p in sys.argv[1:4]]
    if sys.argv[5] == 'both':
        # Parse all source interfaces once. The two groups inherit the
        # in-memory types from this invocation. Only the second group
        # renders the physical IDLs. Never share mutable state on disk.
        src, build, ros = paths
        files = sorted(src.glob('msg/*.msg')) + sorted(src.glob('srv/*.srv'))
        outputs = []
        idls = build / 'rosidl_adapter/drdds'
        schemas = dict(adapt(src, file.relative_to(src), idls, False, outputs) for file in files)
        def run(group, jobs, fd):
            generate(*paths, int(jobs), group, (files, schemas, outputs))
            os.write(int(fd), b'done\n')
        parallel([lambda: run('native', sys.argv[4], sys.argv[6]),
                  lambda: run('other', sys.argv[7], sys.argv[8])], 2)
    else:
        generate(*paths, int(sys.argv[4]), sys.argv[5])

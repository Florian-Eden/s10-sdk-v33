"""Standalone build graph for a Linux Humble workspace (merged install)."""
import os
import sys

jobs = int(sys.argv[1])
if os.getenv('ROS_DISTRO') != 'humble' or sys.version_info[:2] != (3, 10):
    raise SystemExit('Source the ROS 2 Humble setup for Ubuntu 22.04 first')
workers = min(16, max(2, jobs - 32))
later = max(1, workers//3)
ros_dir = next(d for d in os.environ['AMENT_PREFIX_PATH'].split(':')
               if os.path.isdir(os.path.join(d, 'share/rosidl_generator_c')))
# On the first build only, start the critical native generator while
# constructing the graph. Its Ninja rule consumes a private completion
# pipe. EOF without the success token fails the rule. No pre-build cache.
os.environ.pop('S10_NATIVE_PIPE', None)
os.environ.pop('S10_OTHER_PIPE', None)
worker = None
pipes = ()
if jobs >= 8 and sys.argv[2:] == ['--build'] and not os.path.exists('build/s10_sdk_deploy'):
    rx, tx = os.pipe()
    other_rx, other_tx = os.pipe()
    worker = os.fork()
    if worker == 0:
        os.close(rx)
        os.close(other_rx)
        os.set_inheritable(other_tx, True)
        os.set_inheritable(tx, True)
        os.execv(sys.executable,[sys.executable,'-S','src/S10_sdk_deploy/scripts/rosgen.py',
                 'src/drdds','build/s10_sdk_deploy/generated',ros_dir,str(workers-later),'both',str(tx),str(later),str(other_tx)])
    os.close(tx)
    os.environ['S10_NATIVE_PIPE'] = str(rx)
    os.close(other_tx)
    os.environ['S10_OTHER_PIPE'] = str(other_rx)
    pipes = (rx, other_rx)
    import atexit
    atexit.register(os.waitpid, worker, 0)

import json
from pathlib import Path
import re
import shlex
import sysconfig
ros = Path(ros_dir)
sdk = Path('src/S10_sdk_deploy')
scripts = sdk / 'scripts'
interfaces = Path('src/drdds')
b = Path('build/s10_sdk_deploy')
gen = b / 'generated'
meta = b / 'ament'
lib = meta / 'drdds'
install = Path('install').absolute()
py_base = Path(sysconfig.get_path('purelib', vars={'base':str(install)}))
py_rel = py_base.relative_to(install)
py_soabi = sysconfig.get_config_var('SOABI')
py_version = '.'.join(map(str,sys.version_info[:3]))
for p in (ros, Path.cwd()):
    if shlex.quote(str(p)) != str(p):
        raise SystemExit("Use workspace and ROS paths without shell metacharacters")
flags = os.getenv('CXXFLAGS', '')
cflags = os.getenv('CFLAGS', '')
cc, cxx = os.environ.get('CC', 'gcc'), os.environ.get('CXX', 'g++')
lines = [f'builddir = {b}', f'cc = {cc}', f'cxx = {cxx}', f'ros = {ros}']
write = lines.append
commands = []
# Retain the actual edges of this build, including all of the generated
# language bindings. Only the gain transaction itself runs unconditionally.
workspace_files = set()
def rule(name, command, attrs=''):
    write(f'rule {name}\n  command = {command}\n{attrs}')

def edge(out, rule, inputs=(), implicit=(), **kw):
    if rule not in ('phony', 'gains'):
        workspace_files.update(map(str, (out, *inputs, *implicit)))
    dep = ' | ' + ' '.join(map(str, implicit)) if implicit else ''
    if rule == 'cc' and out.name == 'console.cpp.o':
        # Console output can wait for the second generator. Order-only
        # to leave early slots for the longer C++ typesupport sources.
        dep += ' || ' + str(generated)
    write(f'build {out}: {rule} ' + ' '.join(map(str, inputs)) + dep)
    for key, value in kw.items():
        write(f'  {key} = {value}')
    return out

def consistent(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text() != text:
        path.write_text(text)

manifest = b / 's10.ninja'
rule('reconfigure', f'python3 {scripts}/graph.py {jobs}', '  generator = 1')
schema = sorted(interfaces.glob('msg/*.msg')) + sorted(interfaces.glob('srv/*.srv'))
edge(manifest, 'reconfigure', [scripts / 'graph.py', interfaces / 'msg', interfaces / 'srv',
                               sdk / 'state_machine/quadruped_wheel', sdk / 'interface/s10', sdk / 'interface/s10/rcl'])
pkgfiles = [d/n for d in (sdk, interfaces) for n in ['CMakeLists.txt', 'package.xml']]
rule('package', 'python3 $ros/share/ament_cmake_core/cmake/core/package_xml_2_cmake.py '
     '$in $out.tmp && mv $out.tmp $out')
pkg_metadata = [edge(gen/(name+'.cmake'), 'package', [directory/'package.xml'],
                [ros/'share/ament_cmake_core/cmake/core/package_xml_2_cmake.py'])
                for directory, name in [(sdk, 's10_sdk_deploy'),(interfaces, 'drdds')]]
probe = b/'probe'
consistent(probe/'CMakeLists.txt', 'cmake_minimum_required(VERSION 3.10)\nproject(compiler LANGUAGES C)\n')
rule('probe', f'cmake -G Ninja -S {probe} -B {probe}/out && touch $out')
detected = edge(b/'c.stamp','probe',[probe/'CMakeLists.txt'])
rule('configure', f'cmake -DS10_C_PROBE={probe.absolute()}/out -G Ninja -S {sdk} -B {meta} -DCMAKE_INSTALL_PREFIX={install} '
     '-DCMAKE_INCLUDE_PATH=/usr/lib/python3/dist-packages/numpy/core/include '
     f'-DPYTHON_SOABI={py_soabi} '
     f'-DS10_PYTHON={sys.executable} -DS10_PY_VERSION={py_version} -DPYTHON_INSTALL_DIR={py_rel} '
     f'-DS10_BUILD_DRDDS=ON -DS10_PIPELINE={gen.absolute()} -DBUILD_PLATFORM=x86 && touch $out')
configured = edge(b / 'configured', 'configure', [*pkgfiles, *schema, scripts / 'rosgen.py', scripts / 'cmake/FindPython3.cmake', scripts / 'cmake/FindPythonInterp.cmake'])
# Independent ROSIDL branches release C++ consumers as soon as all their
# bindings are available. Python and Rust never block an SDK compile.
def generate(group, count):
    action = f'python3 -S {scripts}/rosgen.py {interfaces} {gen} $ros {count} {group}'
    fd = '$$S10_'+group.upper()+'_PIPE'
    action = (f'if [ -n "{fd}" ]; then '
              f'read result < /dev/fd/{fd} && [ "$$result" = done ]; '
              'else ' + action + '; fi')
    rule('generate_'+group, action+' && touch $out')
    return edge(b / (group+'.stamp'), 'generate_'+group,
                [*schema, interfaces / 'package.xml', scripts / 'rosgen.py'])
native = generate('native', workers-later)
generated = generate('other', later)
pydir = 'rosidl_generator_py/drdds'
rule('cc', '$compiler $flags -MD -MF $out.d -o $out -c $in', '  depfile = $out.d\n  deps = gcc')
rule('static', 'ar crs $out.tmp $in && mv $out.tmp $out')
rule('link', '$compiler $flags $in -o $out.tmp $libs && mv $out.tmp $out')
def compile(src, opts, obj, deps=()):
    compiler = cc if src.suffix == '.c' else cxx
    opts = (cflags if src.suffix == '.c' else flags) + ' ' + opts
    commands.append(dict(directory=str(Path.cwd()), file=str(src.absolute()), output=str(obj),
                         command=f'{compiler} {opts} -o {obj} -c {src.absolute()}'))
    return edge(obj, 'cc', [src.absolute()], deps, compiler=compiler, flags=opts)

dependencies = ('rclcpp std_msgs ament_index_cpp libstatistics_collector builtin_interfaces rosidl_runtime_c '
                'rcutils rosidl_typesupport_interface fastcdr rosidl_runtime_cpp rosidl_typesupport_fastrtps_cpp '
                'rmw rosidl_typesupport_fastrtps_c rosidl_typesupport_introspection_c '
                'rosidl_typesupport_introspection_cpp rcl rcl_interfaces rcl_logging_interface rcl_yaml_param_parser '
                'libyaml_vendor tracetools rcpputils statistics_msgs rosgraph_msgs rosidl_typesupport_cpp '
                'rosidl_typesupport_c geometry_msgs sensor_msgs')
includes = ' '.join(f'-idirafter {ros}/include/{p}' for p in dependencies.split())
prefixes = ['generator_c', 'generator_cpp', 'generator_py', 'typesupport_c', 'typesupport_cpp',
            'typesupport_fastrtps_c', 'typesupport_fastrtps_cpp', 'typesupport_introspection_c',
            'typesupport_introspection_cpp']
generated_inc = ' '.join(f'-iquote {gen}/rosidl_{kind}' for kind in prefixes)
app_inc = ' '.join(f'-iquote {sdk}/{d}' for d in (
    'include/types include/utils interface interface/robot interface/user_command interface/network '
    'state_machine run_policy third_party/eigen third_party/gamepad/include '
    'third_party/onnxruntime/x86/include').split())
app_opts = '-O3 -DNDEBUG -w -fPIC -std=gnu++17 ' + app_inc
state = sdk/'state_machine'
sources = [sdk/'main.cpp', *sorted(state.rglob('*.cpp')), sdk/'interface/s10/gamepad_json.cpp',
           *sorted((sdk/'interface/s10/rcl').glob('*.cpp')),
           sdk/'run_policy/s10_gains.cpp']
app_obj = []
# Compile related small implementation files together where flags and
# dependencies are identical. Retain a direct source list for colcon.
qw = state/'quadruped_wheel'
rcl = sdk/'interface/s10/rcl'
for inputs in (
        [qw/'policy_action.cpp', sdk/'run_policy/s10_gains.cpp'],
        [qw/'keyboard.cpp', qw/'joint_damping.cpp'],
        [qw/'rl_worker.cpp', qw/'gamepad_input.cpp'],
        [qw/'subscribe_imu.cpp',qw/'subscribe_battery.cpp',qw/'subscribe_joints.cpp'],
        [qw/'subscribe_steer.cpp',qw/'joint_commands.cpp'],
        [rcl/'publisher.cpp',rcl/'bindings.cpp'],
        [rcl/'subscription.cpp',rcl/'node.cpp'],
        [qw/'dds_hardware.cpp',qw/'s10_hardware.cpp'],
        [qw/'udp_server.cpp',qw/'udp_receive.cpp'],
        [qw/'idle.cpp', state/'parameters/s10_control_parameters.cpp'],
        [rcl/'services.cpp', rcl/'events.cpp', rcl/'ros.cpp', rcl/'parameters.cpp']):
    for file in inputs:
        sources.remove(file)
    path = b/'unity'/'sdk'/inputs[0].name
    consistent(path, ''.join(f'#include "{f.absolute()}"\n' for f in inputs))
    sources.append(path)
for src in sources:
    transport = src.name.startswith('subscribe_') or src.name in ['joint_commands.cpp','publisher.cpp']
    opts = app_opts + ' -DDEFAULT_RMW_IMPLEMENTATION=rmw_fastrtps_cpp'
    opts += ' -DS10_HUMBLE -DS10_RCL -DS10_JSONCPP -DS10_FIXED ' + includes
    if transport:
        opts += ' ' + generated_inc
    app_obj.append(compile(src, opts, b/'obj'/(src.name+'.o'), [native] if transport else []))
gamepad = sorted((sdk/'third_party/gamepad/src').glob('*.cpp')) + sorted((sdk/'interface/user_command').rglob('*.cpp'))
pads = [sdk/'third_party/gamepad/src'/f for f in ('retroid_gamepad.cpp','skydroid_gamepad.cpp')]
pad_unit = b/'unity'/'interface'/'pads.cpp'
consistent(pad_unit, ''.join(f'#include "{f.absolute()}"\n' for f in pads))
gamepad = [f for f in gamepad if f not in pads]+[pad_unit]
archive = edge(b/'interface/libinterface.a', 'static', [
    compile(src, app_opts+' -w', b/'interface'/(src.name+'.o')) for src in gamepad])

# Derive every translation unit from the live .msg and .srv list.
def snake(name):
    return re.sub('([a-z0-9])([A-Z])', r'\1_\2', re.sub('(.)([A-Z][a-z]+)', r'\1_\2', name)).lower()
names = [(f.parent.name, snake(f.stem)) for f in schema]
dso, extensions = {}, []
pyopt = '-I/usr/include/python3.10 -isystem /usr/lib/python3/dist-packages/numpy/core/include'
def wrap(kind, unit, std, warnings, macro, libs, batch):
    ispy = kind.endswith('__pyext')
    backend = 'rosidl_' + kind.removesuffix('__pyext')
    source = gen / backend / 'drdds'
    target = 'drdds__rosidl_' + kind
    opts = f"""-DROS_PACKAGE_NAME='"drdds"' -D{macro} -fPIC -Wall {warnings} -std=gnu{std}"""
    opts += ' ' + generated_inc + ' ' + includes
    if ispy or kind == 'generator_py':
        opts += ' ' + pyopt
    files = [unit] if ispy else [source/k/unit.format(n) for k,n in names]
    groups = [files[i:i+batch] for i in range(0,len(files),batch)]
    if kind == 'typesupport_fastrtps_cpp':
        # Avoid redundant declarations for same-package composite messages.
        composite = re.compile(r'^(battery_data|gamepad_data|imu_data|joints_data(_cmd)?(_value)?|steer)__')
        primary = [f for f in files if not composite.match(f.name)]
        groups = [[f] for f in files if composite.match(f.name)]
        # A composite may refer to a primary in this package. Keep them
        # in different units to avoid redundant forward declarations.
        for unit in sorted(primary, key=lambda f: f.name != 'meta_type__type_support.cpp'):
            kind_name = unit.name.split('__')[0]
            choices = [g for g in groups if (
                (kind_name != 'meta_type' or '_value__' in g[0].name) and
                not g[0].name.startswith(kind_name.removesuffix('_value')+'__') and
                not (kind_name.startswith('joint_data') and 'joints_data' in g[0].name))]
            if choices:
                min(choices, key=len).append(unit)
            else:
                groups.append([unit])
        # The two fixed joint arrays use disjoint dependencies.
        arrays = [g for g in groups if re.match(r'^joints_data(_cmd)?_value__', g[0].name)]
        if len(arrays) == 2:
            groups.remove(arrays[1])
            arrays[0].extend(arrays[1])
    elif kind == 'typesupport_introspection_cpp':
        first = re.compile(r'^(meta_type|joint_data(_cmd)?|.*_value)__')
        ordered = sorted(files, key=lambda f:not first.match(f.name))
        groups = [ordered[i:i+7] for i in range(0,len(ordered),7)]
    if ispy:
        out = lib/pydir/('drdds_s__'+backend+sysconfig.get_config_var('EXT_SUFFIX'))
        extensions.append(out)
    else:
        out = (lib/pydir if kind=='generator_py' else lib)/('lib'+target+'.so')
        dso[kind] = out
    objs = []
    for idx, group in enumerate(groups):
        path = b/'unity'/kind/(str(idx)+group[0].suffix)
        consistent(path, ''.join(f'#include "{f.absolute()}"\n' for f in group))
        early = kind.endswith('_cpp') or kind == 'typesupport_fastrtps_c'
        deps = [native] if early else [native, generated]
        objs.append(compile(path, opts, b/'obj'/kind/(path.name+'.o'), deps))
    deps = [dso[k[1:]] if k.startswith('@') else '-l'+k for k in libs.split()]
    if not ispy and kind not in ('typesupport_c', 'typesupport_cpp'):
        deps += ['-l'+name+'__'+backend for name in ('sensor_msgs','geometry_msgs','std_msgs','builtin_interfaces')]
        deps += ['-lrosidl_runtime_c', '-lrcutils']
    c = files[0].suffix == '.c'
    edge(out, 'link', objs, [d for d in deps if isinstance(d, Path)],
         compiler=cc if c else cxx,
         flags=(cflags if c else flags)+f' -shared -Wl,-soname,{out.name} -L{ros}/lib',
         libs=' '.join(map(str, deps)))
extra = '-Wextra -Wpedantic'
generator = 'ROSIDL_GENERATOR_C_BUILDING_DLL_drdds'
# Compile the expensive C typesupport wrappers first. They only need C
# headers; their link step still depends on the generator_c shared library.
dso['generator_c'] = lib/'libdrdds__rosidl_generator_c.so'
wrap('typesupport_fastrtps_c', 'detail/{}__type_support_c.cpp', '++14', extra,
     'ROSIDL_TYPESUPPORT_FASTRTPS_C_BUILDING_DLL_drdds',
     '@generator_c fastcdr rosidl_typesupport_fastrtps_c', 11)
# Put longer independent C++ bindings first on the ready queue.
# All C and Python products still have their original dependencies.
wrap('typesupport_introspection_cpp', 'detail/{}__type_support.cpp', '++17', extra,
     'ROSIDL_TYPESUPPORT_INTROSPECTION_CPP_BUILDING_DLL', 'rosidl_typesupport_introspection_cpp', 1)
wrap('typesupport_fastrtps_cpp', 'detail/dds_fastrtps/{}__type_support.cpp', '++14',
     extra+' -Wredundant-decls', 'ROSIDL_TYPESUPPORT_FASTRTPS_CPP_BUILDING_DLL_drdds',
     'rosidl_typesupport_fastrtps_cpp fastcdr', 1)
wrap('typesupport_cpp', '{}__type_support.cpp', '++14', extra,
     'ROSIDL_TYPESUPPORT_CPP_BUILDING_DLL', 'rosidl_typesupport_cpp', 21)
rule('egg', f'cp -r {gen}/rosidl_generator_py/drdds {b}/egg/ && '
     f'cp {scripts}/egg.py {b}/egg/setup.py && '
     f'(cd {b}/egg && python3 setup.py egg_info) && touch $out')
(b/'egg').mkdir(parents=True, exist_ok=True)
egg = edge(b/'egg.stamp', 'egg', [generated, scripts/'egg.py'])
rule('bytecode', f'python3 -S {scripts}/bytecode.py {gen/pydir} {b}/bytecode {py_base}/drdds && touch $out')
pyc = edge(b/'bytecode.stamp', 'bytecode', [generated, scripts/'bytecode.py'])
wrap('generator_c', 'detail/{}__functions.c', '11', '', generator, '', 7)
wrap('typesupport_c', '{}__type_support.cpp', '++14', '', generator, 'rosidl_typesupport_c', 21)
wrap('typesupport_introspection_c', 'detail/{}__type_support.c', '11', '',
     'ROSIDL_TYPESUPPORT_INTROSPECTION_C_BUILDING_DLL_drdds',
     '@generator_c rosidl_typesupport_introspection_c', 21)
wrap('generator_py', '_{}_s.c', '99', '-Wextra', 'drdds__rosidl_generator_py_EXPORTS',
     'python3.10 @generator_c', 7)
for kind in ['typesupport_c', 'typesupport_introspection_c', 'typesupport_fastrtps_c']:
    wrap(kind+'__pyext', gen/pydir/('_drdds_s.ep.rosidl_'+kind+'.c'), '99', '-Wextra',
         'drdds__rosidl_'+kind+'__pyext_EXPORTS', '@generator_py python3.10 @typesupport_c @generator_c', 1)

onnx = (sdk/'third_party/onnxruntime/x86/lib').absolute()
exe = Path('install/lib/s10_sdk_deploy/rl_deploy')
# Compile the gain builder on the clean path. Both ordinary Ninja and the
# interactive target use the same parser and atomic install transaction.
gain_opt = app_opts + ' -DS10_RCL'
gain_obj = compile(scripts/'gainc.cpp', gain_opt, b/'obj/gainc.cpp.o')
gain_compiler = edge(b/'sdk', 'link', [gain_obj], compiler=cxx,
                     flags=flags+' -O3 -DNDEBUG -static', libs='')
# The foreground CLI and optional in-process SDK session share one object.
session_api = edge(b/'libs10_session.so', 'link', [gain_obj], [scripts/'sdk_session.map'],
                   compiler=cxx, flags=flags+' -shared -Wl,--version-script='+str(scripts/'sdk_session.map'), libs='')
rule('gains', f'{gain_compiler} --gains')
# On tmpfs two different edits can have identical mtimes. Always read
# the tiny source. gainc preserves the installed file on a no-op build.
gain_check = edge(b/'check_gains', 'phony')
gain_file = edge(exe.parent/'s10_gains.bin', 'gains',
                 [sdk/'run_policy/s10_gains.def', gain_compiler, gain_check])
edge(exe, 'link', [*app_obj, archive], [dso['generator_c'], dso['typesupport_c'], onnx/'libonnxruntime.so'],
     compiler=cxx, flags=flags+' -O3 -DNDEBUG',
     libs=f'-Wl,--disable-new-dtags,-rpath,{onnx}/:../lib/onnxruntime/:{ros}/lib '
          f'-L{ros}/lib -L{onnx} -lrclcpp -lstd_msgs__rosidl_typesupport_c -lstd_msgs__rosidl_generator_c '
          f'{dso["typesupport_c"]} {dso["generator_c"]} '
          '-lrcl_interfaces__rosidl_generator_c -lrcl_interfaces__rosidl_typesupport_c '
          '-lrosgraph_msgs__rosidl_generator_c -lrosgraph_msgs__rosidl_typesupport_c -lrosidl_runtime_c '
          '-l:libjsoncpp.so.25 -lonnxruntime -lrcl -ltracetools -lrmw -lrcutils -lpthread -lm -lrt -ldl -lstdc++')
# CMake writes visibility headers and the root package __init__.py.
# Stage only after configure so .py and .pyc have matching timestamps.
# Stage source files during the final links. The ament Python directory
# install also copies generator_py.so and the extension modules. Delay the
# single CMake install until all of those files have been atomically linked.
rule('stage', f'cp -rp {gen}/rosidl_*/ {lib}/ && '
     f'cp -r {b}/egg/drdds.egg-info {lib}/ament_cmake_python/drdds/ && touch $out')
staged = edge(b/'stage.stamp', 'stage', [configured, detected, *pkg_metadata, egg, native, generated])
rule('install', f'cmake --install {meta} && touch $out')
packages = edge(b/'packages.stamp', 'install', [staged, pyc, *dso.values(), *extensions])
# The initial build can import colcon during compilation. Keep a real
# rule for subsequent installs, interrupted builds and manual Ninja runs.
rule('hooks', f'python3 {scripts}/setup_workspace.py && touch $out', '  generator = 1')
installed = edge(Path('install/setup.bash'), 'hooks', [packages, scripts/'setup_workspace.py'])
write(f'default {exe} {installed} {gain_file} {session_api}')
consistent(b/'compile_commands.json', json.dumps(commands, indent=2)+'\n')
manifest.write_text('\n'.join(lines)+'\n')

if sys.argv[2:] == ['--build']:
    import subprocess
    # The first install creates the packages stamp only after CMake has
    # finished. Start the prefix hooks then, even if the app is linking.
    # On a reconfiguration an old stamp might exist, so wait for Ninja.
    fresh = not packages.exists()
    # The initial driver starts a generator only when the build tree did
    # not exist. Ask Ninja to leave its compiler inputs for this run only.
    keep = ['-d', 'keepdepfile'] if worker is not None else []
    with subprocess.Popen(['ninja',*keep,'-j',str(jobs),'-f',manifest,exe,packages,gain_file,session_api], pass_fds=pipes) as build, \
            subprocess.Popen([sys.executable,'-B',str(scripts/'setup_workspace.py'),
                              '--fresh' if fresh else '--update'],
                             stdin=subprocess.PIPE) as hooks:
        # Import colcon and prepare the prefix while the graph builds.
        # The helper consumes one byte only once the real packages exist.
        # It closes normally while the driver reads compiler dependencies.
        if fresh:
            import time
            while build.poll() is None and not packages.exists():
                time.sleep(0.003)
        elif build.wait():
            raise SystemExit(build.returncode)
        if not packages.exists():
            raise SystemExit(build.wait() or 'Missing CMake install stamp')
        hooks.stdin.write(b'1')
        hooks.stdin.close()
        if build.wait():
            raise SystemExit(build.returncode)

        # An explicit SDK target checks every dependency of the built SDK,
        # including system headers. Package hooks and non-SDK bindings remain
        # separate products of the regular workspace command.
        import struct
        targets = [*app_obj, archive, *[b/'interface'/(f.name+'.o') for f in gamepad], gain_obj]
        objects = {str(t) for t in targets if t.suffix == '.o'}
        all_objects = {cmd['output'] for cmd in commands}
        seen = set()
        tracks = {str(p) for p in [*targets, *schema, *pkgfiles, *scripts.glob('*.py'),
                  scripts/'build_s10.sh', scripts/'sdk.ninja', scripts/'sdk_session.map', manifest, gain_compiler, session_api, exe,
                  state/'quadruped_wheel', rcl, sdk/'interface/s10', interfaces/'msg', interfaces/'srv',
                  onnx/'libonnxruntime.so', *dso.values()]}
        # On a clean tree, only this invocation can have produced the
        # depfiles. Ninja has also consumed them into its normal dependency
        # database. Accept only the simple GCC grammar. Use the public
        # report for escaped paths, additional targets, or a rebuild.
        def compiler_inputs():
            batches = {}
            if keep:
                for name in sorted(all_objects):
                    file = Path(name+'.d')
                    if not file.is_file():
                        return None
                    body = file.read_bytes().replace(b'\\\n',b' ')
                    target, sep, raw = body.rstrip().partition(b':')
                    if (not sep or target != os.fsencode(name) or not raw.strip()
                            or any(c in raw for c in (b'\\',b'#',b':',b'$',b'\n',b'\r'))):
                        return None
                    batches[name] = set(os.fsdecode(raw).split())
                return batches

        batches = compiler_inputs()
        if batches is not None:
            # Match Ninja path normalization. Resolve ".." lexically,
            # without stepping through symlinks or resolving absolute paths.
            for name, paths in batches.items():
                seen.add(name)
                workspace_files.update(paths)
                if name in objects:
                    tracks.update(paths)
            def canonical(paths):
                return {os.path.normpath(p) for p in paths}
            workspace_files = canonical(workspace_files)
            tracks = canonical(tracks)
            for name in all_objects:
                os.unlink(name+'.d')
        else:
            report = subprocess.check_output(['ninja','-f',manifest,'-t','deps',*sorted(all_objects)], text=True, errors='surrogateescape')
            # Collect by object. Validate the target and dependency count before
            # accepting a group. A missing or incomplete record is a hard error.
            for block in report.rstrip('\n').split('\n\n'):
                header, *paths = block.split('\n    ')
                name, sep, rest = header.partition(': #deps ')
                if (not sep or name not in all_objects or name in seen or
                        not rest.endswith('(VALID)') or rest.partition(',')[0] != str(len(paths))):
                    raise RuntimeError('Invalid compiler dependencies for '+name)
                seen.add(name)
                workspace_files.update(paths)
                if name in objects:
                    tracks.update(paths)
        if seen != all_objects:
            raise RuntimeError('Missing dependency records for '+str(all_objects - seen))
        # Group names once, so subsequent SDK builds only walk each directory
        # prefix once. All entries still receive their own metadata check.
        fingerprints = {}
        def index(paths, destination):
            directories = {}
            for path in sorted(paths):
                parent, _, name = path.rpartition("/")
                directories.setdefault(parent or '.', []).append(name)
            magic = b'S10W' if destination.name == 'workspace.inputs' else b'S10F'
            data = bytearray(struct.pack('<4sII',magic,len(paths),len(directories)))
            for parent, names in directories.items():
                data.extend(struct.pack('<I',len(names)))
                data.extend(os.fsencode(parent)+b'\0')
                # Both indices describe one build. Reuse metadata of the
                # SDK files and resolve each directory prefix just once.
                known = fingerprints.setdefault(parent, {})
                fd = -1
                try:
                    for name in names:
                        if name not in known:
                            if fd < 0:
                                fd = os.open(parent, os.O_PATH | os.O_DIRECTORY)
                            info = os.stat(name, dir_fd=fd)
                            known[name] = (struct.pack('<4Q', info.st_ino, info.st_size, info.st_mtime_ns,
                                                       info.st_ctime_ns) + os.fsencode(name)+b'\0')
                        data.extend(known[name])
                finally:
                    if fd >= 0:
                        os.close(fd)
            temp = destination.with_suffix('.inputs.tmp')
            temp.write_bytes(data)
            temp.replace(destination)

        index(tracks, b/'sdk.inputs')
        if hooks.wait():
            raise SystemExit(hooks.returncode)
        installed.touch()

        # A normal workspace invocation must also check the non-SDK
        # compiler inputs, packaging steps, Ninja state and installed files.
        # No fingerprints or generated binaries are supplied before a build.
        workspace_files.update(tracks)
        workspace_files.update(str(b/name) for name in ('.ninja_deps', '.ninja_log', 'sdk.inputs'))
        dynamic_output = str(gain_file.absolute())
        for directory, _, names in os.walk(install):
            for name in names:
                path = os.path.join(directory, name)
                if path != dynamic_output:
                    workspace_files.add(path)
        index(workspace_files, b/'workspace.inputs')

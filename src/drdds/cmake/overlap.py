"""Overlap the two independent headers with the first, clean CMake configure."""
from pathlib import Path
import fcntl
import hashlib
import json
import os
import select
import shutil
import signal
import subprocess as sp
import sys
import time

state = Path('.s10-headers')
compiler = 'aarch64-linux-gnu-g++'
cache = Path.cwd().parent / 'clang-cache'
module_flags = '-pipe -fmodules -fcxx-modules -fno-implicit-module-maps -fimplicit-modules -fmodules-cache-path=' + str(cache)
cxxflags = os.environ.get('CXXFLAGS', '')
sdk = Path(__file__).resolve().parents[2] / 'S10_sdk_deploy'
heads = {'s10_standard': 'rclcpp/node.hpp', 's10_main': 'common_types.h'}
# Narrow prediction only. CMake's eventual launch command must agree verbatim.
includes = '''include/types include/utils interface/robot interface/user_command
interface/network state_machine run_policy third_party/eigen third_party/gamepad/include
third_party/onnxruntime/arm/include'''.split()
packages = '''rclcpp std_msgs builtin_interfaces rosidl_runtime_c rcutils rosidl_typesupport_interface
fastcdr rosidl_runtime_cpp rosidl_typesupport_fastrtps_cpp rmw rosidl_dynamic_typesupport
rosidl_typesupport_fastrtps_c rosidl_typesupport_introspection_c rosidl_typesupport_introspection_cpp
libstatistics_collector rcl rcl_interfaces service_msgs rcl_logging_interface rcl_yaml_param_parser
type_description_interfaces rcpputils statistics_msgs rosgraph_msgs rosidl_typesupport_cpp
rosidl_typesupport_c tracetools'''.split()

directory = Path('.s10-modules').absolute()
using_maps = (cxxflags == module_flags and os.environ.get('CMAKE_BUILD_PARALLEL_LEVEL')=='16')
map_option = '-fmodule-map-file='+str(directory/'sdk.modulemap')
common = 'algorithm array bit cctype cerrno chrono clocale cmath cstddef cstdint cstdio cstdlib cstring ctime cwchar cwctype exception functional initializer_list iomanip ios iosfwd iostream istream limits locale map memory new ostream ratio sstream stdexcept streambuf string string_view system_error thread tuple type_traits typeinfo unordered_map utility vector'

requests={'A': ('get_parameters','set_parameters_atomically'),
          'B': ('get_parameter_types','list_parameters'),
          'C': ('set_parameters','describe_parameters')}

def module_inputs():
    """Source inputs only. All PCM files are produced by this build's Clang jobs."""
    if not using_maps:
        return 2
    directory.mkdir(mode=0o700,exist_ok=True)
    def write(name,text):
        path=directory/name
        if not path.is_file() or path.read_text()!=text:
            path.write_text(text)
    # Import each standard header once, grouped by its dependencies.
    streams = 'iomanip ios iosfwd iostream istream locale ostream sstream streambuf string string_view system_error stdexcept'.split()
    containers = 'algorithm functional map memory unordered_map vector'.split()
    rest = [h for h in common.split() if h not in streams and h not in containers]
    if sorted(streams+containers+rest) != sorted(common.split()):
        return 2
    groups = {'G':streams, 'H':containers, 'I':rest}
    lines=['module S10Base [system] { header "'+str(directory/'base.hpp')+'" export * }']
    base='#pragma once\n'
    for key,headers in groups.items():
        name='side_'+key+'.hpp'
        write(name,''.join('#include <'+h+'>\n' for h in headers))
        base+='#include "'+name+'"\n'
        lines.append('module S10_'+key+' [system] { header "'+str(directory/name)+'" export * }')
        if key!='G':
            write('side_'+key+'.cpp','#include "'+name+'"\n')
    write('base.hpp',base)
    for name,path in [('Math',sdk/'include/types/common_types.h'),('Node',Path('/opt/ros/jazzy/include/rclcpp/rclcpp/node.hpp'))]:
        if not path.is_file():
            return 2
        hdr=name+'-first.hpp'
        write(hdr,'#include "base.hpp"\n')
        lines.append('module S10'+name+' { header "'+str(directory/hdr)+'" header "'+str(path)+'" export * }')
    # Only instantiate the nested types used in parameter_client.hpp and
    # parameter_service.hpp. Keep every original ROS definition and header.
    for key, services in requests.items():
        stem='side_'+key
        body=['#include "base.hpp"', '#include <rclcpp/client.hpp>', '#include <rclcpp/service.hpp>']
        files=[directory/(stem+'.hpp')]
        for api in services:
            file=Path('/opt/ros/jazzy/include/rcl_interfaces/rcl_interfaces/srv')/(api+'.hpp')
            if not file.is_file():
                return 2
            files.append(file)
            body.append('#include <rcl_interfaces/srv/'+api+'.hpp>')
            kind=''.join(word.capitalize() for word in api.split('_'))
            for role in ('Client','Service'):
                body.append('static_assert(sizeof(rclcpp::'+role+'<rcl_interfaces::srv::'+kind+'>::SharedPtr) > 0);')
        write(stem+'.hpp','\n'.join(body)+'\n')
        write(stem+'.cpp','#include <rcl_interfaces/srv/'+services[0]+'.hpp>\n')
        lines.append('module S10_'+key+' { '+''.join('header "'+str(h)+'" ' for h in files)+'export * }')
    # Only the hardware and publisher objects use this generated message.
    # Both run after ROSIDL has produced the real header in this build.
    pub = Path.cwd()/'rosidl_generator_cpp/drdds/msg/joints_data_cmd.hpp'
    write('side_P.hpp', '#include "base.hpp"\n#include <rclcpp/node.hpp>\n'
          '#include <drdds/msg/joints_data_cmd.hpp>\n'
          'static_assert(sizeof(rclcpp::Publisher<drdds::msg::JointsDataCmd>::SharedPtr) > 0);\n')
    lines.append('module S10_P { header "'+str(directory/'side_P.hpp')+'" header "'+str(pub)+'" export * }')
    write('sdk.modulemap','\n'.join(lines)+'\n')
    return 0

def command(target, launcher):
    stem = 's10/CMakeFiles/' + target + '.dir/cmake_pch.hxx'
    path = Path(stem).absolute()
    path.parent.mkdir(parents=True, exist_ok=True)
    comment = '/* generated by CMake */\n'
    path.write_text(comment + '\n#pragma clang system_header\n#ifdef __cplusplus\n#include <' +
                    heads[target] + '>\n#endif // __cplusplus\n')
    Path(stem + '.cxx').write_text(comment)
    flags = [*launcher, compiler, '-DDEFAULT_RMW_IMPLEMENTATION=rmw_fastrtps_cpp',
             '-DFASTCDR_DYN_LINK', '-I' + str(Path('s10').absolute())]
    flags += ['-I'+str(sdk/p) for p in includes]
    for package in packages:
        flags.extend(['-isystem', '/opt/ros/jazzy/include/' + package])
    flags += cxxflags.split() + '-O3 -DNDEBUG -std=gnu++17 -w -fPIC'.split()
    if using_maps and target in heads:
        flags += [map_option,'-include',str(directory/'base.hpp')]
    flags.append('-Winvalid-pch')
    flags += ['-fpch-instantiate-templates']
    out = stem + '.pch'
    return flags + ['-Xclang', '-emit-pch', '-Xclang', '-include', '-Xclang', str(path),
                    '-x', 'c++-header', '-MD', '-MT', out, '-MF', out + '.d',
                    '-o', out, '-c', str(path) + '.cxx']

devices = ('gamepad', 'retroid_gamepad', 'skydroid_gamepad', 'udp_receiver')

def gamepad(name, launcher):
    source=sdk/'third_party/gamepad/src'/(name+'.cpp')
    out='s10/interface/CMakeFiles/interface.dir'+str(source)+'.o'
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    flags=[*launcher,compiler]+['-I'+str(sdk/p) for p in includes]
    flags+=['-I'+str(sdk)+'/interface/./'+p for p in ['robot','user_command']]
    return flags+cxxflags.split()+['-O3','-DNDEBUG','-std=gnu++17','-w','-w','-fPIC',
                  '-MD','-MT',out,'-MF',out+'.d','-o',out,'-c',str(source)]

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def accept_object(args,udp=False):
    tag=Path(args[-1]).stem
    if udp:
        if tag!='udp' or not (state/'udp-enabled').is_file():os.execvp(args[0],args)
        if not (state/'claimed').exists():
            (state/'claimed').write_text(str(time.time_ns()))
        if join():return 1
    elif tag not in devices:
        os.execvp(args[0],args)
    meta=state/(tag+'.json')
    dep=state/(tag+'.dep')
    staged=state/(tag+'.pending')
    if staged.exists() and meta.is_file():
        try:
            data=json.loads(meta.read_text())
            path=shutil.which(compiler)
            if (data['args']==args and (not udp or data['producer']==staging_command(args)) and path==data['path'] and Path(path).stat().st_mtime_ns<=data['start']
                    and data['hash']==digest(staged) and data['dependencies']==digest(dep)):
                # Re-query dependencies to catch newly shadowing headers too.
                scan=[compiler]+args[args.index(compiler)+1:args.index('-MD')]
                scan+=['-E','-M','-MT',args[-3],args[-1]]
                fresh=sp.check_output(scan)
                inputs=fresh.decode().replace(chr(92)+chr(10),' ').split()[1:]
                if (inputs and fresh.split()==dep.read_bytes().split()
                    and all(max(x.st_mtime_ns,x.st_ctime_ns)<=data['start']
                            for x in (Path(p).stat() for p in inputs))):
                    dep.replace(args[-5])
                    staged.replace(args[-3])
                    print('Verified same-configure UDP' if udp else 'Verified same-configure object',tag,flush=True)
                    return 0
        except (OSError,ValueError,KeyError,sp.CalledProcessError):
            pass
        print('Changed UDP inputs or output' if udp else 'Changed gamepad inputs or output',tag,flush=True)
        staged.unlink(missing_ok=True)
        dep.unlink(missing_ok=True)
    os.execvp(args[0],args)

def build_owner():
    # Only transfer ownership from CMake to an enclosing colcon process.
    # With standalone configure, wait for all producers before returning.
    child=os.getppid()
    try:
        for _ in range(4):
            proc=Path('/proc')/str(child)
            pid=int((proc/'stat').read_text().split(') ',1)[1].split()[1])
            if pid<2:break
            parent=Path('/proc')/str(pid)
            fd=os.pidfd_open(pid)
            if (parent/'comm').read_text().strip()=='colcon':
                return fd
            os.close(fd)
            child=pid
    except (IndexError,OSError,ValueError):
        pass
    return None


def udp_command(flags):
    output='s10/CMakeFiles/s10_main.dir/udp.cpp.o'
    source=str(Path('s10/udp.cpp').absolute())
    assert using_maps and flags[flags.index(map_option):flags.index('-Winvalid-pch')]==[map_option,'-include',str(directory/'base.hpp')]
    return flags[:flags.index(map_option)]+['-include','common_types.h',
            '-MD','-MT',output,'-MF',output+'.d','-o',output,'-c',source]

def staging_command(args):
    # Never expose either compiler output to Ninja before receipt validation.
    actual=list(args)
    actual[-3]=str(state/'udp.building')
    actual[-5]=str(state/'udp.building.d')
    return actual

def prepare_udp():
    out=state/'parts'
    out.mkdir()
    sp.run([sys.executable,'-B',sdk/'cmake/outline.py',
            sdk/'state_machine/quadruped_wheel',out,'--hardware','--dds'],check=True)
    (out/'udp.cpp').replace('s10/udp.cpp')
    shutil.rmtree(out)

def run(jobs, owner, launcher, outer):
    guard = select.poll()
    guard.register(owner, select.POLLIN)
    pending = {}
    offered=False
    try:
        for tag, args in jobs.items():
            begin = time.time_ns()
            process = sp.Popen(args, start_new_session=True)
            pending[tag] = process, begin
        if (state/'udp-enabled').exists():
            prepare_udp()
            args=jobs['udp']=udp_command(jobs['s10_main'])
            begin=time.time_ns()
            pending['udp']=sp.Popen(staging_command(args),start_new_session=True),begin
        # Start at most two independent driver jobs beside the two PCHs.
        queue=[]
        if (os.environ.get('CMAKE_BUILD_PARALLEL_LEVEL') in ('8','16') and not launcher
            and all((sdk/'third_party/gamepad/src'/(n+'.cpp')).is_file() for n in devices)):
            queue=list(devices)
        # One additional slot becomes available when the adapter finishes.
        seed = None
        while pending or queue:
            while queue and sum(tag in devices for tag in pending)<2:
                tag=queue.pop(0)
                jobs[tag]=gamepad(tag,launcher)
                begin=time.time_ns()
                pending[tag]=sp.Popen(jobs[tag],start_new_session=True),begin
            if seed is None and (state/'idl-ready').exists():
                seed = 'idl'
                jobs[seed]=['/usr/bin/python3','-B','s10_rosidl_generator_type_description.py','--parse-current-idl']
                begin = time.time_ns()
                pending[seed] = sp.Popen(jobs[seed],start_new_session=True),begin
            # No producer other than UDP may outlive configure. The Ninja
            # launcher claims its own slot before the other heavy jobs open.
            if (not offered and outer is not None and not queue and seed is not None
                    and set(pending)<={'udp'}):
                guard.unregister(owner)
                guard.register(outer,select.POLLIN)
                offered=True
                (state/'offer').touch()
            if guard.poll(10):
                raise RuntimeError('owning build terminated')
            for tag, (process, begin) in list(pending.items()):
                if process.poll() is None:
                    continue
                del pending[tag]
                if process.returncode:
                    raise RuntimeError('early header compiler returned '+str(process.returncode))
                args = jobs[tag]
                if tag.startswith('side_'):
                    (state/(tag+'.json')).write_text(json.dumps(dict(start=begin,stop=time.time_ns(),args=args)))
                    continue
                if tag==seed:
                    (state/'idl.json').write_text(json.dumps(dict(start=begin,stop=time.time_ns(),args=args)))
                    continue
                output = Path((staging_command(args) if tag=='udp' else args)[-3])
                output.rename(state/(tag+'.pending'))
                Path(str(output)+'.d').rename(state/(tag+'.dep'))
                data=dict(start=begin,stop=time.time_ns(),args=args,path=shutil.which(compiler))
                if using_maps and tag in heads:
                    # Module files are generated inputs. Verify their path, timestamp and content.
                    paths = (state/(tag+'.dep')).read_text().replace(chr(92)+chr(10),' ').split()[1:]
                    pcm=[Path(x) for x in paths if x.endswith('.pcm')]
                    expected='S10Node' if tag=='s10_standard' else 'S10Math'
                    if (len(pcm)!=5 or any(cache not in x.resolve().parents for x in pcm)
                            or {x.name.split('-',1)[0] for x in pcm}!={'S10Base','S10_G','S10_H','S10_I',expected}):
                        raise RuntimeError('unexpected Clang module dependency')
                    data['pcm']={str(x):[digest(x),x.stat().st_mtime_ns] for x in pcm}
                    data['hash']=digest(state/(tag+'.pending'))
                if tag=='udp':
                    data['producer']=staging_command(args)
                if tag in devices or tag=='udp':
                    data.update(hash=digest(state/(tag+'.pending')),dependencies=digest(state/(tag+'.dep')))
                (state/(tag+'.json')).write_text(json.dumps(data,indent=2))
        (state/'finished').touch()
    finally:
        for process,_ in pending.values():
            if process.poll() is None:
                try:os.killpg(process.pid, signal.SIGTERM)
                except ProcessLookupError:pass
            process.wait()

def start(launcher):
    if (cxxflags not in ('-pipe',module_flags) or os.environ.get('CXX') != compiler
            or not hasattr(os,'pidfd_open') or not (sdk/'include/types/common_types.h').exists()
            or not Path('/opt/ros/jazzy/include/rclcpp/rclcpp/node.hpp').exists()
            or not shutil.which(compiler) or len(launcher)>1):
        return 2
    if b'clang version 14.0.0' not in sp.check_output([compiler,'--version']):
        return 2
    try:
        owner = os.pidfd_open(os.getppid())
    except OSError:
        return 2
    state.mkdir(mode=0o700)
    jobs = {tag:command(tag,launcher) for tag in heads}
    if using_maps:
        # The first import builds G. Two syntax jobs prepare H and I while
        # G is compiling. Neither job may include the aggregate header.
        flags=jobs['s10_standard']
        for key in [*requests, 'H', 'I']:
            tag='side_'+key
            opts=flags[:flags.index('-Winvalid-pch')]
            if key in ('H','I'):
                if opts[-2:]!=['-include',str(directory/'base.hpp')]:
                    return 2
                opts=opts[:-2]
            jobs[tag]=opts+[
                '-MD','-MT',tag,'-MF',str(state/(tag+'.dep')),'-fsyntax-only',str(directory/(tag+'.cpp'))]
    lock = (state/'running').open('w')
    fcntl.flock(lock,fcntl.LOCK_EX)
    sys.stdout.flush()
    outer=None
    if using_maps and not launcher and (sdk/'cmake/outline.py').is_file():
        (state/'udp-enabled').touch()
        outer=build_owner()
        if outer is not None:(state/'managed').touch()
    if os.fork():
        return 0
    os.setsid()
    with open(os.devnull) as null, (state/'output').open('w') as log:
        os.dup2(null.fileno(),0)
        os.dup2(log.fileno(),1)
        os.dup2(log.fileno(),2)
    run(jobs, owner, launcher, outer)
    return 0

def join():
    with (state/'running').open() as lock:
        fcntl.flock(lock,fcntl.LOCK_SH)
    print((state/'output').read_text(),end='')
    return 0 if (state/'finished').is_file() else 1

def transfer():
    with (state/'running').open() as lock:
        while not (state/'offer').exists():
            try:
                fcntl.flock(lock,fcntl.LOCK_SH|fcntl.LOCK_NB)
                return join()
            except BlockingIOError:
                time.sleep(.005)
        (state/'transfer').write_text(str(time.time_ns()))
        return 0

def admit():
    # Small generators and the math group do not depend on this command.
    # A narrow build omitting UDP can proceed once the producer finishes.
    with (state/'running').open() as lock:
        while not (state/'claimed').exists():
            try:
                fcntl.flock(lock,fcntl.LOCK_SH|fcntl.LOCK_NB)
                if not (state/'finished').exists():return 1
                break
            except BlockingIOError:
                time.sleep(.005)
    (state/'admitted').write_text(str(time.time_ns()))
    return 0

def accept(args):
    if '-emit-pch' in args:
        for tag in heads:
            meta = state/(tag+'.json')
            staged = state/(tag+'.pending')
            if not staged.exists() or not meta.is_file():continue
            data=json.loads(meta.read_text())
            if args != data['args'] or data['path'] != shutil.which(compiler):
                continue
            if Path(data['path']).stat().st_mtime_ns > data['start']:
                continue
            dep = state/(tag+'.dep')
            # A changed source can cause -M to refresh the PCM. Reject stale
            # inputs before scanning as well as checking them again afterward.
            if data.get('pcm'):
                files=dep.read_text().replace(chr(92)+chr(10),' ').split()[1:]
                if any(not Path(f).is_file() or Path(f).stat().st_mtime_ns>data['start']
                       for f in files if f not in data['pcm']):
                    print('Changed input for',tag,flush=True)
                    continue
            index = args.index('-emit-pch')
            scan = [compiler]+args[args.index(compiler)+1:index-1]+args[index+1:args.index('-MD')]
            if data.get('pcm'):
                scan += ['-Xclang','-module-file-deps']
            scan += ['-E','-M','-MT',args[-3],args[-1]]
            fresh = sp.check_output(scan)
            if fresh.split()!=dep.read_bytes().split():
                print('Changed dependency list for',tag,flush=True)
                continue
            paths = fresh.decode().replace(chr(92)+chr(10),' ').split()[1:]
            built=data.get('pcm',{})
            if built:
                if (not using_maps or tag not in heads or digest(staged)!=data['hash']
                        or set(built)!={x for x in paths if x.endswith('.pcm')}
                        or any(cache not in Path(x).resolve().parents
                            or not data['start']<=mtime<=data['stop']
                            or Path(x).stat().st_mtime_ns!=mtime
                            or digest(Path(x))!=value for x,(value,mtime) in built.items())):
                    continue
            if not paths or any(Path(p).stat().st_mtime_ns > data['start'] for p in paths if p not in built):
                print('Changed input for',tag,flush=True)
                continue
            dep.replace(args[-5])
            staged.replace(args[-3])
            print('Verified same-configure PCH',tag,flush=True)
            return 0
        # Never offer a rejected header to a subsequent invocation.
        for tag in heads:
            if 's10/CMakeFiles/'+tag+'.dir/cmake_pch.hxx.pch' in args:
                (state/(tag+'.pending')).unlink(missing_ok=True)
                (state/(tag+'.dep')).unlink(missing_ok=True)
        print('Regenerating PCH from the final CMake command',flush=True)
    os.execvp(args[0],args)

if __name__=='__main__':
    mode=sys.argv[1]
    if mode=='modules':sys.exit(module_inputs())
    if mode=='gamepad':sys.exit(accept_object(sys.argv[2:]))
    if mode=='udp':sys.exit(accept_object(sys.argv[2:],True))
    if mode=='admit':sys.exit(admit())
    if mode=='transfer':sys.exit(transfer())
    sys.exit(start(sys.argv[2:]) if mode=='start' else join() if mode=='join' else accept(sys.argv[2:]))

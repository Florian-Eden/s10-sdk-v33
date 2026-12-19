"""Build-local outlining of constructor calls kept verbatim with their original dependencies."""
from pathlib import Path
import hashlib
import sys
from gains import put

src, out = map(Path, sys.argv[1:3])
with_dds = sys.argv[3:] == ['--hardware', '--dds']
with_hardware = with_dds or sys.argv[3:] == ['--hardware']
if sys.argv[3:] and not with_hardware:
    raise ValueError('Unexpected outlining arguments')
hdr = out / 'quadruped_wheel'
hdr.mkdir(exist_ok=True)
qpath = src / 'qw_state_machine.hpp'
rpath = src / 'rl_control_state.hpp'
q, r = qpath.read_bytes(), rpath.read_bytes()
def emit(name, data):
    put(out/name, data)
if (hashlib.sha256(q).hexdigest()!='2d37399350b171923dc4ad638667916700a3d2629745834f0dd746bee5b0f4e6'
        or hashlib.sha256(r).hexdigest()!='4c39f35d490ed38cf44a9b19892e9455844553f0533072fbb37024748c2b0588'):
    for p in (qpath,rpath):
        pre=b'#include "extern-command.hpp"\n' if with_dds and p==qpath else b''
        put(hdr/p.name, pre+b'#include "'+bytes(p)+b'"\n')
    for name in ('policy.cpp','udp.cpp'):
        emit(name,b'// Upstream single translation unit.\n')
    if with_hardware:
        emit('hardware.cpp',b'// Upstream single translation unit.\n')
    sys.exit()

def line(path,n):
    return b'#line '+str(n).encode()+b' "'+bytes(path)+b'"\n'

def lift(path, source, first, last, head, decl, forward, call, preamble):
    i=source.index(first)
    j=source.index(last,i)+len(last)
    body=source[i:j]
    tag=forward+decl+b';\n'
    view=(source[:i]+call+source[j:]).replace(head,tag)
    cpp=(preamble+head+decl+b' {\n'+line(path,source[:i].count(b'\n')+1)+body+b'\n}\n')
    if view.replace(tag,head).replace(call,body)!=source or cpp.count(body)!=1:
        raise ValueError('Outlining must retain all source bytes')
    return view,cpp

q,keyboard=lift(qpath,q,b'            uc_ptr_ = std::make_shared<KeyboardInterface>',b'(robot_name_);',
    b'#include "keyboard_interface.hpp"\n',
    b'void s10_keyboard_init(const types::RobotName &robot_name_, std::shared_ptr<interface::UserCommandInterface>& uc_ptr_)',
    b'',b'            s10_keyboard_init(robot_name_,uc_ptr_);',b'')
q,udp=lift(qpath,q,b'            auto gp_ptr',b'uc_ptr_ = gp_ptr;',
    b'#include "udp_server.hpp"\n',
    b'void s10_udp_init(const types::RobotName &robot_name_, std::shared_ptr<UdpServer>& udp_server_, std::shared_ptr<interface::UserCommandInterface>& uc_ptr_)',
    b'class UdpServer;\n',b'            s10_udp_init(robot_name_,udp_server_,uc_ptr_);',
    b'#include "common_types.h"\nusing namespace types;\n#include "user_command_interface.h"\nusing namespace interface;\n#include <map>\n#include <filesystem>\n#include <mutex>\n#include <functional>\n')
if with_hardware:
    q,hardware=lift(qpath,q,b'            ri_ptr_ = std::make_shared<S10Interface>',b'("S10");',
        b'#include "hardware/s10_interface.hpp"\n',
        b'void s10_hardware_init(std::shared_ptr<interface::RobotInterface>& ri_ptr_)',
        b'',b'            s10_hardware_init(ri_ptr_);',
        b'#include "extern-ros.hpp"\n#include "basic_function.hpp"\n#include "robot_interface.h"\nusing namespace interface;\n')
    if with_dds:
        # Both calls still run at their respective positions in Start().
        # Only move the original statements and their header as a group.
        head=b'#include "dds_command_interface.hpp"\n'
        decl=b''
        tail=b''
        original=q
        operations=[]
        for name,first,last,arguments,args in (
            (b'create',b'            auto dds_ptr = std::make_shared<DdsCommandInterface>',b'uc_ptr_ = dds_ptr;',
             b'const types::RobotName &robot_name_, std::shared_ptr<interface::UserCommandInterface>& uc_ptr_',b'robot_name_,uc_ptr_'),
            (b'attach',b'            auto dds_ptr = std::dynamic_pointer_cast<DdsCommandInterface>',b'\n            }',
             b'const std::shared_ptr<interface::UserCommandInterface>& uc_ptr_, const std::shared_ptr<interface::RobotInterface>& ri_ptr_',b'uc_ptr_,ri_ptr_')):
            begin=q.index(first)
            end=q.index(last,begin)+len(last)
            body=q[begin:end]
            call=b'            s10_dds_'+name+b'('+args+b');'
            signature=b'void s10_dds_'+name+b'('+arguments+b')'
            decl+=signature+b';\n'
            offset=qpath.read_bytes().index(body)
            tail+=signature+b' {\n'+line(qpath,qpath.read_bytes()[:offset].count(b'\n')+1)+body+b'\n}\n'
            if q.count(body)!=1 or call in q:
                raise ValueError('Ambiguous DDS constructor block')
            operations.append((call,body))
            q=q[:begin]+call+q[end:]
        if q.count(head)!=1:
            raise ValueError('Expected one DDS command header')
        q=q.replace(head,decl)
        restored=q.replace(decl,head)
        for call,body in operations:
            if tail.count(body)!=1:
                raise ValueError('DDS statement count changed')
            restored=restored.replace(call,body)
        if restored!=original:
            raise ValueError('DDS split does not restore the upstream input')
        hardware+=head+tail
    emit('hardware.cpp',hardware)
r,policy=lift(rpath,r,b'            if (robot_name_ == RobotName::S10) {',b'policy_ptr_ = s10_policy_;',
    b'#include "s10_policy_runner.hpp"\n',
    b'void s10_policy_init(types::RobotName &robot_name_, std::shared_ptr<S10PolicyRunner>& s10_policy_, std::shared_ptr<PolicyRunnerBase>& policy_ptr_)',
    b'class S10PolicyRunner;\n',b'            s10_policy_init(robot_name_,s10_policy_,policy_ptr_);',
    b'#include "custom_types.h"\n#include <filesystem>\n')
# The existing JSON include and its only consumer go in the same TU.
include=b'#include "json.hpp"\n'
if r.count(include)!=1:
    raise ValueError('Unexpected JSON include')
emit('udp.cpp',include+udp+keyboard)
emit('policy.cpp',policy)
put(hdr/qpath.name,line(qpath,1)+q)
put(hdr/rpath.name,line(rpath,1)+r.replace(include,b''))

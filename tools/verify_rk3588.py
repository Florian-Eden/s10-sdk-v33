#!/usr/bin/env python3
"""Check the ARM64 installation and check the linked gain function source without running any node."""
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / 'src/S10_sdk_deploy'
INSTALL = ROOT / 'install'
LAYOUT = INSTALL / '.colcon_install_layout'
ISOLATED = LAYOUT.is_file() and LAYOUT.read_text().strip() == 'isolated'
DRDDS_PREFIX = INSTALL / 'drdds' if ISOLATED else INSTALL
SDK_PREFIX = INSTALL / 's10_sdk_deploy' if ISOLATED else INSTALL
EXE = SDK_PREFIX / 'lib/s10_sdk_deploy/rl_deploy'
ORT = SDK / 'third_party/onnxruntime/arm/lib/libonnxruntime.so.1'


def require(condition, explanation):
    if not condition:
        raise SystemExit('FAIL ' + explanation)


def arm_elf(path):
    require(path.is_file(), f"missing {path.relative_to(ROOT)}, check the colcon build first")
    data = path.read_bytes()
    require(len(data) >= 64 and data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == 183,
            f'{path.name} must be a little-endian AArch64 ELF64 file')
    return data


def check_source():
    digest=hashlib.sha256((SDK/'run_policy/s10_policy_runner.hpp').read_bytes()).hexdigest()
    symbols = subprocess.check_output(['readelf', '--wide', '--syms', EXE],
                                     env=dict(os.environ, LC_ALL='C'), text=True)
    found={}
    for line in symbols.splitlines():
        parts=line.split()
        if len(parts)==8 and parts[3]=='FUNC' and parts[6]!='UND' and (
                parts[-1].startswith('s10_source_') or parts[-1]=='s10_init_gains'):
            found[parts[-1]]=(parts[1],parts[2])
    stamp='s10_source_'+digest
    require(stamp in found and 's10_init_gains' in found and
            found[stamp]==found['s10_init_gains'] and int(found[stamp][1])>0, 'gain source mismatch')
    print('Linked gain function source SHA-256',digest)


def main():
    data = arm_elf(EXE)
    arm_elf(ORT)
    require((SDK/'policy/policy.onnx').stat().st_size > 0, 'missing policy')
    deps = subprocess.check_output(['readelf', '--wide', '--dynamic', EXE],
                                   env=dict(os.environ, LC_ALL='C'), text=True)
    needed = set(re.findall(r'\(NEEDED\).*?\[([^]]+)\]', deps))
    for library in ('libonnxruntime.so.1', 'librclcpp.so', 'libdrdds__rosidl_typesupport_cpp.so'):
        require(library in needed, 'missing dynamic dependency ' + library)
    arm_elf(DRDDS_PREFIX/'lib/libdrdds__rosidl_typesupport_cpp.so')
    for kind, expected_count in [('msg', 20), ('srv', 1)]:
        paths = list((ROOT/'src/drdds'/kind).glob('*.' + kind))
        require(len(paths) == expected_count, 'unexpected number of ' + kind + ' definitions')
        for path in paths:
            installed = DRDDS_PREFIX/'share/drdds'/kind/path.name
            require(installed.is_file() and installed.read_bytes() == path.read_bytes(),
                    'missing or different installed interface ' + path.name)
    require('/third_party/onnxruntime/arm/lib/' in deps and '(RPATH)' in deps,
            'missing ONNX runtime RPATH')
    check_source()
    text = (SDK/'run_policy/s10_policy_runner.hpp').read_text()
    for key in ('kp', 'kd'):
        matches = re.findall(key + r'_ = Vec4f\s*\(([^()]*)\)', text)
        require(len(matches) == 1, 'expected one source definition of ' + key)
        vals = [float(x.strip().rstrip('fF')) for x in matches[0].split(',')]
        require(len(vals) == 4, 'unexpected parameter count')
        print('source',key, vals)
    print('PASS AArch64 ELF, ARM ONNX Runtime, 20 messages, 1 service, gain source identity')
    print('rl_deploy SHA-256', hashlib.sha256(data).hexdigest())


if __name__ == '__main__':
    main()

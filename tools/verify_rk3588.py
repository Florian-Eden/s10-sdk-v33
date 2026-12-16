#!/usr/bin/env python3
"""Check the ARM64 installation and compare the two gain arrays without running any node."""
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / 'src/S10_sdk_deploy'
EXE = ROOT / 'install/lib/s10_sdk_deploy/rl_deploy'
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


def read_gains(data):
    # Translate load addresses to file offsets. The program is never executed.
    phoff, = struct.unpack_from('<Q', data, 32)
    phsize, count = struct.unpack_from('<HH', data, 54)
    segments = []
    for i in range(count):
        kind, _, offset, addr, _, size = struct.unpack_from('<IIQQQQ', data, phoff + i * phsize)
        if kind == 1:
            segments.append((addr, addr + size, offset))
    # Ubuntu 20.04 (Foxy) ships readelf 2.34 without --demangle.
    env = dict(os.environ, LC_ALL='C')
    symbols = subprocess.check_output(['readelf', '--wide', '--syms', EXE], env=env)
    lines = subprocess.check_output(['c++filt'], input=symbols, env=env).decode('utf-8')
    values = {}
    for line in lines.splitlines():
        fields = line.split()
        if len(fields) != 8 or fields[7] not in ('s10::kp', 's10::kd'):
            continue
        require(fields[2:4] == ['16', 'OBJECT'], 'unexpected gain symbol size')
        address = int(fields[1], 16)
        key = fields[7][-2:]
        for start, end, offset in segments:
            if start <= address and address + 16 <= end:
                values[key] = data[offset + address - start:offset + address - start + 16]
                break
    require(set(values) == {'kp', 'kd'}, 'gain symbols missing, use the unstripped installed executable')
    return values


def main():
    data = arm_elf(EXE)
    arm_elf(ORT)
    require((SDK/'policy/policy.onnx').stat().st_size > 0, 'missing policy')
    deps = subprocess.check_output(['readelf', '--wide', '--dynamic', EXE],
                                   env=dict(os.environ, LC_ALL='C'), text=True)
    needed = set(re.findall(r'\(NEEDED\).*?\[([^]]+)\]', deps))
    for library in ('libonnxruntime.so.1', 'librclcpp.so', 'libdrdds__rosidl_typesupport_cpp.so'):
        require(library in needed, 'missing dynamic dependency ' + library)
    arm_elf(ROOT/'install/lib/libdrdds__rosidl_typesupport_cpp.so')
    for kind, expected_count in [('msg', 20), ('srv', 1)]:
        paths = list((ROOT/'src/drdds'/kind).glob('*.' + kind))
        require(len(paths) == expected_count, 'unexpected number of ' + kind + ' definitions')
        for path in paths:
            installed = ROOT/'install/share/drdds'/kind/path.name
            require(installed.is_file() and installed.read_bytes() == path.read_bytes(),
                    'missing or different installed interface ' + path.name)
    actual = read_gains(data)
    text = (SDK/'run_policy/s10_gains.def').read_text()
    for key in ('kp', 'kd'):
        matches = re.findall(r'S10_' + key.upper() + r'\s*\(([^()]*)\)', text)
        require(len(matches) == 1, 'expected one source definition of ' + key)
        vals = [float(x.strip().rstrip('fF')) for x in matches[0].split(',')]
        require(len(vals) == 4 and actual[key] == struct.pack('<4f', *vals), key + ' mismatch')
        print(key, vals)
    print('PASS AArch64 ELF, ARM ONNX Runtime, 20 messages, 1 service, installed kp/kd')
    print('rl_deploy SHA-256', hashlib.sha256(data).hexdigest())


if __name__ == '__main__':
    main()

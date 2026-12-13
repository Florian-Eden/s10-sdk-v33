"""Exercise the installed executable against upstream's headless MuJoCo node."""
import hashlib
import json
import os
from pathlib import Path
import pty
import signal
import socket
import subprocess
import sys
import time

if (socket.if_nameindex() != [(1, 'lo')] or
        os.readlink('/proc/self/ns/net') == os.environ['HOST_NET_NS']):
    raise RuntimeError('requires isolate.sh')

import numpy as np
import rclpy
from rclpy.serialization import serialize_message, deserialize_message
import drdds.msg
import drdds.srv

root, result, mode = sys.argv[1:]
root, result = Path(root).resolve(), Path(result).resolve()
src = root / 'src/S10_sdk_deploy'
prefix = root / 'install'
sys.path.insert(0, str(src / 'interface/robot/simulation'))
import mujoco_simulation_ros2 as sim

sim.USE_VIEWER = False
default = mode == 'default'
kp = np.tile([80, 80, 80, 0] if default else [81, 82, 83, 0], 4)
kd = np.tile([2, 2, 2, .8] if default else [2.1, 2.2, 2.3, .9], 4)


def verify_messages():
    assert Path(drdds.msg.__file__).resolve().is_relative_to(prefix)
    count = 0
    for path in sorted((root / 'src/drdds/msg').glob('*.msg')):
        cls = getattr(drdds.msg, path.stem)
        assert deserialize_message(serialize_message(cls()), cls) == cls()
        count += 1
    for path in sorted((root / 'src/drdds/srv').glob('*.srv')):
        srv = getattr(drdds.srv, path.stem)
        for cls in (srv.Request, srv.Response):
            assert deserialize_message(serialize_message(cls()), cls) == cls()
            count += 1
    assert count == 22
    print('CDR round trips', count, 'PASS', drdds.msg.__file__, flush=True)


class CheckNode(sim.MuJoCoSimulationNode):
    def __init__(self):
        super().__init__()
        self.frames = []

    def _cmd_callback(self, msg):
        super()._cmd_callback(msg)
        self.frames.append([self.timestamp, [[x.kp, x.position, x.kd, x.velocity, x.torque]
                                             for x in msg.data.joints_data]])


def main():
    verify_messages()
    rclpy.init()
    node = CheckNode()
    print('MuJoCo', sim.mujoco.__version__, sim.XML_PATH, 'dof', node.dof_num, flush=True)
    proof = root.parent / 'proof' / root.name
    install = json.loads((proof / ('full' if default else 'inc') / 'install.json').read_text())
    exe = 'lib/s10_sdk_deploy/rl_deploy'
    binary = proof / 'default/rl_deploy' if default else prefix / exe
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    assert digest == install[exe]
    print('rl_deploy sha256', digest, flush=True)
    master, slave = pty.openpty()
    with result.with_suffix('.node.log').open('w') as log:
        proc = subprocess.Popen(['stdbuf', '-oL', binary], stdin=slave,
                                stdout=log, stderr=subprocess.STDOUT, cwd=root)
    os.close(slave)
    stage, stable, ramps, step = 0, 0, [], 0
    start = time.monotonic()
    next_tick = start
    try:
        while time.monotonic() - start < 24:
            if proc.poll() is not None:
                raise RuntimeError(f'rl_deploy stopped early, rc {proc.returncode}')
            next_tick += sim.DT
            delay = next_tick - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            node._apply_joint_torque()
            sim.mujoco.mj_step(node.model, node.data)
            step += 1
            node.timestamp = step * sim.DT
            if step % 5 == 0:
                node._publish_robot_state(step)
            n = len(node.frames)
            rclpy.spin_once(node, timeout_sec=0)
            if len(node.frames) == n:
                continue
            _, a = node.frames[-1]
            a = np.asarray(a)
            assert a.shape == (16, 5) and np.isfinite(a).all()
            if stage == 0 and n > 40:
                os.write(master, b'z')
                stage = 1
            elif stage == 1 and a[0, 0] == 120:
                os.write(master, b'c')
                stage = 2
            elif stage == 2:
                if np.allclose(a[:, 2], kd * 1.5, atol=1e-5):
                    index = round((a[0, 0] / kp[0] - .2) * 150 / .8)
                    assert 0 <= index < 150
                    np.testing.assert_allclose(a[:, 0], kp * (.2 + .8 * index / 150), rtol=2e-6)
                    ramps.append(index)
                elif ramps:
                    np.testing.assert_allclose(a[:, 0], kp, rtol=2e-6)
                    np.testing.assert_allclose(a[:, 2], kd, rtol=2e-6)
                    stable += 1
                    if stable == 20:
                        print('steady joints', a[:4].tolist(), flush=True)
                        os.write(master, b'x')
                        stage = 3
            elif stage == 3 and a[0, 0] == 120:
                stage = 4
                break
    finally:
        if proc.poll() is None:
            proc.send_signal(signal.SIGINT)
            try:
                proc.wait(timeout=4)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        os.close(master)
        print('steps', step, 'frames', len(node.frames), 'stage', stage,
              'ramp', len(ramps), ramps[:2], ramps[-2:], 'steady', stable, 'exit', proc.returncode)
        result.write_text(json.dumps(node.frames, separators=(',', ':')))
        node.destroy_node()
        rclpy.shutdown()
    text = result.with_suffix('.node.log').read_text()
    for states in ['idle_state ------------> standup_state', 'standup_state ------------> rl_control',
                   'rl_control ------------> liedown_state']:
        assert states in text
    assert stage == 4 and stable == 20 and len(set(ramps)) >= 145
    assert ramps == sorted(ramps) and proc.returncode == 0
    print('PASS', mode)


if __name__ == '__main__':
    main()

# 山猫 S10 SDK 构建优化 · v33

[开源悬赏 2](https://developer.deeprobotics.cn/community/t/2-10-000-s10-sdk/337) 的完整 S10 工程、复现实验与仿真记录。仓库根目录就是 ROS 2 工作区，含 [drdds](src/drdds)、[S10_sdk_deploy](src/S10_sdk_deploy)、策略模型和上游随附的第三方依赖。**下载后直接构建，无需另取上游或应用补丁。** 仓库不含本项目构建出的对象、安装目录或编译缓存。

## RK3588 板端快速开始

ARM64 Ubuntu 20.04 + ROS 2 Foxy 用户可直接使用 [Foxy 构建命令](RK3588.md#ubuntu-2004-和-ros-2-foxy)。该组合已在 QEMU ARM64 环境中通过全量构建、真实改参增量和离线策略验证，见[核验记录](checks/arm64-foxy.txt)。

在已安装 ROS 2 Jazzy 和编译依赖的 ARM64 Ubuntu 24.04 上打开新终端。

```bash
git clone --depth 1 https://github.com/Florian-Eden/s10-sdk-v33.git
cd s10-sdk-v33
source /opt/ros/jazzy/setup.bash
JOBS=4 bash tools/build_rk3588.sh
python3 -B tools/verify_rk3588.py
```

[RK3588 编译说明](RK3588.md) 给出依赖、完整 colcon 命令、真实改参增量步骤和验证方法。构建选项为 `-DBUILD_PLATFORM=arm -DCMAKE_BUILD_TYPE=Release`，输出为 `install/lib/s10_sdk_deploy/rl_deploy`。校验脚本只读取文件，不启动程序。

## 源码和实验记录

基线为 [DeepRoboticsLab/sdk_deploy 的 aebe93a7](https://github.com/DeepRoboticsLab/sdk_deploy/tree/aebe93a7db39ecfec01af40ba269b8456b733d94)。[candidate.patch](candidate.patch) 保留 v33 相对上游的原始补丁，[首次发布的实验材料](https://github.com/Florian-Eden/s10-sdk-v33/tree/610f1d47b91c871e59342e2fedc20ceead582c1d) 仍可单独核验。许可见 [LICENSE](LICENSE) 和各第三方目录。下列性能数据来自 **x86_64 仿真环境**，RK3588 耗时需在同一台板上另测。

## x86_64 同机双包 colcon 结果

Ubuntu 22.04 x86_64，KVM 虚拟机，128 个逻辑 CPU，构建使用 48 路。两侧均使用 ROS 2 Humble、GCC/G++ 11.4、GNU ld 2.38、CMake 3.22.6、Ninja 1.10.1、Python 3.10.12、colcon-core 0.21.4 和 colcon-ros 0.5.0。Release，关闭 ccache。工作区在可执行的 tmpfs 上，系统页缓存自然保留，不为任一方预热。每对交换先后顺序。所有时间单位为秒。

| 轮次与先后 | 全量 A | v33 全量 | 增量 B | v33 增量 |
|---|---:|---:|---:|---:|
| 1 上游先 | 51.268397 | 3.364795 | 44.199199 | 0.383052 |
| 2 v33 先 | 50.786933 | 2.619289 | 40.047125 | 0.401646 |
| 3 上游先 | 51.287889 | 2.619163 | 40.002359 | 0.415889 |
| 4 v33 先 | 52.492867 | 2.721621 | 42.734295 | 0.402668 |
| 中位数 | 51.278143 | 2.670455 | 41.390710 | 0.402157 |

按两列中位数相除，全量用时占 **5.2078%**，增量占 **0.9716%**。每一对都低于各自的 20% 与 10% 门槛。这里只报告 x86 仿真环境的复测结果。仍需在同一台目标机器人上复测并由主办方验收。

## 无需 ROS 的离线核验

从此目录运行，要求 Python 3.10+ 和 GNU coreutils。

```bash
sha256sum --quiet -c SHA256SUMS
python3 -B check_records.py
```

[records.zip](records.zip) 保存 4 对共 16 次命令的计时、完整 colcon 控制台日志、执行清单、源参数 diff 和安装文件哈希。工作区、依赖及项目的本地绝对路径分别替换为 `/run`、`/deps`、`/project`。按 `03-v33/inc/colcon.log`、`03-v33/inc/executed.tsv`、`03-v33/gains.diff` 这样的路径查阅。脚本还会对比 501 个生成文件的哈希、833 个导出符号、575 个安装路径、39 项 ROS 节点行为以及四段实测关节序列。`time.json` 中 `wall_ns` 是外部进程墙钟时间，colcon 自报的 Summary 不包含全部启动时间。

## 在 x86_64 上从源码复测并运行仿真

1. 在干净的 Ubuntu 22.04 x86_64 开发环境安装 ROS 2 Humble（含 Fast DDS、ament、rosidl、rclpy、rclcpp、常用接口、Python 与 Rust 消息生成器）、colcon 的 ROS/CMake 扩展、GCC 11、binutils、CMake、Ninja、Git、tar、iproute2、util-linux、Python 3.10 开发头、libelf-dev、libjsoncpp-dev。实测用的是 ROS 2 Humble 2026-09-14 Jammy amd64 二进制发行包。不同发行包附带的生成器可能改变构建工作量。MuJoCo 需要可用的本地 CPU 指令集，可按本机指令集从源码构建。隔离测试要求允许非特权用户创建 user、network 和 IPC 命名空间。
2. 从本目录运行以下命令。在独立 Python 目录安装仿真依赖。如已安装对应版本，可跳过 pip 命令与 `S10_SIM_PATH` 设置。首次下载依赖和上游源码需要网络，正式构建和仿真不需要联网。上游目录和输出目录应独立于当前仓库。

```bash
set -eo pipefail
kit="$PWD"
work=$(mktemp -d)
git clone https://github.com/DeepRoboticsLab/sdk_deploy.git "$work/upstream"
git -C "$work/upstream" rev-parse --verify 'aebe93a7db39ecfec01af40ba269b8456b733d94^{commit}'
source /opt/ros/humble/setup.bash
python3 -m pip install --target "$work/sim" numpy==1.26.4 scipy==1.15.3 mujoco==3.3.7
export S10_SIM_PATH="$work/sim"
chmod +x "$kit/colcon_s10.sh"
unset CFLAGS CXXFLAGS LDFLAGS COLCON_DEFAULTS_FILE COLCON_EXTENSION_BLOCKLIST
unset CMAKE_C_COMPILER_LAUNCHER CMAKE_CXX_COMPILER_LAUNCHER
python3 -B "$kit/reproduce.py" "$work/upstream" "$work/run" --pairs 4 --jobs 48 --simulate
```

先从空白 shell 进入本目录，确保没有 colcon 自定义配置。可设 `TMPDIR` 为有足够空间且允许执行的 tmpfs，再运行 `mktemp -d`。先检查 1 对时用 `--pairs 1`。增加复测时选择新的输出目录，脚本拒绝覆盖已有目录。48 路是本机对照配置，调整 `--jobs` 会同时影响两侧。模拟测试在计时结束后进行，隔离失败时终止。仿真仅使用本地回环。若需复跑四对中的第三对仿真，保留构建目录，执行 `bash checks/simulate.sh "$work/run" 03-`。单对试跑的前缀为 `01-`。

3. 在 `$work/run/proof` 查看逐轮结果。每轮先用 `git archive` 从固定提交导出 `src/drdds` 和 `src/S10_sdk_deploy`，只对 v33 应用补丁。两边都从仅有 `src` 的目录调用仓库外同一个 [colcon_s10.sh](colcon_s10.sh)。计时包含该脚本的清单检查、启动 colcon、发现、两包配置、编译、链接和安装。源码准备、编辑、等待文件时间戳跨秒、哈希核验和仿真均在计时外。包按依赖顺序构建，Ninja 并行度由环境控制。

```bash
export CC=/usr/bin/gcc CXX=/usr/bin/g++ CMAKE_GENERATOR=Ninja
export CCACHE_DISABLE=1 CMAKE_BUILD_PARALLEL_LEVEL=48 MAKEFLAGS=-j48
cd "$work/run/03-v33"
"$kit/colcon_s10.sh"
```

最后一行展示后续手动重建入口。不同于复测脚本，直接在已有目录执行会使用当前构建状态。脚本最终调用的命令如下。

```bash
colcon --log-base "$PWD/log" build --base-paths src/drdds src/S10_sdk_deploy \
  --packages-up-to s10_sdk_deploy --executor sequential --merge-install \
  --event-handlers console_direct+ --cmake-args -G Ninja -DBUILD_PLATFORM=x86 \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DS10_BUILD_DRDDS=ON
```

`S10_BUILD_DRDDS` 是补丁提供的选项，上游忽略此变量。两侧同样显式选择两个包。清单固定且没有用户覆盖时，入口只在本次调用屏蔽七项针对 Python 源码包的 colcon 扩展。两个包都是 ament_cmake 包，CMake 仍生成、编译和安装 Python 绑定。改动清单或设置用户覆盖后，入口保留默认扩展选择。

## 改了什么

- 把策略、通信、状态机和输入处理分拆为独立编译单元，限制重型 ROS C++ 头的传播。在满足条件的 Linux x86 Humble 上走原生 rcl 通信路径，保留上层 ROS 接口。共享本次构建的编译器探测结果，分组编译生成文件，安排 SDK 和消息生成并行。保留 20 条消息、1 项服务和上游模型。
- 每次干净构建都从源码链接程序。只改增益时，数据构建工具解析新常量，校验刚链接的 ELF 布局，把数据写入两个互不重叠的只读区，原子替换后安装。参数变化不改变链接时的 build ID，识别不同参数的程序请用 SHA-256。仅在本次测试的 x86 配置上验证了这种构建路径。
- 上游修改 `src/S10_sdk_deploy/run_policy/s10_policy_runner.hpp` 中的两个 Vec4f，v33 修改同目录的 `s10_gains.def`。两边均把 kp 从 `[80,80,80,0]` 改为 `[81,82,83,0]`，kd 从 `[2,2,2,0.8]` 改为 `[2.1,2.2,2.3,0.9]`，保留各自构建目录再执行同一条命令。原版重编 `main.cpp.o` 并链接，v33 无 C++ 对象重编，重建并安装 `rl_deploy`。复现脚本验证新旧安装程序，除两组 16 字节数组外其余字节相同。
- 在同一批计时的第三对上，两边各运行默认和改参后的程序。只启用隔离回环，使用上游 MuJoCo 场景、策略模型和实际 ROS 消息，检查 22 次 CDR 往返、节点参数服务、状态切换、16 关节的 150 帧过渡和 20 帧稳态。ARM64 交叉编译核验见 [RK3588 说明](RK3588.md)。待协测项目包括目标板上原版和 v33 的同条件构建、设备通信和实际策略增益生效。

## x86_64 可选的独立开发命令

在另一份独立干净双包目录中应用相同补丁，配置相同 ROS 环境并安装 mold。设置 `CFLAGS="-pipe -fuse-ld=mold -Wl,--no-fork,--threads=1"`、`CXXFLAGS="$CFLAGS"` 并导出，再执行 `src/S10_sdk_deploy/scripts/build_s10.sh`。本机使用 `-B` 指向 mold 的 ld 目录。改动上述 `s10_gains.def` 后再执行相同入口。此入口使用自己的 Ninja 构建图和随安装更新的 `s10_gains.bin`，不要与 colcon 共用构建目录。独立六轮中位为全量 0.934841 秒、增量 2.989234 毫秒。`records.zip` 中 `separate-cli.log` 每行按 v32、v33 排列，时间分列为全量秒和增量毫秒。这一组仅用于开发性能参考，未用来计算上面的悬赏比例。

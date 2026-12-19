# 山猫 S10 SDK · Pure129 完整工程

本分支是[开源悬赏 2](https://developer.deeprobotics.cn/community/t/2-10-000-s10-sdk/337) 的更新版，关联[原申请及板端反馈](https://developer.deeprobotics.cn/community/t/2-s10-sdk-v33/391/4)。主分支保留 v33。这里包含完整的两个包、原版模型和 ARM 版 ONNX Runtime。下载后直接在本目录编译，无需再打补丁。

**本地结果为 x86_64 主机上的 ARM64 交叉编译。** 尚待云深处在同一台山猫上复测。v33 报告的 9 分钟缺少同轮原版基线和分段日志，未用于计算本版比例。

|完整 colcon 墙钟中位数|上游|Pure129|占上游|原帖要求|
|---|---:|---:|---:|---:|
|干净全量|81.470161 s|14.491162 s|17.7871%|≤ 20%|
|仅改原始 kp、kd 后增量|56.673529 s|1.213745 s|2.1416%|≤ 10%|

## 在 RK3588 上构建

使用已装好 ROS 2 Jazzy 及上游包依赖的 Ubuntu 24.04 ARM64 开发环境，另需 Git、colcon、ament、CMake、Ninja、Python 3.12 开发头、binutils、C++ 标准库及编译器。打开新终端，仅加载系统 ROS。请使用不含空格的目录。命令只编译、安装和读取文件，不启动机器人节点。

如果板上已有 clang-14、clang++-14 和 ld.lld-14，可以使用以下命令。先根据可用内存选择并行数。这里给出四路示例。

```bash
git clone --depth 1 -b pure129 https://github.com/Florian-Eden/s10-sdk-v33.git s10-pure129
cd s10-pure129
source /opt/ros/jazzy/setup.bash
export S10_TOOLCHAIN=clang14 JOBS=4
bash tools/build_rk3588.sh
python3 -B tools/verify_rk3588.py
```

已下载压缩包时从进入解压目录、加载 ROS 环境开始。若只有系统 GCC，可在另一份干净工程中使用 `export S10_TOOLCHAIN=gcc JOBS=4` 后执行相同两条命令。GCC 和其他并行度须各自测量原版。16 路模块路径只用于资源充足且具备对应 Clang 环境的机器。原始全量和增量对照均为 16 路，不能推算 4 路耗时。

驱动脚本只在当前进程调整工具链和选项。构建命令包含 `-DBUILD_PLATFORM=arm -DCMAKE_BUILD_TYPE=Release -DS10_SPLIT_GAINS=ON -GNinja -DS10_JAZZY_JOINT=ON`，见 [tools/build_rk3588.sh](tools/build_rk3588.sh)。必须让两个包从干净目录共同构建。上次构建使用过其他编译器、生成器或选项时请使用新副本。

## 同机测量原版和本版

固定工具链和并行数，预留四份工程及构建的空间。以下命令仅在指定的新目录中创建副本。它从本分支完整工程反向应用 [build-only.patch](build-only.patch) 恢复上游，以两份 SHA-256 清单校验全部源码，再按上游、本版、本版、上游顺序构建。每份独立创建空构建目录，禁用 ccache。修改仅在副本中进行。所有目录、完整命令、两次日志、增益差异和程序摘要保留在输出目录。请保留失败的原始日志。

```bash
source /opt/ros/jazzy/setup.bash
export S10_TOOLCHAIN=clang14 JOBS=4
python3 -B tools/compare.py ../s10-pure129-test
```

在要使用本次 16 路配置的 ARM64 主机上，改用 `export S10_TOOLCHAIN=clang14 JOBS=16`。同次比较对两方使用相同参数。每次计时从启动 colcon 至退出，包含配置、消息生成、编译、链接和安装。校验、编辑及另行运行的测试在计时外。增量保留各自的 build、install、log 和本轮模块缓存。报告时请附板型、系统与 ROS 版本、CMake 和编译器版本、并行数、各工作区的 proof 目录及 all.json。

### 只用策略模型做离线检查

对照完成后，在同一终端执行。探针对两种增益分别链接刚编译的对象，使用固定输入运行原始 ONNX 模型，核对 181 帧 × 16 个关节。探针不初始化 ROS，不创建机器人控制接口。不要直接启动 rl_deploy 进行本测试。

```bash
cd ../s10-pure129-test/2-pure129
python3 -B tools/verify_rk3588.py
bash tools/probe.sh
```

也可在一份未构建的 Pure129 副本里先运行 `python3 -B tools/measure_pair.py pure129`，再运行 `bash tools/probe.sh`。前一条会在该副本内真实修改源文件并保留改动。测试结束后仍是测试参数，请勿用于实机控制。

## 改动与复核

- [上游固定版本 aebe93a7](https://github.com/DeepRoboticsLab/sdk_deploy/tree/aebe93a7db39ecfec01af40ba269b8456b733d94) 的两个包共 4,463 个文件。只改两个 CMakeLists.txt，增加 16 个构建辅助文件。保留业务源码、Eigen、JSON、ONNX Runtime、模型、20 个消息和 1 个服务。用 [源文件清单](records/upstream.sha256) 和 [本版清单](records/pure129.sha256) 逐项核验。
- 联合安排两包的构建图，在本轮配置期间并行准备头文件和部分对象。构建时从原始输入生成编译单元，拆出两条增益语句，分组实例化原始 ROS 模板。SDK 中的原始头文件保留，生成输入可还原。无预制对象、预编译头或模块缓存。编译器、依赖或指令不符时会走常规构建分支。部分并行路径要求 CMake 3.28.3、Clang 14.0.0 及 rclcpp 28.1.23。其他包版本的结果请单列。
- 唯一改参文件为 `src/S10_sdk_deploy/run_policy/s10_policy_runner.hpp`。[两行差异](records/widefast1/kp-kd.diff) 将 kp 从 80/80/80/0 改为 81/82/83/0，kd 从 2/2/2/0.8 改为 2.1/2.2/2.3/0.9。上游重编 main.cpp.o，本版重编 gains.cpp.o，二者都重新链接并安装。
- 只复核已发布数据可在仓库根目录运行 `sha256sum -c SHA256SUMS` 和 `python3 -B tools/check_records.py`，无需板卡和 ROS。见 [测量与功能证据](MEASUREMENTS.md)。

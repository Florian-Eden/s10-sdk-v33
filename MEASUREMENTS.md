# 可复核的构建和离线测试记录

## 测量条件

原始上游 aebe93a7db39ecfec01af40ba269b8456b733d94。环境为同一台 x86_64 主机，Ubuntu 24.04、ROS 2 Jazzy ARM64 目标库、rclcpp 28.1.23、Clang 14.0.0、单线程 LLD 14、CMake 3.28.3、Ninja 16 路和 Release -O3。原版和本版均禁用 ccache，各全量开始时 build、install、log 与 Clang 模块缓存均不存在。系统文件页缓存自然保留。原版、前一轮本地方案 Pure115 与 Pure129 分别测两次。完整进程的墙钟时间包括配置、生成、对象编译、链接和安装。两组比例以各自中位数计算。

|顺序和记录|方案|干净全量秒|改参增量秒|
|---|---|---:|---:|
|[up81](records/up81)|上游|78.855827|56.122933|
|[wideprev1](records/wideprev1)|Pure115|13.945364|1.244173|
|[widefast1](records/widefast1)|Pure129|14.401251|1.185416|
|[widefast2](records/widefast2)|Pure129|14.581073|1.242074|
|[wideprev2](records/wideprev2)|Pure115|15.429739|1.257769|
|[up82](records/up82)|上游|84.084494|57.224125|

Pure129 全量为上游的 17.7871%，改参为 2.1416%。以前两份 Pure129 中的较慢值和上游的较快值计算，则分别为 18.4908% 和 2.2131%。相对 Pure115，全量一轮较慢一轮较快。两次测量不能确认板端收益或排名。另有交付前的 4 路交叉构建与策略验证，只用来检查兼容性，未计入上表。

## 交叉环境的原始命令

交叉工作区固定挂在 /ws，/arm 为 Jazzy ARM64 系统根，/tc 为配套 GCC 交叉工具链，/ws/llvm 下为 Clang 及 LLD。两方使用相同的 [交叉编译器驱动](records/cross-driver) 和目标库。此段说明实测环境，板端原生复测请用 [README](README.md) 的命令。Python 开发头在板上使用 /usr/include/python3.12。

```bash
export CMAKE_BUILD_PARALLEL_LEVEL=16 MAKEFLAGS=-j16 CCACHE_DISABLE=1
export CXXFLAGS='-pipe -fmodules -fcxx-modules -fno-implicit-module-maps -fimplicit-modules -fmodules-cache-path=/ws/build/clang-cache'
colcon build --base-paths src/drdds src/S10_sdk_deploy --packages-up-to s10_sdk_deploy \
  --executor sequential --merge-install --event-handlers console_direct+ --cmake-args \
  -DBUILD_PLATFORM=arm -DCMAKE_BUILD_TYPE=Release \
  -DPython3_LIBRARY=/usr/lib/aarch64-linux-gnu/libpython3.12.so \
  -DPython3_INCLUDE_DIR=/arm/usr/include/python3.12 -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DS10_SPLIT_GAINS=ON -GNinja -DS10_JAZZY_JOINT=ON
```

每个目录有 full、inc 两次 time.json、snapshot.json、Ninja 日志和两次完整控制台日志。原版无视专用于本方案的 CMake 变量，保留其原始构建图。所有生成代码在计时内产生。原版 219 个对象，本版 51 个对象，合并编译和模板实例化改变编译单元的数量。运行 [tools/check_records.py](tools/check_records.py) 会重新核对输入、计时边界、对象的摘要和写入时间、增量任务、链接及策略输出。

- [头文件和对象复用核对](records/account.log) 与 [编译器、链接器核对](records/compiler-proof.log)
- [全部样本时序](records/timeline.html) 可下载离线打开，[分段数据](records/phases.log) 和 [主机负载](records/conditions.log)
- [安装差异](records/install.log) 与 [动态依赖](records/audit-link.log)。各有 620 个安装路径，核对权限、接口、动态依赖和导出。构建方式改变了可执行文件、部分共享库字节和安装清单的顺序。
- [源码还原和实际改参](records/verify.log) 与 [失效及恢复检查](records/audit-guard.log)。当头文件变动、预编译头损坏、消息或安装规则发生变化时，检查诊断和重新生成。
- [构建前后输入清单](records/pure129.sha256) 覆盖默认源码。改动见 [kp-kd.diff](records/widefast2/kp-kd.diff)。

## 离线结果和待测项目

在隔离的 ARM64 QEMU 环境验证原模型。6 个工作区各测试两种参数，每次 150 帧过渡、30 帧稳态和 1 帧重入。所有同参数 CSV 与上游相同。稳态 kp 为 81、82、83、0，kd 为 2.1、2.2、2.3、0.9。与默认参数相比，位置、速度和前馈最大差为 0。见 [实际逐帧数据](records/widefast1/changed.csv) 和 [模型检查](records/audit-model.log)。

[完整进程回环](records/audit-loop.log) 覆盖默认、改参和稳态帧。[消息及服务序列化](records/audit-cdr.log) 按字段检查，记录了对齐填充等原始字节差异。[DDS 输入测试](records/audit-dds.log) 使用测得的硬件和订阅对象。[两轮服务检查](records/audit-rounds.log) 每组每轮 108 项，原始结果见 [首轮](records/audit-service.log) 和 [复测](records/audit-repeat.log)。

尚待在同一台 S10 上验证系统依赖版本、板端两组基线、两组优化耗时和内存峰值，并由测试方核对必要功能及改参后的实际推理。没有连接或控制真实设备。

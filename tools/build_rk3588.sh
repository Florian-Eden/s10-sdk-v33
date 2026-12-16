#!/usr/bin/env bash
# Run on a native ARM64 Ubuntu host. Build only. Never start the robot node.
set -eo pipefail
cd "$(dirname "$0")/.."
if [ "$#" -ne 0 ]; then
    echo 'Usage: JOBS=4 bash tools/build_rk3588.sh' >&2
    exit 2
fi
case "$(uname -m)" in
    aarch64|arm64) ;;
    *) echo 'This entry requires an ARM64 userland. For x86 simulation see README.md.' >&2; exit 2 ;;
esac
if [ -z "${ROS_DISTRO:-}" ]; then
    if [ -r /opt/ros/jazzy/setup.bash ]; then
        source /opt/ros/jazzy/setup.bash
    else
        echo 'Source the installed ROS 2 setup.bash first.' >&2
        exit 2
    fi
fi
set -u
[ "${ROS_VERSION:-}" = 2 ] || { echo 'ROS 2 is required.' >&2; exit 2; }
jobs=${JOBS:-4}
[[ "$jobs" =~ ^[1-9][0-9]*$ ]] || { echo 'JOBS must be a positive integer.' >&2; exit 2; }
for tool in colcon cmake make aarch64-linux-gnu-gcc aarch64-linux-gnu-g++; do
    command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 2; }
done
for path in src/drdds/package.xml src/S10_sdk_deploy/package.xml \
            src/S10_sdk_deploy/third_party/onnxruntime/arm/lib/libonnxruntime.so \
            src/S10_sdk_deploy/policy/policy.onnx; do
    [ -s "$path" ] || { echo "Missing $path" >&2; exit 2; }
done
for cache in build/{drdds,s10_sdk_deploy}/CMakeCache.txt; do
    if [ -f "$cache" ] && ! grep -Eq '^BUILD_PLATFORM:[^=]+=arm$' "$cache"; then
        echo "Foreign build cache at $cache. Use a fresh checkout for ARM." >&2
        exit 2
    fi
done
export CMAKE_BUILD_PARALLEL_LEVEL="$jobs" MAKEFLAGS="-j$jobs" CCACHE_DISABLE=1
exec colcon build --base-paths src/drdds src/S10_sdk_deploy \
    --packages-up-to s10_sdk_deploy --executor sequential --merge-install \
    --event-handlers console_direct+ \
    --cmake-args -DBUILD_PLATFORM=arm -DCMAKE_BUILD_TYPE=Release

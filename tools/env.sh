# Source from the workspace root after loading /opt/ros/jazzy/setup.bash.
[[ "${ROS_DISTRO:-}" == jazzy ]] || { echo 'Source the ROS 2 Jazzy environment first' >&2; exit 2; }
[[ "$PWD" != *[[:space:]]* ]] || { echo 'Use a workspace path without whitespace' >&2; exit 2; }
j=${JOBS:-16}
[[ "$j" =~ ^(4|8|16)$ ]] || { echo 'JOBS must be 4, 8 or 16' >&2;exit 2; }
export CMAKE_BUILD_PARALLEL_LEVEL="$j" MAKEFLAGS="-j$j" CCACHE_DISABLE=1
export PYTHONDONTWRITEBYTECODE=1 PYTHONNOUSERSITE=1 PYTHONHASHSEED=1
export CXXFLAGS=-pipe LDFLAGS='' CFLAGS=''
case "${S10_TOOLCHAIN:-clang14}" in
 clang14)
   [[ "$(uname -m)" == aarch64 ]] || { echo 'The native driver requires ARM64' >&2;exit 2; }
   for c in clang-14 clang++-14 ld.lld-14;do command -v "$c" >/dev/null || { echo "Missing $c" >&2;exit 2; };done
   export PATH="$PWD/tools/native:$PATH"
   export CC=aarch64-linux-gnu-gcc CXX=aarch64-linux-gnu-g++
   ;;
 gcc)
   [[ "$(uname -m)" == aarch64 ]] || { echo 'The native driver requires ARM64' >&2;exit 2; }
   export CC=gcc CXX=g++
   ;;
 cross)
   # Only for a configured ARM64 cross environment. It supplies CC, CXX, sysroot and linker.
   : "${CC:?}" "${CXX:?}"
   [[ "$("$CXX" -dumpmachine)" == aarch64* ]] || exit 2
   ;;
 *) echo 'Unknown S10_TOOLCHAIN' >&2;exit 2;;
esac
if [[ "${S10_TOOLCHAIN:-clang14}" != gcc && "$j" = 16 ]];then
 export CXXFLAGS="-pipe -fmodules -fcxx-modules -fno-implicit-module-maps -fimplicit-modules -fmodules-cache-path=$PWD/build/clang-cache"
fi

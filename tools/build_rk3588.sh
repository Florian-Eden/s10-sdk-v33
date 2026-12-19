#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/env.sh
for c in "$CC" "$CXX" cmake colcon ninja;do command -v "$c" >/dev/null || { echo "Missing $c" >&2;exit 2; };done
inc=/usr/include/python3.12
if [[ "${S10_TOOLCHAIN:-clang14}" == cross ]];then inc=/arm/usr/include/python3.12;fi
test -f "$inc/Python.h" || { echo "Missing $inc/Python.h" >&2;exit 2; }
args=(colcon build --base-paths src/drdds src/S10_sdk_deploy
      --packages-up-to s10_sdk_deploy --executor sequential --merge-install
      --event-handlers console_direct+ --cmake-args
      -DBUILD_PLATFORM=arm -DCMAKE_BUILD_TYPE=Release
      -DPython3_LIBRARY=/usr/lib/aarch64-linux-gnu/libpython3.12.so
      "-DPython3_INCLUDE_DIR=$inc" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
      -DS10_SPLIT_GAINS=ON -GNinja -DS10_JAZZY_JOINT=ON)
"$CXX" --version |head -1
printf '%q ' "${args[@]}";echo
python3 -B - "${args[@]}" <<'PY'
import subprocess,sys,time
t=time.monotonic()
r=subprocess.run(sys.argv[1:])
print('COLCON WALL SECONDS %.6f STATUS %d'%(time.monotonic()-t,r.returncode))
sys.exit(r.returncode)
PY

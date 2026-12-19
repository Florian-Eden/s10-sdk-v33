#!/bin/bash
# Exercise only the policy with synthetic inputs. Does not start ROS or any device driver.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/env.sh
src="$PWD/src/S10_sdk_deploy"
lib="$src/third_party/onnxruntime/arm"
base="$PWD/build/drdds/s10"
gain="$base/CMakeFiles/s10_main.dir/gains.cpp.o"
test -f "$gain";test -f proof/default.o
"$CXX" -std=gnu++17 -DNDEBUG -O3 -fPIC -I"$base" -I"$src/run_policy" -I"$src/include/types" \
 -I"$src/include/utils" -I"$src/third_party/eigen" -I"$lib/include" -c tools/policy-probe.cpp -o proof/probe.o
for variant in default changed;do
 g=proof/default.o
 if test "$variant" = changed;then g="$gain";fi
 "$CXX" proof/probe.o "$g" -L"$lib/lib" -Wl,-rpath,"$lib/lib" -lonnxruntime -lpthread -o "proof/run-$variant"
 if [[ "${S10_TOOLCHAIN:-clang14}" != cross ]];then
   "proof/run-$variant" "$src/policy/policy.onnx" "$variant" >"proof/$variant.csv"
 fi
done
if [[ "${S10_TOOLCHAIN:-clang14}" != cross ]];then python3 -B tools/check-policy.py proof;fi

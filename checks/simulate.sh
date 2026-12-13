#!/bin/bash
# Never run the application outside the isolated network and IPC namespaces.
set -eo pipefail
h=$(cd "$(dirname "$0")" && pwd)
d=$(realpath "$1")
pair=$2
[[ "$pair" =~ ^0[1-4]-$ ]] || exit 2
o=$(mktemp -d "$d/proof/tests.XXXXXXXX")
echo "Test output $o"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 S10_PARAMETER_EDGES=1
unset PYTHONOPTIMIZE
if [ -n "$S10_SIM_PATH" ]; then export PYTHONPATH="$S10_SIM_PATH:$PYTHONPATH"; fi
for arm in base v33; do (
    w="$d/$pair$arm"
    cd "$w"
    source install/setup.bash
    ldd -r install/lib/s10_sdk_deploy/rl_deploy > "$o/$arm.ldd" 2>&1
    if grep -E 'not found|undefined symbol' "$o/$arm.ldd"; then exit 1; fi
    bash "$h/isolate.sh" python3 -Bu "$h/graph.py" "$o/$arm-graph.json" > "$o/$arm-graph.log" 2>&1 || {
        tail -12 "$o/$arm-graph.log"
        exit 1
    }
    for mode in default changed; do
        id=$arm-$mode
        bash "$h/isolate.sh" python3 -Bu "$h/mujoco_check.py" "$w" "$o/$id.json" "$mode" >"$o/$id.log" 2>&1 || {
            tail -12 "$o/$id.log"
            exit 1
        }
        echo "$id"
        tail -2 "$o/$id.log"
    done
); done
python3 -B "$h/compare_graph.py" "$o/base-graph.json" "$o/v33-graph.json"

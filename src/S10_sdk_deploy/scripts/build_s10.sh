#!/bin/sh
# Run from a workspace containing src/S10_sdk_deploy and src/drdds.
set -eu
b=build/s10_sdk_deploy
n=${CMAKE_BUILD_PARALLEL_LEVEL:-16}
entry=src/S10_sdk_deploy/scripts
# Foreground tuning for the full workspace. Rebuild once, then monitor
# all compiler dependencies, other targets, and the installation. Send
# one "build" line per edit. STALE ends the session after other changes.
if [ "$#" -eq 1 ] && [ "$1" = "--workspace-session" ]; then
  python3 -S "$entry/graph.py" "$n" --build >&2
  exec "$b/sdk" --workspace-session
fi
# Guard a tuning session with kernel notifications on all SDK inputs.
# STALE closes the session. Re-open it to process other source edits.
if [ "$#" -eq 1 ] && [ "$1" = "--sdk-session" ]; then
  python3 -S "$entry/graph.py" "$n" --build >&2
  exec "$b/sdk" --sdk-session
fi
# Start a foreground gain-only build session after a complete workspace
# build. Close stdin to exit. Normal invocations still use the full graph.
if [ "$#" -eq 1 ] && [ "$1" = "--gain-session" ]; then
  "$0" >&2
  exec "$b/sdk" --session
fi
if [ "$#" -eq 1 ] && [ "$1" = "--sdk" ]; then
  if [ -x "$b/sdk" ]; then exec "$b/sdk"; fi
  set --
fi
if [ ! -f "$b/s10.ninja" ]; then
  if [ "$#" -eq 0 ]; then
    exec python3 -S "$entry/graph.py" "$n" --build
  fi
  python3 "$entry/graph.py" "$n"
fi
if [ "$#" -eq 0 ] && [ -x "$b/sdk" ] && [ -f "$b/workspace.inputs" ]; then
  exec "$b/sdk" --workspace "$n"
fi
exec ninja -j "$n" -f "$b/s10.ninja" "$@"

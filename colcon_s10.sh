#!/bin/sh
# Explicit Linux/x86 Release build of the two S10 ament_cmake packages.
# Neither source package is a Python distribution. drdds' CMake rules
# still generate, compile and install all Python messages and extensions.
set -eu
if [ "$#" -ne 0 ]; then
    echo 'Run colcon_s10.sh without arguments from the two-package workspace' >&2
    exit 2
fi
# Do not restrict discovery after a manifest change or in the presence
# of user overrides. This setting is scoped to this one colcon command.
if [ -z "${COLCON_EXTENSION_BLOCKLIST+x}" ] &&
   [ -z "${COLCON_DEFAULTS_FILE+x}" ] && [ ! -e colcon.meta ] &&
   [ ! -e "${COLCON_HOME:-${HOME:-/nonexistent}/.colcon}/defaults.yaml" ] &&
   sha256sum --check --status <<'MANIFESTS'
15a823ad0d303830118b79076c6b61b36b0b4d424f5730dbfc147168b87f4170  src/drdds/package.xml
a2338eadba43bf3e993a54e70d9ecd505a55370cfecd32fe18ea8e0abdba41a9  src/S10_sdk_deploy/package.xml
MANIFESTS
then
    export COLCON_EXTENSION_BLOCKLIST=colcon_core.package_augmentation.python_setup_py:colcon_core.package_identification.python_setup_py:colcon_core.package_augmentation.ros_ament_python:colcon_core.package_augmentation.python:colcon_core.package_identification.python:colcon_core.task.build.python:colcon_core.task.build.ros.ament_python
fi
exec colcon --log-base "$PWD/log" build --base-paths src/drdds src/S10_sdk_deploy \
    --packages-up-to s10_sdk_deploy --executor sequential --merge-install \
    --event-handlers console_direct+ --cmake-args -G Ninja -DBUILD_PLATFORM=x86 \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DS10_BUILD_DRDDS=ON

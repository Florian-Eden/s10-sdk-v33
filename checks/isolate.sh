#!/bin/bash
# Fail closed. No ROS process may run in the host network namespace.
set -eo pipefail
export ROS_LOCALHOST_ONLY=1 ROS_DOMAIN_ID=57 RMW_IMPLEMENTATION=rmw_fastrtps_cpp
export FASTRTPS_DEFAULT_PROFILES_FILE="$(realpath "$(dirname "$0")/loopback.xml")"
export FASTDDS_DEFAULT_PROFILES_FILE="$FASTRTPS_DEFAULT_PROFILES_FILE"
export HOST_NET_NS=$(readlink /proc/self/ns/net)
exec unshare --user --map-root-user --net --ipc bash -ec '
  test "$(readlink /proc/self/ns/net)" != "$HOST_NET_NS"
  /usr/sbin/ip link set lo up
  test "$(/usr/sbin/ip -o link show | cut -d " " -f2)" = "lo:"
  test -z "$(/usr/sbin/ip route show default)"
  echo "isolated $(readlink /proc/self/ns/net) / $(readlink /proc/self/ns/ipc)"
  /usr/sbin/ip -brief address
  exec "$@"
' offline "$@"

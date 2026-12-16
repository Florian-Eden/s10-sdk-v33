# Leave the heavy policy and state targets independent. Group small sources
# with shared includes to free workers as the generated bindings arrive.
set_target_properties(s10_core s10_transport interface PROPERTIES
  UNITY_BUILD ON UNITY_BUILD_MODE GROUP)
set(q "${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel")
set_source_files_properties("${q}/subscribe_imu.cpp" "${q}/subscribe_battery.cpp"
  "${q}/subscribe_joints.cpp" PROPERTIES UNITY_GROUP sensors)
set_source_files_properties("${q}/subscribe_steer.cpp" "${q}/joint_commands.cpp"
  PROPERTIES UNITY_GROUP commands)
set_source_files_properties("${_s10_rcl}/publisher.cpp" "${_s10_rcl}/bindings.cpp"
  PROPERTIES UNITY_GROUP publishing)
set_source_files_properties("${_s10_rcl}/subscription.cpp" "${_s10_rcl}/node.cpp"
  PROPERTIES UNITY_GROUP receiving)
set_source_files_properties("${_s10_rcl}/events.cpp" "${_s10_rcl}/services.cpp"
  PROPERTIES UNITY_GROUP services)
set_source_files_properties("${q}/dds_hardware.cpp" "${q}/s10_hardware.cpp"
  PROPERTIES UNITY_GROUP hardware)
set_source_files_properties("${q}/udp_server.cpp" "${q}/udp_receive.cpp"
  PROPERTIES UNITY_GROUP udp)
set_source_files_properties("${q}/idle.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/state_machine/parameters/s10_control_parameters.cpp"
  PROPERTIES UNITY_GROUP defaults)
set_source_files_properties("${THIRD_PARTY}/gamepad/src/retroid_gamepad.cpp"
  "${THIRD_PARTY}/gamepad/src/skydroid_gamepad.cpp" TARGET_DIRECTORY interface
  PROPERTIES UNITY_GROUP pads)

# With few compiler slots, amortize front-end work over larger groups.
if("$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[1-8]$")
  set_target_properties(s10_core s10_transport interface PROPERTIES
    UNITY_BUILD_MODE BATCH UNITY_BUILD_BATCH_SIZE 7)
  # Its JSON integer helper conflicts with a ROS-local name in parameters.cpp.
  set_source_files_properties(interface/s10/gamepad_json.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
endif()

# Keep the same translation units and flags in both build graphs.
# Schedule the independent controller archive beside the first SDK objects.
# Keep the original subdirectory responsible for its sources and flags.
if(_s10_joint_key AND "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[1-8]$")
  add_library(interface STATIC)
  set(_s10_early_interface TRUE)
endif()
add_subdirectory(interface)
file(GLOB_RECURSE STATE_MACHINE_SRC "state_machine/*.c*")

# Only transport code needs generated drdds headers.
set(TRANSPORT_SRC
  ${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel/dds.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel/subscribe_steer.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel/subscribe_joints.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel/subscribe_imu.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel/subscribe_battery.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel/joint_commands.cpp)
if(_s10_native)
  set(_s10_rcl "${CMAKE_CURRENT_SOURCE_DIR}/interface/s10/rcl")
  set(_s10_node ${_s10_rcl}/ros.cpp ${_s10_rcl}/node.cpp ${_s10_rcl}/events.cpp
      ${_s10_rcl}/services.cpp ${_s10_rcl}/parameters.cpp ${_s10_rcl}/subscription.cpp)
  list(APPEND TRANSPORT_SRC ${_s10_rcl}/publisher.cpp ${_s10_rcl}/bindings.cpp)
else()
  set(_s10_node interface/s10/ros.cpp interface/s10/subscription.cpp)
  list(APPEND TRANSPORT_SRC ${CMAKE_CURRENT_SOURCE_DIR}/interface/s10/publisher.cpp)
endif()
list(REMOVE_ITEM STATE_MACHINE_SRC ${TRANSPORT_SRC})
add_library(s10_core OBJECT main.cpp ${STATE_MACHINE_SRC}
  ${_s10_node} interface/s10/gamepad_json.cpp)
add_library(s10_transport OBJECT ${TRANSPORT_SRC})
if(_s10_direct)
  target_include_directories(s10_core SYSTEM PRIVATE ${_s10_core_includes})
  target_include_directories(s10_transport SYSTEM PRIVATE ${_s10_transport_includes})
  target_compile_definitions(s10_core PRIVATE ${_s10_defs})
  target_compile_definitions(s10_transport PRIVATE ${_s10_defs})
else()
  ament_target_dependencies(s10_core rclcpp std_msgs)
  ament_target_dependencies(s10_transport rclcpp std_msgs)
endif()
if(_s10_direct OR (rclcpp_VERSION VERSION_GREATER_EQUAL 16 AND rclcpp_VERSION VERSION_LESS 17))
  target_compile_definitions(s10_transport PRIVATE S10_HUMBLE)
  target_compile_definitions(s10_core PRIVATE S10_HUMBLE)
endif()
if(_s10_native)
  foreach(t s10_core s10_transport)
    target_compile_definitions(${t} PRIVATE S10_RCL S10_FIXED S10_JSONCPP S10_EMBED_GAINS)
    target_include_directories(${t} PRIVATE "${S10_JSON_INCLUDE}")
  endforeach()
else()
  set_target_properties(interface PROPERTIES UNITY_BUILD ON)
endif()

if(rclcpp_VERSION VERSION_GREATER_EQUAL 28 AND rclcpp_VERSION VERSION_LESS 29)
  set(S10_METRICS 0)
  # The detail overload is internal to rclcpp. Use only the checked release.
  if(rclcpp_VERSION VERSION_EQUAL "28.1.23")
    set(S10_METRICS 1)
  endif()
  # Leave subscription setup and its timers together. Explicitly instantiate
  # the original factory templates separately on the audited library release.
  set(_factory_pattern [[
#include <@message_header@>
@prefix@template rclcpp::SubscriptionFactory rclcpp::create_subscription_factory<
    @message_type@, S10Bound<@message_type@, @receiver@>>(
    S10Bound<@message_type@, @receiver@> &&,
    const rclcpp::SubscriptionOptionsWithAllocator<std::allocator<void>> &,
    rclcpp::Subscription<@message_type@>::MessageMemoryStrategyType::SharedPtr,
    std::shared_ptr<rclcpp::topic_statistics::SubscriptionTopicStatistics>);
]])
  set(S10_FACTORY "")
  set(_last_unit 5)
  set(_sensor_unit "")
  set(_sensor_args "")
  if(TARGET s10_ros AND S10_METRICS)
    set(_last_unit 10)
    if(S10_SPLIT_GAINS AND CMAKE_GENERATOR STREQUAL "Ninja")
      set(_sensor_unit "${CMAKE_CURRENT_BINARY_DIR}/hardware.cpp")
      set(_sensor_args --hardware)
      target_sources(s10_ros PRIVATE "${_sensor_unit}")
      # Hardware setup has independent Eigen inputs and can compile next to the listeners.
    endif()
    set(_types drdds::msg::JointsData drdds::msg::ImuData drdds::msg::BatteryData
      drdds::msg::Steer std_msgs::msg::String)
    set(_headers drdds/msg/joints_data.hpp drdds/msg/imu_data.hpp drdds/msg/battery_data.hpp
      drdds/msg/steer.hpp std_msgs/msg/string.hpp)
    foreach(index RANGE 0 4)
      list(GET _types ${index} message_type)
      list(GET _headers ${index} message_header)
      if(index LESS 3)
        set(receiver DdsInterface)
      else()
        set(receiver DdsCommandInterface)
      endif()
      set(prefix "extern ")
      string(CONFIGURE "${_factory_pattern}" _spec_${index} @ONLY)
      set(prefix "")
      string(CONFIGURE "${_factory_pattern}" instance @ONLY)
      math(EXPR owner "6 + ${index}")
      string(APPEND _spec_${owner} "${instance}")
    endforeach()
  endif()
  set(S10_ROS_IDX -1)
  set(_extern "${CMAKE_CURRENT_BINARY_DIR}/extern-ros.hpp")
  set(S10_HARDWARE_EXTERNS 1)
  configure_file(cmake/ros-instances.hpp.in "${_extern}" @ONLY)
  if(_sensor_unit AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_extern}")
    set(_extern "${CMAKE_CURRENT_BINARY_DIR}/extern-command.hpp")
    set(S10_HARDWARE_EXTERNS 0)
    configure_file(cmake/ros-instances.hpp.in "${_extern}" @ONLY)
    set(S10_HARDWARE_EXTERNS 1)
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_extern}")
  if(_sensor_unit AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    list(APPEND _sensor_args --dds)
  else()
    set_property(SOURCE main.cpp APPEND PROPERTY COMPILE_OPTIONS -include "${_extern}")
  endif()
  foreach(S10_ROS_IDX RANGE 0 ${_last_unit})
    set(S10_FACTORY "${_spec_${S10_ROS_IDX}}")
    set(unit "${CMAKE_CURRENT_BINARY_DIR}/ros${S10_ROS_IDX}.cpp")
    configure_file(cmake/ros-instances.hpp.in "${unit}" @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${unit}")
    if(TARGET s10_ros)
      target_sources(s10_ros PRIVATE "${unit}")
    else()
      target_sources(s10_main PRIVATE "${unit}")
    endif()
  endforeach()
endif()
if(S10_SPLIT_GAINS)
  include("${CMAKE_CURRENT_LIST_DIR}/split.cmake")
endif()

# Group the five subscription setup calls. Instantiate each factory independently
# from its original rclcpp definition, and leave the publisher group separate.
if(TARGET s10_ros AND S10_METRICS)
  set_target_properties(s10_ros PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE GROUP)
  foreach(index RANGE 0 4)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/ros${index}.cpp"
      PROPERTIES UNITY_GROUP listeners)
  endforeach()
endif()

# Start the ROS prefix while drdds still generates the project messages.
# All template bodies remain in their original installed ROS headers.
if(TARGET s10_ros AND S10_METRICS AND CMAKE_GENERATOR STREQUAL "Ninja"
   AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT CMAKE_DISABLE_PRECOMPILE_HEADERS)
  set(_prefix_source "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ros-instances.hpp.in")
  add_library(s10_standard OBJECT "${_prefix_source}")
  set_source_files_properties("${_prefix_source}" PROPERTIES LANGUAGE CXX HEADER_FILE_ONLY ON)
  set_target_properties(s10_standard PROPERTIES LINKER_LANGUAGE CXX PCH_INSTANTIATE_TEMPLATES OFF)
  ament_target_dependencies(s10_standard rclcpp std_msgs)
  target_include_directories(s10_standard BEFORE PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  if(_s10_module_root)
    set(_map "-fmodule-map-file=${_s10_module_root}/sdk.modulemap")
    target_compile_options(s10_standard PRIVATE "${_map}" -include "${_s10_module_root}/base.hpp")
    target_compile_options(s10_ros PRIVATE "${_map}")
    # Source-level options also cover CMake's PCH producer. Do not give
    # udp.cpp a module map. It must parse the original mathematical prefix.
    set(_math_pch "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/s10_main.dir/cmake_pch.hxx.cxx")
    set_property(SOURCE "${_math_pch}" APPEND PROPERTY COMPILE_OPTIONS
                 "${_map}" -include "${_s10_module_root}/base.hpp")
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/gains.cpp"
                 "${CMAKE_CURRENT_BINARY_DIR}/policy.cpp"
                 "${CMAKE_CURRENT_SOURCE_DIR}/state_machine/parameters/s10_control_parameters.cpp"
                 APPEND PROPERTY COMPILE_OPTIONS "${_map}")
  endif()
  target_precompile_headers(s10_standard PRIVATE <rclcpp/node.hpp>)
  foreach(_n RANGE 0 5)
    # Clear the property, including for the standalone publisher outside unity.
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/ros${_n}.cpp" PROPERTY SKIP_PRECOMPILE_HEADERS)
  endforeach()
  # The input and control units both need the original Eigen types.
  if(_s10_module_root)
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/udp.cpp" PROPERTY SKIP_PRECOMPILE_HEADERS ON)
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/udp.cpp" APPEND PROPERTY COMPILE_OPTIONS -include common_types.h)
  else()
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/udp.cpp" PROPERTY SKIP_PRECOMPILE_HEADERS)
  endif()
  set_property(SOURCE main.cpp PROPERTY SKIP_PRECOMPILE_HEADERS)
  target_precompile_headers(s10_ros REUSE_FROM s10_standard)
endif()

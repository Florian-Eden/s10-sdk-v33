# The Humble C client uses only the C message ABI. In a merged, single
# underlay workspace, validate its public headers and shared libraries
# directly. All other layouts use the normal package exports.
function(s10_native_dependencies)
  if(NOT S10_NATIVE_HUMBLE OR (NOT _s10_prepare_objects AND NOT drdds_DIR STREQUAL _s10_config) OR
     NOT BUILD_PLATFORM STREQUAL "x86" OR NOT CMAKE_GENERATOR STREQUAL "Ninja" OR
     CMAKE_TOOLCHAIN_FILE OR CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
     NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$" OR
     NOT "$ENV{ROS_DISTRO}" STREQUAL "humble" OR NOT _s10_source OR
     DEFINED rclcpp_DIR OR (DEFINED std_msgs_DIR AND NOT _s10_prepare_objects) OR CMAKE_PREFIX_PATH OR
     DEFINED ENV{rclcpp_DIR} OR DEFINED ENV{std_msgs_DIR} OR DEFINED ENV{rmw_implementation_DIR} OR
     DEFINED rclcpp_ROOT OR DEFINED std_msgs_ROOT OR DEFINED ENV{rclcpp_ROOT} OR
     DEFINED ENV{std_msgs_ROOT} OR DEFINED rmw_implementation_DIR OR
     DEFINED RMW_IMPLEMENTATION OR DEFINED RMW_IMPLEMENTATIONS OR
     NOT "$ENV{RMW_IMPLEMENTATION}" STREQUAL "" OR NOT "$ENV{RMW_IMPLEMENTATIONS}" STREQUAL "")
    return()
  endif()
  get_filename_component(ros "${ament_cmake_DIR}/../../.." ABSOLUTE)
  if(_s10_prepare_objects AND DEFINED std_msgs_DIR AND NOT std_msgs_DIR STREQUAL "${ros}/share/std_msgs/cmake")
    return()
  endif()
  file(TO_CMAKE_PATH "$ENV{AMENT_PREFIX_PATH}" underlays)
  list(REMOVE_ITEM underlays "${CMAKE_INSTALL_PREFIX}")
  if(NOT underlays STREQUAL ros)
    return()
  endif()
  set(version "${ros}/share/rclcpp/cmake/rclcppConfig-version.cmake")
  if(NOT EXISTS "${version}")
    return()
  endif()
  file(STRINGS "${version}" supported REGEX [[^set\(PACKAGE_VERSION "16[.][0-9]+[.][0-9]+"\)]])
  if(NOT supported)
    return()
  endif()
  find_path(S10_JSON_INCLUDE jsoncpp/json/json.h PATHS ENV CPLUS_INCLUDE_PATH)
  find_library(S10_JSON_LIBRARY NAMES jsoncpp libjsoncpp.so.25)
  if(NOT S10_JSON_INCLUDE OR NOT S10_JSON_LIBRARY)
    return()
  endif()
  set(inc "")
  set(transport "")
  foreach(pkg rclcpp std_msgs drdds ament_index_cpp libstatistics_collector builtin_interfaces
      rosidl_runtime_c rcutils rosidl_typesupport_interface fastcdr rosidl_runtime_cpp
      rosidl_typesupport_fastrtps_cpp rmw rosidl_typesupport_fastrtps_c
      rosidl_typesupport_introspection_c rosidl_typesupport_introspection_cpp rcl
      rcl_interfaces rcl_logging_interface rcl_yaml_param_parser libyaml_vendor tracetools
      rcpputils statistics_msgs rosgraph_msgs rosidl_typesupport_cpp rosidl_typesupport_c
      geometry_msgs sensor_msgs)
    set(dir "${ros}/include/${pkg}")
    if(pkg STREQUAL "drdds")
      if(_s10_prepare_objects)
        list(APPEND transport "${CMAKE_BINARY_DIR}/rosidl_generator_c")
        continue()
      endif()
      set(dir "${CMAKE_INSTALL_PREFIX}/include/drdds")
    endif()
    if(NOT IS_DIRECTORY "${dir}")
      return()
    endif()
    if(NOT pkg MATCHES "^(drdds|geometry_msgs|sensor_msgs)$")
      list(APPEND inc "${dir}")
    endif()
    list(APPEND transport "${dir}")
  endforeach()
  set(libs "")
  foreach(lib rclcpp std_msgs__rosidl_typesupport_c std_msgs__rosidl_generator_c
      drdds__rosidl_typesupport_c drdds__rosidl_generator_c
      rcl_interfaces__rosidl_generator_c rcl_interfaces__rosidl_typesupport_c
      rosgraph_msgs__rosidl_generator_c rosgraph_msgs__rosidl_typesupport_c
      rosidl_runtime_c rcl tracetools rmw rcutils)
    set(prefix "${ros}")
    if(lib MATCHES "^drdds__")
      if(_s10_prepare_objects)
        continue()
      endif()
      set(prefix "${CMAKE_INSTALL_PREFIX}")
    endif()
    set(path "${prefix}/lib/lib${lib}.so")
    if(NOT EXISTS "${path}")
      return()
    endif()
    list(APPEND libs "${path}")
  endforeach()
  # In the default Fast DDS installation, import the middleware target
  # from its own export. Avoid resolving its implementation's development
  # dependencies (including both C++ generators) for these C API clients.
  set(rmw_export "${ros}/share/rmw_implementation/cmake/export_rmw_implementationExport.cmake")
  set(resource "${ros}/share/ament_index/resource_index/rmw_typesupport/rmw_fastrtps_cpp")
  if(NOT EXISTS "${rmw_export}" OR NOT EXISTS "${resource}" OR
     NOT EXISTS "${ros}/lib/librmw_implementation.so" OR
     NOT EXISTS "${ros}/lib/librmw_fastrtps_cpp.so" OR
     NOT EXISTS "${ros}/share/rmw_fastrtps_cpp/cmake/rmw_fastrtps_cppConfig.cmake")
    return()
  endif()
  include("${rmw_export}")
  if(NOT TARGET rmw_implementation::rmw_implementation)
    return()
  endif()
  get_target_property(defs rmw_implementation::rmw_implementation INTERFACE_COMPILE_DEFINITIONS)
  if(NOT defs STREQUAL "DEFAULT_RMW_IMPLEMENTATION=rmw_fastrtps_cpp")
    return()
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version}" "${resource}")
  set(_s10_defs "${defs}" PARENT_SCOPE)
  set(_s10_core_includes "${inc}" PARENT_SCOPE)
  set(_s10_transport_includes "${transport}" PARENT_SCOPE)
  set(_s10_ros_libs "${libs}" PARENT_SCOPE)
  set(_s10_direct ON PARENT_SCOPE)
endfunction()
s10_native_dependencies()

cmake_minimum_required(VERSION 3.5)
# A local experiment only on a compiler invocation already configured for Clang modules.
if(S10_JAZZY_JOINT AND S10_SPLIT_GAINS AND CMAKE_GENERATOR STREQUAL "Ninja"
    AND "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" STREQUAL "16" AND "$ENV{ROS_DISTRO}" STREQUAL "jazzy"
    AND "$ENV{CXXFLAGS}" MATCHES "-fmodules " AND CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(_maps "${CMAKE_CURRENT_SOURCE_DIR}/cmake/overlap.py")
  execute_process(COMMAND python3 -B "${_maps}" modules WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    RESULT_VARIABLE _ready)
  if(_ready EQUAL 0)
    set(_s10_module_root "${CMAKE_BINARY_DIR}/.s10-modules")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_maps}")
    foreach(file base.hpp Math-first.hpp Node-first.hpp sdk.modulemap
        side_A.hpp side_A.cpp side_B.hpp side_B.cpp side_C.hpp side_C.cpp
        side_G.hpp side_H.hpp side_H.cpp side_I.hpp side_I.cpp side_P.hpp)
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_s10_module_root}/${file}")
    endforeach()
  endif()
endif()
# A clean-build experiment for the audited ROS and Clang combination.
# Up to eleven background jobs for the 16-way path. Only a managed UDP job may cross into Ninja at -j16.
if(S10_JAZZY_JOINT AND S10_SPLIT_GAINS AND CMAKE_GENERATOR STREQUAL "Ninja"
    AND CMAKE_VERSION VERSION_EQUAL "3.28.3" AND CMAKE_BUILD_TYPE STREQUAL "Release"
    AND BUILD_PLATFORM STREQUAL "arm" AND "$ENV{ROS_DISTRO}" STREQUAL "jazzy"
    AND "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^([4-8]|16)$"
    AND NOT CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_UNITY_BUILD AND NOT CMAKE_DISABLE_PRECOMPILE_HEADERS
    AND NOT DEFINED CMAKE_CXX_FLAGS AND NOT DEFINED CMAKE_CXX_FLAGS_RELEASE
    AND NOT DEFINED CMAKE_CXX_COMPILER AND NOT DEFINED CMAKE_CXX_STANDARD
    AND NOT AMENT_CMAKE_SYMLINK_INSTALL AND NOT EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt"
    AND NOT EXISTS "${CMAKE_BINARY_DIR}/s10" AND NOT EXISTS "${CMAKE_BINARY_DIR}/.s10-headers"
    AND CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(_early "${CMAKE_CURRENT_SOURCE_DIR}/cmake/overlap.py")
  execute_process(COMMAND python3 -B "${_early}" start ${CMAKE_CXX_COMPILER_LAUNCHER}
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" RESULT_VARIABLE _started)
  if(_started EQUAL 0)
    message(STATUS "Generating both PCHs during this configure")
    function(s10_join_headers)
      set(_end join)
      if(_s10_module_root AND TARGET s10_standard AND TARGET s10_main AND TARGET s10_ros
          AND EXISTS "${CMAKE_BINARY_DIR}/.s10-headers/managed")
        set(_end transfer)
        set(_gate "${CMAKE_BINARY_DIR}/.s10-headers/admitted")
        add_custom_command(OUTPUT "${_gate}" COMMAND python3 -B "${_early}" admit
          WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM
          COMMENT "Accounting for the independent UDP compiler")
        add_custom_target(s10_udp_accounted DEPENDS "${_gate}")
        # Allow outline, drivers, the math group and generators to start.
        # Hold message objects and all nine large ROS jobs until the UDP
        # launcher has a Ninja slot or the current producer has finished.
        add_dependencies(s10_ros s10_udp_accounted)
        get_property(_local DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
        foreach(_target IN LISTS _local)
          get_target_property(_kind "${_target}" TYPE)
          if(_kind MATCHES "^(SHARED_LIBRARY|STATIC_LIBRARY|MODULE_LIBRARY|OBJECT_LIBRARY|EXECUTABLE)$")
            add_dependencies("${_target}" s10_udp_accounted)
          endif()
        endforeach()
      endif()
      execute_process(COMMAND python3 -B "${_early}" ${_end}
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)
      if(TARGET s10_standard AND TARGET s10_main)
        # Instantiate in the PCH only. Object compile options stay unchanged.
        set_property(TARGET s10_standard PROPERTY PCH_INSTANTIATE_TEMPLATES ON)
        # Avoid an interpreter for ordinary C++ objects, especially gains.cpp.
        set(_dispatch "${CMAKE_BINARY_DIR}/.s10-headers/dispatch")
        file(WRITE "${_dispatch}" [=[
entry="$1"
shift
for arg do
  case "$arg" in
    */s10/udp.cpp) exec python3 -B "$entry" udp "$@" ;;
  esac
  if [ "$arg" = "-emit-pch" ]; then
    exec python3 -B "$entry" accept "$@"
  fi
done
exec "$@"
]=])
        # Unmatched commands fall through to the real compiler.
        if(TARGET interface AND "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^(8|16)$")
          set_property(TARGET interface PROPERTY CXX_COMPILER_LAUNCHER
            "python3;-B;${_early};gamepad" ${CMAKE_CXX_COMPILER_LAUNCHER})
        endif()
        foreach(_t s10_standard s10_main)
          set_property(TARGET ${_t} PROPERTY CXX_COMPILER_LAUNCHER
            "/bin/sh;${_dispatch};${_early}" ${CMAKE_CXX_COMPILER_LAUNCHER})
        endforeach()
      endif()
    endfunction()
    cmake_language(DEFER CALL s10_join_headers)
  endif()
endif()
project(drdds)

# Default to C99
if(NOT CMAKE_C_STANDARD)
  set(CMAKE_C_STANDARD 99)
endif()

# Default to C++14
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 14)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(POLICY CMP0148)
  cmake_policy(SET CMP0148 OLD)
endif()

find_package(ament_cmake REQUIRED)
if(BUILD_PLATFORM STREQUAL "arm" AND "$ENV{ROS_DISTRO}" STREQUAL "jazzy"
   AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22
   AND CMAKE_GENERATOR MATCHES "^(Ninja|Unix Makefiles)$"
   AND (NOT CMAKE_BUILD_TYPE OR CMAKE_BUILD_TYPE STREQUAL "Release")
   AND NOT CMAKE_TOOLCHAIN_FILE AND NOT AMENT_CMAKE_SYMLINK_INSTALL)
  set(_s10_jazzy TRUE)
  list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/jazzy")
endif()
find_package(rosidl_default_generators REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)

file(GLOB_RECURSE MSG_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/msg" "msg/*.msg")
list(TRANSFORM MSG_FILES PREPEND "msg/")

file(GLOB_RECURSE SRV_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/srv" "srv/*.srv")
list(TRANSFORM SRV_FILES PREPEND "srv/")

if(_s10_jazzy)
  include(cmake/parallel.cmake)
  if(S10_JAZZY_JOINT AND CMAKE_GENERATOR STREQUAL "Ninja")
    include(cmake/paths.cmake)
  endif()
endif()

rosidl_generate_interfaces(${PROJECT_NAME}
  ${MSG_FILES}
  ${SRV_FILES}
  DEPENDENCIES geometry_msgs std_msgs sensor_msgs
)

# At this point rosidl_adapter has written the actual IDL for this configure.
if(_early AND _started EQUAL 0 AND EXISTS "${CMAKE_BINARY_DIR}/rosidl_generator_type_description__arguments.json"
    AND EXISTS "${CMAKE_BINARY_DIR}/s10_rosidl_generator_type_description.py")
  file(TOUCH "${CMAKE_BINARY_DIR}/.s10-headers/idl-ready")
endif()
unset(_s10_paths_active)

if(_s10_py_dir)
  set(rosidl_generator_py_DIR "${_s10_py_dir}")
endif()

ament_export_dependencies(rosidl_default_runtime)
ament_package()


if(_s10_jazzy)
  include(cmake/s10_jazzy.cmake)
  get_filename_component(_s10_sdk "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy" REALPATH)
  if(EXISTS "${_s10_sdk}/cmake/joint.cmake")
    include("${_s10_sdk}/cmake/joint.cmake")
    s10_joint_enabled(_s10_eligible)
    if(_s10_eligible)
      set(_s10_subproject TRUE)
      add_subdirectory("${_s10_sdk}" s10)
      if(_early AND _started EQUAL 0 AND _s10_module_root
          AND "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" STREQUAL "16")
        include("${_s10_sdk}/cmake/stage.cmake")
        s10_prepare_package("${_s10_sdk}")
      endif()
    endif()
  endif()
endif()
if(NOT TARGET s10_main AND EXISTS "${CMAKE_BINARY_DIR}/s10/application.id")
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/s10/application.id" CONTENT "off")
endif()

# Bound small auxiliary object compilations in the joint Ninja graph.
# The C++ message generator, prepared headers, main and ROS instances
# can start as soon as the required inputs and jobs are available.
if(TARGET s10_ros AND CMAKE_GENERATOR STREQUAL "Ninja")
  set_property(GLOBAL APPEND PROPERTY JOB_POOLS s10_auxiliary=3 s10_gamepad=1)
  set_property(TARGET interface PROPERTY JOB_POOL_COMPILE s10_gamepad)
  set_target_properties(drdds__rosidl_generator_c
    drdds__rosidl_typesupport_fastrtps_c drdds__rosidl_typesupport_fastrtps_cpp
    PROPERTIES JOB_POOL_COMPILE s10_auxiliary)
endif()
if(TARGET s10_standard AND TARGET s10_main AND CMAKE_GENERATOR STREQUAL "Ninja")
  # These short jobs can start together with the ROS factory units on a wide host.
  set_property(GLOBAL APPEND PROPERTY JOB_POOLS s10_math=3)
  set_property(TARGET s10_main PROPERTY JOB_POOL_COMPILE s10_math)
endif()

cmake_minimum_required(VERSION 3.10)
# Retain installation and missing-output recovery. Suppress per-file
# status lines for the hundreds of unchanged generated files.
if(S10_BUILD_DRDDS AND NOT S10_PIPELINE AND NOT DEFINED CMAKE_INSTALL_MESSAGE)
  set(CMAKE_INSTALL_MESSAGE LAZY)
endif()


# The sibling can build these private objects in its existing Ninja pool.
# Do not run package setup or install the application in that case.
if(_s10_prepare_objects AND CMAKE_SOURCE_DIR STREQUAL _s10_source AND
   NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(s10_objects LANGUAGES CXX)
  set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "")
  set_property(DIRECTORY PROPERTY COMPILE_DEFINITIONS "")
  set_property(DIRECTORY PROPERTY INCLUDE_DIRECTORIES "")
  set(_s10_native ON)
  include(scripts/cmake/s10_common.cmake)
  include(scripts/cmake/s10_objects.cmake)
  include(scripts/cmake/s10_groups.cmake)
  add_dependencies(s10_transport drdds__rosidl_generator_c)
  # All real objects stay in this build tree. The response file contains
  # only their names. A timestamp is renewed after any object or pad change.
  set(_s10_list "${CMAKE_CURRENT_BINARY_DIR}/objects.rsp")
  file(GENERATE OUTPUT "${_s10_list}" CONTENT
    "\"$<JOIN:$<TARGET_OBJECTS:s10_core>,\"\n\">\"\n\"$<JOIN:$<TARGET_OBJECTS:s10_transport>,\"\n\">\"\n\"$<TARGET_FILE:interface>\"\n")
  add_custom_command(OUTPUT ready.stamp
    COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/ready.stamp"
    DEPENDS s10_core s10_transport interface "${_s10_list}"
            $<TARGET_OBJECTS:s10_core> $<TARGET_OBJECTS:s10_transport>
    VERBATIM)
  add_custom_target(s10_ready ALL DEPENDS ready.stamp)
  if(_s10_data_sections)
    add_executable(s10_gain_data scripts/gain_data.cpp)
    if(_s10_libelf)
      target_compile_definitions(s10_gain_data PRIVATE S10_USE_LIBELF)
      target_include_directories(s10_gain_data PRIVATE "${S10_ELF_INCLUDE_DIR}")
      target_link_libraries(s10_gain_data PRIVATE "${S10_ELF_LIBRARY}")
    endif()
    add_dependencies(s10_ready s10_gain_data)
  endif()
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/compatible" CONTENT "${_s10_joint_key}")
  s10_record_cxx_probe()
  message(STATUS "S10 producing joint SDK objects")
  return()
endif()

if(S10_PIPELINE AND S10_C_PROBE AND NOT CMAKE_C_COMPILER_LOADED)
  # The pipeline probes C and C++ on parallel paths in this build only.
  # The normal CMake fallback is used if the C probe has no matching result.
  project(s10_sdk_deploy LANGUAGES CXX)
  set(_s10_defer_c ON)
elseif(S10_BUILD_DRDDS AND NOT S10_PIPELINE AND NOT CMAKE_TOOLCHAIN_FILE AND
       "$ENV{ROS_DISTRO}" STREQUAL "humble" AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" AND
       BUILD_PLATFORM STREQUAL "x86" AND CMAKE_GENERATOR STREQUAL "Ninja")
  project(s10_sdk_deploy LANGUAGES NONE)
  include(scripts/cmake/s10_joint.cmake)
  s10_try_cxx_probe()
  enable_language(CXX)
else()
  project(s10_sdk_deploy)
endif()

if(S10_PIPELINE)
  list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/scripts/cmake")
elseif(S10_BUILD_DRDDS)
  include(scripts/cmake/s10_python.cmake)
endif()
find_package(ament_cmake REQUIRED)
if(_s10_defer_c)
  # Give this build's C probe the duration of ament discovery as well.
  # Use its compiler data only after the successful probe stamp exists.
  set(_s10_probe "${S10_C_PROBE}/CMakeFiles/${CMAKE_VERSION}/CMakeCCompiler.cmake")
  if(EXISTS "${S10_C_PROBE}/../../c.stamp" AND EXISTS "${_s10_probe}")
    configure_file("${_s10_probe}" "${CMAKE_PLATFORM_INFO_DIR}/CMakeCCompiler.cmake" COPYONLY)
  endif()
  enable_language(C)
endif()
if(S10_PIPELINE)
  # Run ament's two package.xml conversions alongside compiler discovery.
  # Consume their output if it matches this run, otherwise let ament generate it.
  macro(_ament_package_xml dest_dir)
    set(_s10_pkg "${S10_PIPELINE}/${PROJECT_NAME}.cmake")
    if(EXISTS "${_s10_pkg}" AND "${_s10_pkg}" IS_NEWER_THAN "${PROJECT_SOURCE_DIR}/package.xml" AND
       "${_s10_pkg}" IS_NEWER_THAN "${ament_cmake_core_DIR}/core/package_xml_2_cmake.py" AND NOT "${ARGN}")
      set(PACKAGE_XML_DIRECTORY "${PROJECT_SOURCE_DIR}")
      stamp("${PROJECT_SOURCE_DIR}/package.xml")
      stamp("${ament_cmake_core_DIR}/core/package_xml_2_cmake.py")
      file(MAKE_DIRECTORY "${dest_dir}")
      configure_file("${_s10_pkg}" "${dest_dir}/package.cmake" COPYONLY)
      include("${dest_dir}/package.cmake")
    else()
      __ament_package_xml("${dest_dir}" ${ARGN})
    endif()
  endmacro()
endif()
option(S10_BUILD_DRDDS "Build the sibling drdds package in the same build graph" OFF)
# With --packages-up-to and a merged prefix, colcon already builds the
# sibling drdds from this source tree before it invokes us. Use precisely
# that dependency, never an arbitrary system overlay. Single-package users
# of S10_BUILD_DRDDS and the standalone graph still use add_subdirectory.
set(_s10_nested "${S10_BUILD_DRDDS}")
if(S10_BUILD_DRDDS AND NOT S10_PIPELINE)
  set(_s10_cache "${CMAKE_CURRENT_BINARY_DIR}/../drdds/CMakeCache.txt")
  set(_s10_config "${CMAKE_INSTALL_PREFIX}/share/drdds/cmake")
  get_filename_component(_s10_source "${CMAKE_CURRENT_SOURCE_DIR}/../drdds" REALPATH)
  file(TO_CMAKE_PATH "$ENV{CMAKE_PREFIX_PATH}" _s10_prefixes)
  if(EXISTS "${_s10_cache}" AND EXISTS "${_s10_config}/drddsConfig.cmake" AND
     EXISTS "${CMAKE_INSTALL_PREFIX}/share/colcon-core/packages/drdds" AND
     CMAKE_INSTALL_PREFIX IN_LIST _s10_prefixes)
    file(STRINGS "${_s10_cache}" _s10_home REGEX "^CMAKE_HOME_DIRECTORY:INTERNAL=")
    file(STRINGS "${_s10_cache}" _s10_dest REGEX "^CMAKE_INSTALL_PREFIX:PATH=")
    if(_s10_home STREQUAL "CMAKE_HOME_DIRECTORY:INTERNAL=${_s10_source}" AND
       _s10_dest STREQUAL "CMAKE_INSTALL_PREFIX:PATH=${CMAKE_INSTALL_PREFIX}")
      set(_s10_nested OFF)
      set(drdds_DIR "${_s10_config}")
      message(STATUS "Using colcon's local drdds from ${_s10_source}")
    endif()
  endif()
endif()
option(S10_NATIVE_HUMBLE "Use the S10 Humble native bindings when available" ${S10_BUILD_DRDDS})
set(_s10_direct OFF)
if(S10_BUILD_DRDDS AND NOT _s10_nested)
  include(scripts/cmake/s10_native.cmake)
endif()
if(_s10_nested)
  if(CMAKE_VERSION VERSION_LESS 3.20)
    message(FATAL_ERROR "S10_BUILD_DRDDS requires CMake 3.20 or newer")
  endif()
  cmake_policy(SET CMP0082 NEW)
  # Configure before S10's local Release default and compiler flags. drdds
  # keeps its standalone configuration. Install both into one colcon prefix.
  if(S10_PIPELINE)
    set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
  endif()
  if(NOT CMAKE_C_COMPILER_LOADED)
    enable_language(C)
  endif()
  add_subdirectory(../drdds drdds)
  if(S10_PIPELINE)
    # The standalone driver installs the executable and both colcon hooks.
    ament_package()
    return()
  endif()
  # colcon sees one CMake invocation. Register the nested package's hooks too.
  install(CODE "
    execute_process(COMMAND \"${Python3_EXECUTABLE}\" \"${CMAKE_CURRENT_SOURCE_DIR}/scripts/drdds_hooks.py\"
      \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\" COMMAND_ERROR_IS_FATAL ANY)
  ")
elseif(NOT _s10_direct)
  find_package(drdds REQUIRED)
endif()

if(_s10_direct)
  include(scripts/cmake/s10_joint.cmake)
  s10_use_joint()
  if(_s10_prepared AND NOT EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt")
    include(scripts/cmake/s10_manifest.cmake)
  endif()
endif()
include(scripts/cmake/s10_common.cmake)

# 运行时路径设置
set(CMAKE_EXE_LINKER_FLAGS "-Wl,--disable-new-dtags")
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)


set(CMAKE_INSTALL_RPATH 
  ${THIRD_PARTY}/onnxruntime/${BUILD_PLATFORM}/lib/
  ../lib/onnxruntime/
)

# The standard colcon build can share the native Humble transport with
# the standalone graph. Other platforms retain the C++ literal definitions.
set(_s10_native OFF)
if(_s10_direct)
  set(_s10_native ON)
  message(STATUS "S10 direct native dependencies")
  message(STATUS "S10 native Humble transport and embedded policy gains")
elseif(S10_NATIVE_HUMBLE AND NOT _s10_nested AND BUILD_PLATFORM STREQUAL "x86" AND
   NOT CMAKE_CROSSCOMPILING AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
   "$ENV{ROS_DISTRO}" STREQUAL "humble" AND rclcpp_VERSION VERSION_GREATER_EQUAL 16 AND
   rclcpp_VERSION VERSION_LESS 17)
  find_path(S10_JSON_INCLUDE jsoncpp/json/json.h PATHS ENV CPLUS_INCLUDE_PATH)
  find_library(S10_JSON_LIBRARY NAMES jsoncpp libjsoncpp.so.25)
  if(S10_JSON_INCLUDE AND S10_JSON_LIBRARY)
    set(_s10_native ON)
    message(STATUS "S10 native Humble transport and embedded policy gains")
  endif()
endif()

set(_s10_app rl_deploy)
if(_s10_prepared AND _s10_data_sections)
  set(_s10_app s10_link)
endif()
if(_s10_prepared)
  add_executable(${_s10_app} run_policy/s10_gains.cpp)
  target_link_options(${_s10_app} PRIVATE "@${_s10_rsp}")
  set_property(TARGET ${_s10_app} APPEND PROPERTY LINK_DEPENDS "${_s10_ready}")
else()
  include(scripts/cmake/s10_objects.cmake)
  add_executable(${_s10_app} run_policy/s10_gains.cpp
    $<TARGET_OBJECTS:s10_core> $<TARGET_OBJECTS:s10_transport>)
endif()
if(_s10_native)
  target_link_libraries(${_s10_app} "${S10_JSON_LIBRARY}")
endif()

add_library(onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime PROPERTIES IMPORTED_LOCATION "${THIRD_PARTY}/onnxruntime//${BUILD_PLATFORM}/lib/libonnxruntime.so")

if(_s10_direct)
  target_include_directories(${_s10_app} SYSTEM PRIVATE ${_s10_transport_includes})
  target_compile_definitions(${_s10_app} PRIVATE ${_s10_defs})
  target_link_libraries(${_s10_app} ${_s10_ros_libs})
else()
  ament_target_dependencies(${_s10_app} rclcpp std_msgs)
  if(_s10_nested)
    target_link_libraries(s10_transport drdds__rosidl_generator_cpp)
    target_link_libraries(${_s10_app} drdds__rosidl_typesupport_cpp)
  else()
    ament_target_dependencies(s10_transport drdds)
    ament_target_dependencies(${_s10_app} drdds)
  endif()
endif()
if(NOT _s10_prepared)
  target_link_libraries(${_s10_app} interface)
endif()
target_link_libraries(${_s10_app} onnxruntime -lpthread -lm -lrt -ldl -lstdc++)


if(_s10_app STREQUAL "s10_link")
  # Always link the entire application on a clean build or program change.
  # Gain edits compile two data arrays; keep all code and RPATH intact.
  target_compile_definitions(s10_link PRIVATE S10_GAIN_SECTIONS)
  set(_input "${CMAKE_CURRENT_SOURCE_DIR}/run_policy/s10_gains.def")
  set(_output "${CMAKE_CURRENT_BINARY_DIR}/rl_deploy")
  if(_s10_libelf)
    add_custom_command(OUTPUT "${_output}"
      COMMAND "${_s10_gain_data}" "${_input}" "$<TARGET_FILE:s10_link>" "${_output}"
      DEPENDS s10_link "${_input}" "${_s10_gain_data}"
      COMMENT "Building rl_deploy with policy gains" VERBATIM)
  else()
    add_custom_command(OUTPUT "${_output}"
      COMMAND "${_s10_gain_data}" "${_input}"
      COMMAND "${_s10_copy}" --update-section .s10_kp=kp.bin --update-section .s10_kd=kd.bin
              "$<TARGET_FILE:s10_link>" "${_output}.tmp"
      COMMAND /bin/mv -f "${_output}.tmp" "${_output}"
      DEPENDS s10_link "${_input}" "${_s10_gain_data}" "${_s10_copy}"
      BYPRODUCTS kp.bin kd.bin
      COMMENT "Building rl_deploy with policy gains" VERBATIM)
  endif()
  add_custom_target(s10_application ALL DEPENDS "${_output}")
  # CMake otherwise compares timestamps in whole seconds. A second
  # edit in the same second must also replace the installed application.
  install(CODE [[
    set(_s10_save_always "$ENV{CMAKE_INSTALL_ALWAYS}")
    set(ENV{CMAKE_INSTALL_ALWAYS} 1)
  ]])
  install(PROGRAMS "${_output}" DESTINATION lib/${PROJECT_NAME})
  install(CODE [[
    set(ENV{CMAKE_INSTALL_ALWAYS} "${_s10_save_always}")
    unset(_s10_save_always)
  ]])
else()
  install(TARGETS rl_deploy DESTINATION lib/${PROJECT_NAME})
endif()

ament_package()
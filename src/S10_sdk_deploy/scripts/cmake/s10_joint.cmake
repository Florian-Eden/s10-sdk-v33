include_guard(DIRECTORY)

# For an explicitly requested joint build only. Both packages must be
# in the same native, merged colcon workspace with matching options.
function(s10_joint_key dst source)
  set(${dst} "" PARENT_SCOPE)
  if(NOT S10_BUILD_DRDDS OR S10_PIPELINE OR NOT S10_NATIVE_HUMBLE OR
      NOT S10_JOINT_OBJECTS OR NOT CMAKE_GENERATOR STREQUAL "Ninja" OR
      CMAKE_VERSION VERSION_LESS 3.20 OR CMAKE_TOOLCHAIN_FILE OR CMAKE_CROSSCOMPILING OR
      NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT BUILD_PLATFORM STREQUAL "x86" OR
      NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$" OR
      NOT "$ENV{ROS_DISTRO}" STREQUAL "humble" OR AMENT_CMAKE_SYMLINK_INSTALL OR
      CMAKE_CXX_COMPILER_LAUNCHER OR CMAKE_UNITY_BUILD OR
      (CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE STREQUAL "Release"))
    return()
  endif()
  get_filename_component(build "${CMAKE_BINARY_DIR}/.." REALPATH)
  get_filename_component(workspace "${build}/.." REALPATH)
  get_filename_component(src "${source}" REALPATH)
  if(NOT build STREQUAL "${workspace}/build" OR
     NOT CMAKE_BINARY_DIR STREQUAL "${build}/${PROJECT_NAME}" OR
     NOT CMAKE_INSTALL_PREFIX STREQUAL "${workspace}/install" OR
     NOT src STREQUAL "${workspace}/src/S10_sdk_deploy" OR
     NOT EXISTS "${src}/main.cpp" OR NOT EXISTS "${src}/scripts/cmake/s10_objects.cmake")
    return()
  endif()
  set(encoder "")
  set(_s10_libelf FALSE PARENT_SCOPE)
  if(_s10_data_sections AND S10_USE_LIBELF)
    find_path(S10_ELF_INCLUDE_DIR NAMES gelf.h)
    find_library(S10_ELF_LIBRARY NAMES elf)
    if(S10_ELF_INCLUDE_DIR AND S10_ELF_LIBRARY AND EXISTS "${S10_ELF_INCLUDE_DIR}/libelf.h")
      set(encoder "${S10_ELF_INCLUDE_DIR}|${S10_ELF_LIBRARY}")
      set(_s10_libelf TRUE PARENT_SCOPE)
    endif()
  endif()
  string(SHA256 key
    "${_s10_data_sections}|${encoder}|${src}|${CMAKE_INSTALL_PREFIX}|${CMAKE_MAKE_PROGRAM}|${CMAKE_VERSION}|${CMAKE_CXX_COMPILER}|${CMAKE_CXX_COMPILER_VERSION}|${CMAKE_CXX_FLAGS}|${CMAKE_CXX_FLAGS_RELEASE}|${CMAKE_BUILD_TYPE}|${ament_cmake_DIR}|${S10_JSON_INCLUDE}|${S10_JSON_LIBRARY}|$ENV{CPLUS_INCLUDE_PATH}|$ENV{CPATH}")
  set(${dst} "${key}" PARENT_SCOPE)
endfunction()

option(S10_JOINT_OBJECTS "Compile native SDK objects alongside drdds in a merged joint build" ON)

option(S10_USE_LIBELF "Combine the native gain packaging steps with libelf when available" ON)

# This optimization uses ordinary GNU data sections and is valid only
# for separate translation units with the native Humble toolchain.
set(_s10_data_sections OFF)
if(S10_JOINT_OBJECTS AND NOT CMAKE_INTERPROCEDURAL_OPTIMIZATION AND
   NOT CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE AND NOT CMAKE_UNITY_BUILD AND
   NOT "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_RELEASE} $ENV{CXXFLAGS}" MATCHES "-flto" AND
   NOT CMAKE_CROSSCOMPILING AND EXISTS "/usr/bin/objcopy" AND EXISTS "/bin/mv")
  set(_s10_copy "/usr/bin/objcopy")
  set(_s10_data_sections ON)
endif()

# Only the SDK package installs the application. Refresh its sibling's
# private targets even for a direct SDK build following an edit.
function(s10_use_joint)
  get_filename_component(tree "${CMAKE_BINARY_DIR}/../drdds" REALPATH)
  set(token "${tree}/s10/compatible")
  if(NOT _s10_direct OR NOT EXISTS "${token}")
    return()
  endif()
  s10_joint_key(want "${CMAKE_CURRENT_SOURCE_DIR}")
  file(READ "${token}" key)
  if(NOT want OR NOT want STREQUAL key)
    return()
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${token}")
  set(rsp "${tree}/s10/objects.rsp")
  set(stamp "${tree}/s10/ready.stamp")
  if(NOT EXISTS "${rsp}" OR NOT EXISTS "${tree}/build.ninja")
    return()
  endif()
  # Also covers builds of the SDK on its own. The check runs inside
  # the same package order. Only the link depends on ready.stamp, so
  # leave one worker available for the independent gain translation unit.
  set(products "${stamp}")
  if(_s10_data_sections)
    set(data "${tree}/s10/s10_gain_data")
    list(APPEND products "${data}")
    set(_s10_gain_data "${data}" PARENT_SCOPE)
    set(_s10_libelf "${_s10_libelf}" PARENT_SCOPE)
  endif()
  if(_s10_data_sections)
    cmake_policy(PUSH)
    cmake_policy(SET CMP0116 NEW)
    set(index "${CMAKE_CURRENT_SOURCE_DIR}/scripts/joint_inputs.py")
    find_program(_s10_python NAMES python3 REQUIRED)
    add_custom_command(OUTPUT s10.checked
      COMMAND /bin/sh -c [[n=${CMAKE_BUILD_PARALLEL_LEVEL:-1} && if [ "$n" -gt 1 ]; then n=$((n-1)); fi && exec "$0" -C "$1" -j "$n" s10_ready]]
              "${CMAKE_MAKE_PROGRAM}" "${tree}"
      COMMAND "${_s10_python}" -S "${index}" "${CMAKE_MAKE_PROGRAM}" "${tree}" s10.checked
      DEPENDS "${index}" "${tree}/build.ninja"
      DEPFILE s10.checked.d
      BYPRODUCTS ${products} VERBATIM)
    add_custom_target(s10_refresh DEPENDS s10.checked)
    cmake_policy(POP)
  else()
    add_custom_target(s10_refresh
      COMMAND /bin/sh -c [[n=${CMAKE_BUILD_PARALLEL_LEVEL:-1} && if [ "$n" -gt 1 ]; then n=$((n-1)); fi && exec "$0" -C "$1" -j "$n" s10_ready]]
              "${CMAKE_MAKE_PROGRAM}" "${tree}"
      BYPRODUCTS ${products} VERBATIM)
  endif()
  set(_s10_prepared TRUE PARENT_SCOPE)
  set(_s10_rsp "${rsp}" PARENT_SCOPE)
  set(_s10_ready "${stamp}" PARENT_SCOPE)
  message(STATUS "S10 using joint SDK objects")
endfunction()

# Share the actual CMake C++ ABI/feature probe from the same joint build.
# Limit this to the environment-selected, native system compiler. Do not
# overwrite an existing SDK detector or use one for a different toolchain.
function(s10_probe_key dst tree src)
  file(SHA256 "${tree}/CMakeFiles/${CMAKE_VERSION}/CMakeCXXCompiler.cmake" digest)
  set(py "")
  if(EXISTS "${tree}/CMakeFiles/s10_discovery/python.json")
    file(SHA256 "${tree}/CMakeFiles/s10_discovery/python.json" py)
  endif()
  string(SHA256 key
    "${_s10_data_sections}|${src}|${tree}|${CMAKE_INSTALL_PREFIX}|${CMAKE_VERSION}|${CMAKE_GENERATOR}|${CMAKE_HOST_SYSTEM_PROCESSOR}|$ENV{CXX}|$ENV{CXXFLAGS}|$ENV{LDFLAGS}|${digest}|${py}")
  set(${dst} "${key}" PARENT_SCOPE)
endfunction()

function(s10_record_cxx_probe)
  set(key disabled)
  if(CMAKE_CXX_COMPILER STREQUAL "/usr/bin/g++" AND CMAKE_CXX_COMPILER STREQUAL "$ENV{CXX}"
     AND NOT CMAKE_CXX_COMPILER_ARG1 AND CMAKE_CXX_FLAGS STREQUAL "$ENV{CXXFLAGS}"
     AND NOT CMAKE_SYSROOT AND NOT CMAKE_CXX_COMPILER_TARGET AND NOT CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN
     AND CMAKE_AR STREQUAL "/usr/bin/ar" AND CMAKE_RANLIB STREQUAL "/usr/bin/ranlib"
     AND CMAKE_LINKER STREQUAL "/usr/bin/ld")
    s10_probe_key(key "${CMAKE_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}")
  endif()
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/probe.key" CONTENT "${key}")
endfunction()

function(s10_try_cxx_probe)
  if(CMAKE_VERSION VERSION_LESS 3.20 OR NOT S10_JOINT_OBJECTS OR
     (DEFINED S10_NATIVE_HUMBLE AND NOT S10_NATIVE_HUMBLE) OR CMAKE_CROSSCOMPILING OR
     NOT "$ENV{CXX}" STREQUAL "/usr/bin/g++" OR NOT EXISTS "$ENV{CXX}" OR
     DEFINED CMAKE_CXX_COMPILER OR DEFINED CMAKE_CXX_FLAGS OR DEFINED CMAKE_CXX_COMPILER_LAUNCHER OR
     CMAKE_SYSROOT OR CMAKE_CXX_COMPILER_TARGET OR CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN OR
     DEFINED CMAKE_LINKER OR DEFINED CMAKE_AR OR DEFINED CMAKE_RANLIB OR
     DEFINED CMAKE_EXE_LINKER_FLAGS OR CMAKE_PROJECT_INCLUDE OR CMAKE_PROJECT_INCLUDE_BEFORE)
    return()
  endif()
  get_filename_component(root "${CMAKE_BINARY_DIR}/../.." REALPATH)
  set(tree "${root}/build/drdds")
  set(file "${tree}/CMakeFiles/${CMAKE_VERSION}/CMakeCXXCompiler.cmake")
  set(local "${CMAKE_PLATFORM_INFO_DIR}/CMakeCXXCompiler.cmake")
  if(EXISTS "${local}" OR NOT CMAKE_BINARY_DIR STREQUAL "${root}/build/s10_sdk_deploy" OR
     NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL "${root}/src/S10_sdk_deploy" OR
     NOT CMAKE_INSTALL_PREFIX STREQUAL "${root}/install" OR
     NOT EXISTS "${root}/install/share/colcon-core/packages/drdds" OR
     NOT EXISTS "${tree}/s10/probe.key" OR NOT EXISTS "${tree}/s10/compatible" OR
     NOT EXISTS "${file}" OR "$ENV{CXX}" IS_NEWER_THAN "${file}")
    return()
  endif()
  file(READ "${tree}/s10/probe.key" got)
  file(READ "${tree}/s10/compatible" active)
  s10_probe_key(want "${tree}" "${CMAKE_CURRENT_SOURCE_DIR}")
  if(got STREQUAL want AND NOT active STREQUAL "disabled")
    set(CMAKE_CXX_COMPILER "$ENV{CXX}" CACHE FILEPATH "CXX compiler")
    mark_as_advanced(CMAKE_CXX_COMPILER)
    configure_file("${file}" "${local}" COPYONLY)
    set(_s10_joint_python "${tree}/CMakeFiles/s10_discovery/python.json" PARENT_SCOPE)
    message(STATUS "S10 sharing this joint build's C++ detector")
  endif()
endfunction()

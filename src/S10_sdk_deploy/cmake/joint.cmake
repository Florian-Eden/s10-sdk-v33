# Explicit opt-in for a merged colcon workspace. Both packages resolve a
# common identity before the SDK can use objects from the drdds build.
function(s10_joint_enabled output)
  set(${output} "" PARENT_SCOPE)
  if(NOT S10_JAZZY_JOINT OR NOT BUILD_PLATFORM STREQUAL "arm" OR
     NOT "$ENV{ROS_DISTRO}" STREQUAL "jazzy" OR
     NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_VERSION VERSION_LESS 3.22 OR
     CMAKE_TOOLCHAIN_FILE OR CMAKE_CROSSCOMPILING OR AMENT_CMAKE_SYMLINK_INSTALL OR
     NOT CMAKE_GENERATOR STREQUAL "Ninja" OR
     NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_UNITY_BUILD)
    return()
  endif()
  get_filename_component(root "${CMAKE_BINARY_DIR}/../.." REALPATH)
  if(NOT CMAKE_BINARY_DIR STREQUAL "${root}/build/${PROJECT_NAME}" OR
     NOT CMAKE_INSTALL_PREFIX STREQUAL "${root}/install" OR
     NOT EXISTS "${root}/src/S10_sdk_deploy/main.cpp" OR
     NOT EXISTS "${root}/src/drdds/package.xml")
    return()
  endif()
  if(PROJECT_NAME STREQUAL "drdds" AND CMAKE_SOURCE_DIR STREQUAL "${root}/src/drdds")
    set(${output} TRUE PARENT_SCOPE)
  endif()
endfunction()

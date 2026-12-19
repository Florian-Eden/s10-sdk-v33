cmake_minimum_required(VERSION 3.10)

if(DEFINED S10_STAGE_PACKAGE AND S10_STAGE_PACKAGE STREQUAL CMAKE_BINARY_DIR
    AND CMAKE_BINARY_DIR MATCHES "/drdds/[.]s10-package$"
    AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(s10_sdk_deploy LANGUAGES NONE)
  find_package(ament_cmake REQUIRED)
  ament_package()
  return()
endif()

if(S10_JAZZY_JOINT AND BUILD_PLATFORM STREQUAL "arm" AND "$ENV{ROS_DISTRO}" STREQUAL "jazzy"
   AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22 AND CMAKE_GENERATOR STREQUAL "Ninja"
   AND CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT CMAKE_TOOLCHAIN_FILE
   AND NOT CMAKE_UNITY_BUILD AND NOT AMENT_CMAKE_SYMLINK_INSTALL
   AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  get_filename_component(_peer "${CMAKE_BINARY_DIR}/../drdds" REALPATH)
  if(EXISTS "${_peer}/s10/application.id" AND EXISTS "${_peer}/s10/rl_deploy")
    project(s10_sdk_deploy LANGUAGES NONE)
    include(cmake/package.cmake)
    return()
  endif()
endif()

if(_s10_subproject AND NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(s10_objects LANGUAGES CXX)
  set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "")
  set_property(DIRECTORY PROPERTY COMPILE_DEFINITIONS "")
  set_property(DIRECTORY PROPERTY INCLUDE_DIRECTORIES "")
else()
  project(s10_sdk_deploy)
endif()

# 设置C++标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 默认构建类型
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# 警告忽略和编译选项
add_definitions(-w)
add_compile_options(-fPIC)

# 配置选项
set(BUILD_PLATFORM "x86" CACHE STRING "Target platform (x86 or arm)")

if(BUILD_PLATFORM STREQUAL "arm")
  set(CMAKE_C_COMPILER "aarch64-linux-gnu-gcc")
  set(CMAKE_CXX_COMPILER "aarch64-linux-gnu-g++") 
endif()

# 查找依赖包
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
if(NOT _s10_subproject)
  find_package(drdds REQUIRED)
endif()

set(THIRD_PARTY ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

include_directories(
  include/types
  include/utils
  interface/robot
  interface/user_command
  interface/network
  state_machine
  run_policy
  ${THIRD_PARTY}/eigen/
  ${THIRD_PARTY}/gamepad/include
  ${THIRD_PARTY}/onnxruntime/${BUILD_PLATFORM}/include
)

file(GLOB_RECURSE STATE_MACHINE_SRC "state_machine/*.c*")
if(_s10_subproject)
  # The original model, gain, UDP and control objects use no drdds type.
  # Keep dependencies on the generated headers for main and the six ROS units.
  if(S10_SPLIT_GAINS)
    add_library(s10_main OBJECT)
    ament_target_dependencies(s10_main rclcpp std_msgs)
    add_library(s10_ros OBJECT main.cpp)
    ament_target_dependencies(s10_ros rclcpp std_msgs)
    target_link_libraries(s10_ros drdds__rosidl_generator_cpp)
    target_include_directories(s10_ros BEFORE PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  else()
    add_library(s10_main OBJECT main.cpp)
    ament_target_dependencies(s10_main rclcpp std_msgs)
    target_link_libraries(s10_main drdds__rosidl_generator_cpp)
  endif()
  include(cmake/compile.cmake)
  target_sources(s10_main PRIVATE ${STATE_MACHINE_SRC})
  include(cmake/program.cmake)
  return()
endif()

# 子目录
add_subdirectory(interface)

# 运行时路径设置
set(CMAKE_EXE_LINKER_FLAGS "-Wl,--disable-new-dtags")
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)


set(CMAKE_INSTALL_RPATH 
  ${THIRD_PARTY}/onnxruntime/${BUILD_PLATFORM}/lib/
  ../lib/onnxruntime/
)


# Keep the ordinary two-package colcon entry point. Ordinary arm builds
# compile all SDK objects in this package, after installing the messages.
if(BUILD_PLATFORM STREQUAL "arm" AND "$ENV{ROS_DISTRO}" STREQUAL "jazzy"
   AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.22 AND CMAKE_BUILD_TYPE STREQUAL "Release"
   AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_UNITY_BUILD
   AND CMAKE_GENERATOR MATCHES "^(Ninja|Unix Makefiles)$"
   AND rclcpp_VERSION VERSION_GREATER_EQUAL 28 AND rclcpp_VERSION VERSION_LESS 29)
  option(S10_SPLIT_GAINS "Split initialization statements in the build directory" ON)
  add_library(s10_main OBJECT main.cpp)
  ament_target_dependencies(s10_main rclcpp std_msgs drdds)
  include(cmake/compile.cmake)
  target_sources(s10_main PRIVATE ${STATE_MACHINE_SRC})
  add_executable(rl_deploy $<TARGET_OBJECTS:s10_main>)
  set_property(TARGET rl_deploy PROPERTY LINKER_LANGUAGE CXX)
else()
  add_executable(rl_deploy main.cpp ${STATE_MACHINE_SRC})
endif()

add_library(onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime PROPERTIES IMPORTED_LOCATION "${THIRD_PARTY}/onnxruntime//${BUILD_PLATFORM}/lib/libonnxruntime.so")

ament_target_dependencies(rl_deploy
  rclcpp
  std_msgs
  drdds
)
if(BUILD_PLATFORM STREQUAL "arm")
  target_link_libraries(rl_deploy
    interface
    onnxruntime
    -lpthread
    -lm
    -lrt
    -ldl
    -lstdc++
  )
else()
  target_link_libraries(rl_deploy
    interface
    onnxruntime
    -lpthread
    -lm
    -lrt
    -ldl
    -lstdc++
  )
endif()


install(TARGETS rl_deploy
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()

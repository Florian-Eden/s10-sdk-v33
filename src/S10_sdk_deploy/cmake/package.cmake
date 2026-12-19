# This package installs the application compiled in this workspace's shared graph.
set(BUILD_PLATFORM "arm" CACHE STRING "Target platform")
set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type")
include(cmake/identity.cmake)
s10_fingerprint(want "${CMAKE_SOURCE_DIR}" "${_peer}")
file(READ "${_peer}/s10/application.id" actual)
if(NOT actual STREQUAL want OR NOT EXISTS "${_peer}/build.ninja" OR
   NOT EXISTS "${CMAKE_INSTALL_PREFIX}/share/drdds/cmake/drddsConfig.cmake")
  message(FATAL_ERROR "Reconfigure both packages with the same options in a fresh merged workspace.")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_peer}/s10/application.id")
include(cmake/stage.cmake)
s10_package_ready("${_peer}" _s10_ready)
if(NOT _s10_ready)
  message(STATUS "Generating SDK metadata with local ament")
  find_package(ament_cmake REQUIRED)
endif()
add_custom_target(rl_deploy ALL
  COMMAND "${CMAKE_COMMAND}" --build "${_peer}" --target rl_deploy
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_peer}/s10/rl_deploy" "${CMAKE_BINARY_DIR}/rl_deploy"
  VERBATIM)
install(CODE [[
  set(_previous "$ENV{CMAKE_INSTALL_ALWAYS}")
  set(ENV{CMAKE_INSTALL_ALWAYS} 1)
]])
install(PROGRAMS "${CMAKE_BINARY_DIR}/rl_deploy" DESTINATION lib/${PROJECT_NAME})
if(_s10_ready)
  message(STATUS "Verified the ament install script and its inputs")
  install(SCRIPT "${_peer}/.s10-package/cmake_install.cmake")
else()
  ament_package()
endif()
install(CODE [[
  set(ENV{CMAKE_INSTALL_ALWAYS} "${_previous}")
  unset(_previous)
]])

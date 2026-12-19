# One graph for all original translation units and the final link.
add_subdirectory(interface)
if(TARGET s10_ros)
  add_executable(rl_deploy $<TARGET_OBJECTS:s10_ros> $<TARGET_OBJECTS:s10_main>)
else()
  add_executable(rl_deploy $<TARGET_OBJECTS:s10_main>)
endif()
set_target_properties(rl_deploy PROPERTIES LINKER_LANGUAGE CXX
  BUILD_WITH_INSTALL_RPATH ON
  INSTALL_RPATH "${THIRD_PARTY}/onnxruntime/${BUILD_PLATFORM}/lib/;../lib/onnxruntime/;$<TARGET_FILE_DIR:rclcpp::rclcpp>;${CMAKE_INSTALL_PREFIX}/lib")
target_link_options(rl_deploy PRIVATE "-Wl,--disable-new-dtags")
ament_target_dependencies(rl_deploy rclcpp std_msgs)
add_library(onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime PROPERTIES IMPORTED_LOCATION "${THIRD_PARTY}/onnxruntime//${BUILD_PLATFORM}/lib/libonnxruntime.so")
target_link_libraries(rl_deploy
  drdds__rosidl_typesupport_fastrtps_c drdds__rosidl_typesupport_introspection_c
  drdds__rosidl_typesupport_fastrtps_cpp drdds__rosidl_typesupport_introspection_cpp
  drdds__rosidl_typesupport_cpp drdds__rosidl_typesupport_c drdds__rosidl_generator_py
  interface onnxruntime -lpthread -lm -lrt -ldl -lstdc++)
include(cmake/identity.cmake)
s10_fingerprint(signature "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/application.id" CONTENT "${signature}")

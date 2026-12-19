if(_s10_jazzy)
  # Keep the installed ROS parser, templates, generator arguments and diagnostics.
  foreach(backend generator_type_description generator_c generator_cpp generator_py generator_rs
      typesupport_c typesupport_cpp typesupport_fastrtps_c typesupport_fastrtps_cpp
      typesupport_introspection_c typesupport_introspection_cpp)
    set(pkg "rosidl_${backend}")
    if(EXISTS "${${pkg}_BIN}")
      set(_s10_generator "${${pkg}_BIN}")
      list(APPEND ${pkg}_GENERATOR_FILES "${_s10_generator}")
      set(${pkg}_BIN "${CMAKE_CURRENT_BINARY_DIR}/s10_${pkg}.py")
      configure_file(cmake/s10_jazzy_generator.py.in "${${pkg}_BIN}" @ONLY)
    endif()
  endforeach()
endif()

# ROS waits for all libraries before it generates Python bindings.
# For drdds the IDLs are real configure-time outputs (no generated actions).
# Retain the complete file dependency list. Only remove the redundant target
# dependency for the known rule and only in this private build directory.
if(EXISTS "${rosidl_generator_py_DIR}/custom_command.cmake" AND
   EXISTS "${rosidl_generator_py_DIR}/rosidl_generator_py_generate_interfaces.cmake")
  set(_s10_rule "${rosidl_generator_py_DIR}/custom_command.cmake")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_s10_rule}")
  file(READ "${_s10_rule}" _s10_command)
  string(REPLACE [[DEPENDS ${target_dependencies} ${rosidl_generate_interfaces_TARGET}]]
                 [[DEPENDS ${target_dependencies} ${rosidl_generate_interfaces_ABS_IDL_FILES}]]
                 _s10_early "${_s10_command}")
  if(NOT _s10_early STREQUAL _s10_command)
    set(_s10_py_dir "${rosidl_generator_py_DIR}")
    set(rosidl_generator_py_DIR "${CMAKE_CURRENT_BINARY_DIR}/s10_py_rule")
    configure_file("${_s10_py_dir}/rosidl_generator_py_generate_interfaces.cmake"
                   "${rosidl_generator_py_DIR}/rosidl_generator_py_generate_interfaces.cmake" COPYONLY)
    file(WRITE "${rosidl_generator_py_DIR}/custom_command.cmake" "${_s10_early}")
  endif()
endif()

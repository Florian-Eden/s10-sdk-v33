# All generators, typesupport libraries and their installs stay in the rosidl graph.
foreach(backend generator_c generator_py typesupport_c typesupport_cpp
    typesupport_fastrtps_c typesupport_fastrtps_cpp
    typesupport_introspection_c typesupport_introspection_cpp)
  set(lib "drdds__rosidl_${backend}")
  if(TARGET ${lib})
    if(CMAKE_GENERATOR STREQUAL "Ninja" AND backend MATCHES "^typesupport_fastrtps_")
      # Both Fast DDS generators read IDL files and templates. Compiling
      # their outputs still requires the completed C and C++ bindings.
      get_target_property(generated ${lib} SOURCES)
      add_custom_target(${lib}_sources ALL DEPENDS ${generated})
      add_dependencies(${lib}_sources drdds__rosidl_generator_type_description)
      add_dependencies(${lib} ${lib}_sources)
    endif()
    if(backend STREQUAL "typesupport_fastrtps_cpp" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      # The generated Fast DDS sources redeclare nested-message functions.
      # Scope this one diagnostic to these generated includes.
      set_target_properties(${lib} PROPERTIES
        UNITY_BUILD_CODE_BEFORE_INCLUDE [[
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wredundant-decls"]]
        UNITY_BUILD_CODE_AFTER_INCLUDE "#pragma GCC diagnostic pop")
    endif()
    if(backend STREQUAL "typesupport_introspection_cpp")
      get_target_property(sources ${lib} SOURCES)
      set(first ${sources})
      list(FILTER first INCLUDE REGEX "/(meta_type|joint_data(_cmd)?|.*_value)__type_support.cpp$")
      list(REMOVE_ITEM sources ${first})
      set_property(TARGET ${lib} PROPERTY SOURCES ${first} ${sources})
    endif()
    set_target_properties(${lib} PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 0)
    if(backend STREQUAL "generator_c")
      get_target_property(descriptions ${lib} SOURCES)
      list(FILTER descriptions INCLUDE REGEX "__description[.]c$")
      set_source_files_properties(${descriptions} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
      set_target_properties(${lib} PROPERTIES UNITY_BUILD_BATCH_SIZE 16)
    endif()
  endif()
endforeach()

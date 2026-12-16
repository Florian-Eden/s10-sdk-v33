cmake_minimum_required(VERSION 3.5)
# Retain installation and missing-output recovery. Suppress per-file
# status lines for the hundreds of unchanged generated files.
if(S10_BUILD_DRDDS AND NOT S10_PIPELINE AND NOT DEFINED CMAKE_INSTALL_MESSAGE)
  set(CMAKE_INSTALL_MESSAGE LAZY)
endif()

if(S10_BUILD_DRDDS AND NOT S10_PIPELINE AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.21 AND "$ENV{ROS_DISTRO}" STREQUAL "humble"
   AND NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED ENV{CMAKE_TOOLCHAIN_FILE} AND
   CMAKE_GENERATOR STREQUAL "Ninja" AND NOT EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt")
  project(drdds LANGUAGES NONE)
  include(cmake/s10_discovery.cmake)
  s10_discover()
  enable_language(C CXX)
else()
  project(drdds)
endif()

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

if(S10_BUILD_DRDDS AND CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  include("${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy/scripts/cmake/s10_python.cmake" OPTIONAL)
endif()
find_package(ament_cmake REQUIRED)
if(_s10_probe_dir AND _s10_probe_python STREQUAL Python3_EXECUTABLE AND
   _s10_probe_xml STREQUAL "${ament_cmake_core_DIR}/core/package_xml_2_cmake.py")
  macro(_ament_package_xml dest_dir)
    if(PROJECT_NAME STREQUAL "drdds" AND NOT "${ARGN}" AND
       "${_s10_probe_dir}/package.cmake" IS_NEWER_THAN "${PROJECT_SOURCE_DIR}/package.xml" AND
       "${_s10_probe_dir}/package.cmake" IS_NEWER_THAN "${_s10_probe_xml}")
      set(PACKAGE_XML_DIRECTORY "${PROJECT_SOURCE_DIR}")
      stamp("${PROJECT_SOURCE_DIR}/package.xml")
      stamp("${_s10_probe_xml}")
      file(MAKE_DIRECTORY "${dest_dir}")
      configure_file("${_s10_probe_dir}/package.cmake" "${dest_dir}/package.cmake" COPYONLY)
      include("${dest_dir}/package.cmake")
      message(STATUS "S10 parallel package.xml for drdds")
    else()
      __ament_package_xml("${dest_dir}" ${ARGN})
    endif()
  endmacro()
endif()
if(S10_BUILD_DRDDS AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.20 AND
   NOT CMAKE_CROSSCOMPILING AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
   Python3_INTERPRETER_ID STREQUAL "Python" AND Python3_VERSION_MAJOR EQUAL 3 AND
   Python3_VERSION_MINOR EQUAL 10 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/s10_generator.py.in" AND
   EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy/scripts/bytecode.py" AND
   EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy/scripts/rosgen.py" AND
   CMAKE_GENERATOR STREQUAL "Ninja" AND NOT AMENT_CMAKE_SYMLINK_INSTALL AND
   CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR AND "$ENV{ROS_DISTRO}" STREQUAL "humble")
  set(_s10_colcon TRUE)
endif()
if(S10_BUILD_DRDDS AND (NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR OR _s10_colcon))
  set(_s10_joint_build TRUE)
  # rosidl normalizes each absolute IDL path once per generator. Use native
  # path normalization within this subdirectory on the joint build path.
  function(normalize_path out path)
    cmake_path(NORMAL_PATH path OUTPUT_VARIABLE normalized)
    set(${out} "${normalized}" PARENT_SCOPE)
  endfunction()
endif()
# Opt-in native joint build. Only the installed SDK package owns the
# executable. The ROS exports and the drdds installation remain unchanged.
if(_s10_colcon AND NOT S10_PIPELINE AND
   EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy/scripts/cmake/s10_joint.cmake")
  option(S10_NATIVE_HUMBLE "Use the native Humble transport" ON)
  get_filename_component(_s10_sdk "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy" REALPATH)
  set(_s10_source "${CMAKE_CURRENT_SOURCE_DIR}")
  set(_s10_config "${drdds_DIR}")
  include("${_s10_sdk}/scripts/cmake/s10_joint.cmake")
  if(S10_JOINT_OBJECTS)
    set(_s10_prepare_objects ON)
    include("${_s10_sdk}/scripts/cmake/s10_native.cmake")
    if(_s10_direct)
      s10_joint_key(_s10_joint_key "${_s10_sdk}")
    endif()
  endif()
endif()
find_package(rosidl_default_generators REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)

file(GLOB_RECURSE MSG_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/msg" "msg/*.msg")
list(TRANSFORM MSG_FILES PREPEND "msg/")

file(GLOB_RECURSE SRV_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/srv" "srv/*.srv")
list(TRANSFORM SRV_FILES PREPEND "srv/")

if((_s10_joint_build AND S10_PIPELINE) OR _s10_colcon)
  # The separate bytecode edge produces the same .pyc paths from this
  # build's generated .py files. Retain the ament hooks and egg metadata.
  find_package(ament_cmake_python REQUIRED)
  macro(ament_python_install_package)
    _ament_cmake_python_register_environment_hook()
    _ament_cmake_python_install_package(${ARGN} SKIP_COMPILE)
  endmacro()

endif()

if(_s10_joint_build AND S10_PIPELINE)
  # The generator reads .msg and .srv once. The export step runs in parallel,
  # and can use its real IDLs as soon as they are complete. Fall back to the
  # normal adapter if they are not ready yet.
  set(_ready "${S10_PIPELINE}/rosidl_adapter/ready")
  foreach(src IN LISTS MSG_FILES SRV_FILES)
    if("${CMAKE_CURRENT_SOURCE_DIR}/${src}" IS_NEWER_THAN "${_ready}")
      unset(_ready)
      break()
    endif()
  endforeach()
  if(_ready AND EXISTS "${_ready}")
    function(rosidl_adapt_interfaces out arguments_file)
      set(tuples)
      foreach(src IN LISTS MSG_FILES SRV_FILES)
        string(REGEX REPLACE "[.](msg|srv)$" ".idl" idl "${src}")
        list(APPEND tuples "${S10_PIPELINE}/rosidl_adapter/drdds:${idl}")
      endforeach()
      set(${out} "${tuples}" PARENT_SCOPE)
    endfunction()
  endif()
endif()

if(_s10_colcon)
  # Each backend keeps its original CMake outputs, template set and arguments.
  # Reuse the standalone parser only when it reproduces the actual adapter IDL.
  set(_s10_scripts "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy/scripts")
  # Render each interface with the installed ROS adapter, reusing only
  # the parsed template inside this one configure-time process.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_s10_scripts}/rosgen.py")
  function(rosidl_adapt_interfaces out arguments_file)
    cmake_parse_arguments(ARG "" "TARGET" "" ${ARGN})
    if(ARG_UNPARSED_ARGUMENTS OR NOT ARG_TARGET)
      _rosidl_adapt_interfaces(tuples "${arguments_file}" ${ARGN})
    else()
      set(idls "${CMAKE_CURRENT_BINARY_DIR}/rosidl_adapter/${ARG_TARGET}.idls")
      set(status 1)
      if(_s10_probe_dir AND _s10_probe_python STREQUAL Python3_EXECUTABLE AND
         ARG_TARGET STREQUAL "drdds" AND EXISTS "${idls}")
        file(SHA256 "${arguments_file}" want)
        file(SHA256 "${_s10_probe_dir}/adapter.json" got)
        if(got STREQUAL want)
          set(status 0)
          foreach(src IN LISTS MSG_FILES SRV_FILES)
            if("${CMAKE_CURRENT_SOURCE_DIR}/${src}" IS_NEWER_THAN "${idls}")
              set(status 1)
            endif()
          endforeach()
        endif()
      endif()
      if(status EQUAL 0)
        message(STATUS "S10 parallel IDLs for drdds")
      else()
        execute_process(
          COMMAND "${Python3_EXECUTABLE}" -B -S "${_s10_scripts}/rosgen.py" --adapt
          --package-name "${PROJECT_NAME}" --arguments-file "${arguments_file}"
          --output-dir "${CMAKE_CURRENT_BINARY_DIR}/rosidl_adapter/${PROJECT_NAME}"
          --output-file "${idls}"
          RESULT_VARIABLE status OUTPUT_QUIET ERROR_VARIABLE error)
      endif()
      if(status EQUAL 0)
        file(STRINGS "${idls}" tuples)
        message(STATUS "S10 shared IDL templates in ${ARG_TARGET}")
      else()
        message(STATUS "S10 retrying with standard ROS adapter")
        _rosidl_adapt_interfaces(tuples "${arguments_file}" ${ARGN})
      endif()
    endif()
    set(${out} ${tuples} PARENT_SCOPE)
  endfunction()

  foreach(backend generator_c generator_cpp generator_py generator_rs
      typesupport_c typesupport_cpp typesupport_fastrtps_c typesupport_fastrtps_cpp
      typesupport_introspection_c typesupport_introspection_cpp)
    set(pkg "rosidl_${backend}")
    if(EXISTS "${${pkg}_BIN}")
      set(_s10_generator "${${pkg}_BIN}")
      list(APPEND ${pkg}_GENERATOR_FILES "${_s10_generator}" "${_s10_scripts}/rosgen.py")
      set(${pkg}_BIN "${CMAKE_CURRENT_BINARY_DIR}/s10_${pkg}.py")
      configure_file(cmake/s10_generator.py.in "${${pkg}_BIN}" @ONLY)
    endif()
  endforeach()
endif()

# Humble waits for all libraries before it generates Python bindings.
# For drdds the IDLs are real configure-time outputs (no generated actions).
# Retain the complete file dependency list. Only remove the redundant target
# dependency for the known rule and only in this private build directory.
if(_s10_colcon AND EXISTS "${rosidl_generator_py_DIR}/custom_command.cmake" AND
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

if(_s10_joint_build AND (S10_PIPELINE OR _s10_joint_key) AND "$ENV{ROS_DISTRO}" STREQUAL "humble")
  # Keep Humble's argument order and layout. Join each array once and
  # write each file once. Let ROS handle unknown arguments and diagnostics.
  function(rosidl_write_generator_arguments output)
    set(scalars PACKAGE_NAME OUTPUT_DIR TEMPLATE_DIR)
    set(arrays IDL_TUPLES NON_IDL_TUPLES ROS_INTERFACE_FILES ROS_INTERFACE_DEPENDENCIES
               TARGET_DEPENDENCIES ADDITIONAL_FILES)
    cmake_parse_arguments(arg "" "${scalars}" "${arrays}" ${ARGN})
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_PACKAGE_NAME OR
       NOT (arg_IDL_TUPLES OR arg_NON_IDL_TUPLES OR arg_ROS_INTERFACE_FILES))
      _rosidl_write_generator_arguments("${output}" ${ARGN})
      return()
    endif()
    set(document "{")
    set(sep "\n")
    foreach(field IN LISTS scalars arrays)
      if(arg_${field})
        string(TOLOWER "${field}" key)
        string(REPLACE "\\" "\\\\" value "${arg_${field}}")
        string(APPEND document "${sep}  \"${key}\": ")
        if(field IN_LIST arrays)
          list(JOIN value "\",\n    \"" body)
          string(APPEND document "[\n    \"${body}\"\n  ]")
        else()
          string(APPEND document "\"${value}\"")
        endif()
        set(sep ",\n")
      endif()
    endforeach()
    get_filename_component(parent "${output}" DIRECTORY)
    file(MAKE_DIRECTORY "${parent}")
    file(WRITE "${output}" "${document}\n}\n")
  endfunction()
endif()

rosidl_generate_interfaces(${PROJECT_NAME}
  ${MSG_FILES}
  ${SRV_FILES}
  DEPENDENCIES geometry_msgs std_msgs sensor_msgs
)
if(_s10_py_dir)
  set(rosidl_generator_py_DIR "${_s10_py_dir}")
endif()

if(_s10_joint_build AND S10_PIPELINE)
  install(DIRECTORY "${S10_PIPELINE}/../bytecode/" DESTINATION "${PYTHON_INSTALL_DIR}/drdds")
endif()

# The Humble ament Python egg target always invokes setuptools. Depend on
# its real module list and setup script. Leave the regular target available
# for manual invocation and other generators. The standalone pipeline
# supplies an independent rule for the same metadata.
if(NOT S10_PIPELINE AND NOT AMENT_CMAKE_SYMLINK_INSTALL AND
   CMAKE_GENERATOR STREQUAL "Ninja" AND TARGET drdds__py AND
   TARGET ament_cmake_python_build_drdds_egg AND
   "$ENV{ROS_DISTRO}" STREQUAL "humble")
  set(_s10_py "${CMAKE_CURRENT_BINARY_DIR}/rosidl_generator_py/drdds")
  set(_s10_egg "${CMAKE_CURRENT_BINARY_DIR}/ament_cmake_python/drdds")
  set(_s10_modules "${_s10_py}/__init__.py")
  foreach(src IN LISTS MSG_FILES SRV_FILES)
    get_filename_component(group "${src}" DIRECTORY)
    get_filename_component(stem "${src}" NAME_WE)
    string_camel_case_to_lower_case_underscore("${stem}" module)
    list(APPEND _s10_modules "${_s10_py}/${group}/_${module}.py"
         "${_s10_py}/${group}/__init__.py")
  endforeach()
  list(REMOVE_DUPLICATES _s10_modules)
  if(_s10_colcon)
    # Compile bytecode only when the Python modules change. Keep installation
    # paths in the code objects and declare each cache file to Ninja.
    set(_s10_cache "${CMAKE_CURRENT_BINARY_DIR}/s10_python")
    set(_s10_pyc "")
    foreach(f IN LISTS _s10_modules)
      file(RELATIVE_PATH rel "${_s10_py}" "${f}")
      get_filename_component(group "${rel}" DIRECTORY)
      get_filename_component(module "${rel}" NAME_WE)
      list(APPEND _s10_pyc "${_s10_cache}/${group}/__pycache__/${module}.cpython-${Python3_VERSION_MAJOR}${Python3_VERSION_MINOR}.pyc")
    endforeach()
    set(_s10_compile "${CMAKE_CURRENT_SOURCE_DIR}/../S10_sdk_deploy/scripts/bytecode.py")
    add_custom_command(OUTPUT "${_s10_cache}.stamp" BYPRODUCTS ${_s10_pyc}
      COMMAND Python3::Interpreter -S "${_s10_compile}" "${_s10_py}" "${_s10_cache}"
              "${CMAKE_INSTALL_PREFIX}/${PYTHON_INSTALL_DIR}/drdds"
      COMMAND "${CMAKE_COMMAND}" -E touch "${_s10_cache}.stamp"
      DEPENDS drdds__py ${_s10_modules} "${_s10_compile}" VERBATIM)
    add_custom_target(drdds_python_bytecode ALL DEPENDS "${_s10_cache}.stamp")
    install(DIRECTORY "${_s10_cache}/" DESTINATION "${PYTHON_INSTALL_DIR}/drdds")
  endif()
  set(_s10_pkg_info "")
  foreach(item PKG-INFO SOURCES.txt dependency_links.txt top_level.txt)
    list(APPEND _s10_pkg_info "${_s10_egg}/drdds.egg-info/${item}")
  endforeach()
  set_property(TARGET ament_cmake_python_build_drdds_egg PROPERTY EXCLUDE_FROM_ALL TRUE)
  add_custom_command(OUTPUT "${_s10_egg}/metadata.stamp"
    BYPRODUCTS ${_s10_pkg_info}
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_s10_py}" "${_s10_egg}/drdds"
    COMMAND Python3::Interpreter setup.py egg_info
    COMMAND "${CMAKE_COMMAND}" -E touch "${_s10_egg}/metadata.stamp"
    DEPENDS drdds__py ${_s10_modules} "${_s10_egg}/setup.py" "${CMAKE_CURRENT_SOURCE_DIR}/package.xml"
    WORKING_DIRECTORY "${_s10_egg}" VERBATIM)
  add_custom_target(drdds_python_metadata ALL DEPENDS "${_s10_egg}/metadata.stamp")
endif()

ament_export_dependencies(rosidl_default_runtime)
if(_s10_joint_build)
  # Compile each generated library in one translation unit. Keep the generators,
  # separate typesupport libraries and install/export rules intact.
  foreach(backend generator_c generator_py typesupport_c typesupport_cpp
      typesupport_fastrtps_c typesupport_fastrtps_cpp
      typesupport_introspection_c typesupport_introspection_cpp)
    set(lib "${PROJECT_NAME}__rosidl_${backend}")
    if(TARGET ${lib})
      if(backend MATCHES "^typesupport_" AND CMAKE_GENERATOR STREQUAL "Ninja")
        # IDL -> typesupport sources does not require compiled libraries.
        get_target_property(generated ${lib} SOURCES)
        add_custom_target(${lib}_sources ALL DEPENDS ${generated})
      endif()
      if(backend STREQUAL "typesupport_fastrtps_cpp")
        # Composite messages redeclare their dependencies in generated code.
        get_target_property(composites ${lib} SOURCES)
        list(FILTER composites INCLUDE REGEX "/(battery_data|gamepad_data|imu_data|joints_data(_cmd)?(_value)?|steer)__type_support.cpp$")
        set_source_files_properties(${composites} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
        # Build the shared Fast CDR header once, locally in this clean tree.
        if(_s10_joint_key AND "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[1-8]$" AND
           CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
          target_precompile_headers(${lib} PRIVATE
            <limits> <stdexcept> <string> <fastcdr/Cdr.h>
            <rosidl_typesupport_cpp/message_type_support.hpp>
            <rosidl_typesupport_fastrtps_cpp/identifier.hpp>
            <rosidl_typesupport_fastrtps_cpp/message_type_support.h>
            <rosidl_typesupport_fastrtps_cpp/message_type_support_decl.hpp>
            <rosidl_typesupport_fastrtps_cpp/wstring_conversion.hpp>)
        endif()
      elseif(backend STREQUAL "typesupport_introspection_cpp")
        # Define template specializations before messages that refer to them.
        get_target_property(sources ${lib} SOURCES)
        set(first ${sources})
        list(FILTER first INCLUDE REGEX "/(meta_type|joint_data(_cmd)?|.*_value)__type_support.cpp$")
        list(REMOVE_ITEM sources ${first})
        set_property(TARGET ${lib} PROPERTY SOURCES ${first} ${sources})
      endif()
      set_target_properties(${lib} PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 0)
      if(_s10_joint_key AND backend STREQUAL "typesupport_introspection_cpp" AND
         NOT "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[1-8]$")
        set_target_properties(${lib} PROPERTIES UNITY_BUILD_BATCH_SIZE 7)
      endif()
      # Release optimization of 21 generated C bindings in one translation
      # unit can outlast the entire SDK. Keep large batches on small hosts.
      if(_s10_joint_key AND CMAKE_BUILD_TYPE STREQUAL "Release" AND
         "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[0-9]+$" AND
         "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" GREATER_EQUAL 24)
        if(backend STREQUAL "generator_c")
          set_target_properties(${lib} PROPERTIES UNITY_BUILD_BATCH_SIZE 7)
        elseif(backend STREQUAL "generator_py")
          set_target_properties(${lib} PROPERTIES UNITY_BUILD_BATCH_SIZE 11)
        endif()
      endif()
    endif()
  endforeach()
endif()
if(_s10_joint_build AND NOT _s10_colcon)
  # Both packages generate identically named local_setup files on Humble.
  set(CMAKE_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
  if(NOT CMAKE_BUILD_TYPE)
    install(CODE "set(CMAKE_INSTALL_CONFIG_NAME \"\")")
  endif()
endif()
ament_package()


if(_s10_colcon AND _s10_joint_key AND TARGET drdds__rosidl_generator_c)
  add_subdirectory("${_s10_sdk}" s10)
elseif(_s10_colcon AND EXISTS "${CMAKE_CURRENT_BINARY_DIR}/s10/compatible")
  file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/s10/compatible" CONTENT "disabled")
endif()

# On the native Humble path the interface generators repeatedly request
# the same interpreter. Read its version, extension ABI and install path
# in one invocation. Keep normal discovery for custom or mixed toolchains.
if(NOT S10_BUILD_DRDDS OR S10_PIPELINE OR CMAKE_CROSSCOMPILING OR CMAKE_TOOLCHAIN_FILE OR
   CMAKE_VERSION VERSION_LESS 3.21 OR NOT CMAKE_GENERATOR STREQUAL "Ninja" OR
   NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT "$ENV{ROS_DISTRO}" STREQUAL "humble" OR
   TARGET Python3::Interpreter OR DEFINED Python3_ROOT_DIR OR DEFINED ENV{Python3_ROOT_DIR} OR DEFINED Python3_FIND_ABI OR
   DEFINED Python3_EXECUTABLE OR DEFINED PYTHON_EXECUTABLE OR DEFINED Python3_DIR OR
   DEFINED Python3_FIND_IMPLEMENTATIONS OR DEFINED Python3_FIND_STRATEGY OR
   DEFINED Python3_FIND_VIRTUALENV OR DEFINED Python3_FIND_UNVERSIONED_NAMES OR
   DEFINED ENV{VIRTUAL_ENV} OR DEFINED ENV{CONDA_PREFIX})
  return()
endif()
find_program(_s10_python NAMES python3 NO_CACHE)
if(NOT _s10_python)
  return()
endif()
# Use only the fresh merged workspace's native interpreter probe. Honor
# the normal per-package probe for custom environments or a reconfigure.
unset(_s10_info)
unset(_s10_info_path)
if(_s10_python STREQUAL "/usr/bin/python3" AND NOT EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt" AND
   NOT DEFINED ENV{PYTHONHOME} AND NOT DEFINED ENV{_PYTHON_SYSCONFIGDATA_NAME} AND
   NOT DEFINED ENV{PYTHONPLATLIBDIR} AND NOT DEFINED ENV{PYTHONUSERBASE})
  if(_s10_probe_dir AND _s10_probe_python STREQUAL _s10_python)
    set(_s10_info_path "${_s10_probe_dir}/python.json")
  elseif(_s10_joint_python)
    set(_s10_info_path "${_s10_joint_python}")
  endif()
  if(_s10_info_path AND EXISTS "${_s10_info_path}" AND
     NOT "${_s10_python}" IS_NEWER_THAN "${_s10_info_path}")
    file(READ "${_s10_info_path}" _s10_info)
    string(JSON _s10_n ERROR_VARIABLE _s10_bad LENGTH "${_s10_info}")
    if(_s10_bad OR NOT _s10_n EQUAL 3)
      unset(_s10_info)
    else()
      message(STATUS "S10 parallel Python probe in ${PROJECT_NAME}")
    endif()
  endif()
endif()
if(NOT _s10_info)
  execute_process(COMMAND "${_s10_python}" -c [[
import json, os, sys, sysconfig
if sys.implementation.name != "cpython" or sys.version_info[:2] != (3, 10):
    sys.exit(1)
prefix = sys.argv[1]
pure = os.path.relpath(sysconfig.get_path("purelib", vars={"base": prefix}), prefix)
print(json.dumps([".".join(map(str, sys.version_info[:3])), sysconfig.get_config_var("SOABI"), pure]))
]] "${CMAKE_INSTALL_PREFIX}"
    RESULT_VARIABLE _s10_status OUTPUT_VARIABLE _s10_info OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT _s10_status EQUAL 0)
    return()
  endif()
endif()
string(JSON _s10_version ERROR_VARIABLE _s10_error GET "${_s10_info}" 0)
if(_s10_error OR NOT _s10_version MATCHES "^3[.]10[.][0-9]+$")
  return()
endif()
string(JSON _s10_abi GET "${_s10_info}" 1)
string(JSON _s10_dir GET "${_s10_info}" 2)
if(NOT _s10_abi OR NOT _s10_dir)
  return()
endif()
set(S10_PYTHON "${_s10_python}")
set(S10_PY_VERSION "${_s10_version}")
if(NOT DEFINED PYTHON_SOABI)
  set(PYTHON_SOABI "${_s10_abi}")
endif()
if(NOT DEFINED PYTHON_INSTALL_DIR)
  set(PYTHON_INSTALL_DIR "${_s10_dir}")
endif()
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")
message(STATUS "S10 sharing Python ${S10_PY_VERSION} interpreter discovery in ${PROJECT_NAME}")

if(_s10_info_path AND NOT _s10_bad AND NOT EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt")
  include("${CMAKE_CURRENT_LIST_DIR}/s10_templates.cmake")
endif()

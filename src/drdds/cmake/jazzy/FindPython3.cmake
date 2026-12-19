# rosidl in Jazzy asks for Interpreter once per backend. Reuse only the
# current configuration's resolved system interpreter and its real properties.
# Development, NumPy, version and non-default requests always use FindPython3.
if(Python3_FIND_COMPONENTS STREQUAL "Interpreter" AND NOT Python3_FIND_VERSION
   AND Python3_Interpreter_FOUND AND Python3_VERSION AND TARGET Python3::Interpreter
   AND Python3_EXECUTABLE STREQUAL "/usr/bin/python3"
   AND NOT DEFINED Python3_ROOT_DIR AND NOT DEFINED ENV{Python3_ROOT_DIR}
   AND NOT DEFINED ENV{VIRTUAL_ENV} AND NOT DEFINED ENV{CONDA_PREFIX}
   AND NOT DEFINED Python3_FIND_ABI AND NOT DEFINED Python3_FIND_IMPLEMENTATIONS)
  get_target_property(_s10_python_path Python3::Interpreter IMPORTED_LOCATION)
  if(_s10_python_path STREQUAL Python3_EXECUTABLE)
    set(Python3_FOUND TRUE)
    return()
  endif()
endif()
include("${CMAKE_ROOT}/Modules/FindPython3.cmake")

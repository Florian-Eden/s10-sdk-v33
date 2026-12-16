# Humble's Python generator requests this older module twice.
if(TARGET Python3::Interpreter AND Python3_VERSION AND
    NOT PythonInterp_FIND_VERSION_EXACT AND
    NOT Python3_VERSION VERSION_LESS PythonInterp_FIND_VERSION)
  set(PYTHON_EXECUTABLE "${Python3_EXECUTABLE}")
  set(PYTHON_VERSION_STRING "${Python3_VERSION}")
  foreach(part MAJOR MINOR PATCH)
    set(PYTHON_VERSION_${part} "${Python3_VERSION_${part}}")
  endforeach()
  set(PYTHONINTERP_FOUND TRUE)
  set(PythonInterp_FOUND TRUE)
  return()
endif()
include("${CMAKE_ROOT}/Modules/FindPythonInterp.cmake")

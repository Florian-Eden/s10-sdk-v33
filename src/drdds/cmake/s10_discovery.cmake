# Fresh native joint build only. Run the two normal project() detections
# concurrently with real package and interface conversion. No prior
# generated files are accepted as input. The parent checks the results
# before enabling the languages. All other setups use normal discovery.
function(s10_discover)
  get_filename_component(root "${CMAKE_BINARY_DIR}/../.." REALPATH)
  if(NOT CMAKE_BINARY_DIR STREQUAL "${root}/build/drdds" OR
     NOT CMAKE_SOURCE_DIR STREQUAL "${root}/src/drdds" OR
     NOT CMAKE_INSTALL_PREFIX STREQUAL "${root}/install" OR
     NOT CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$" OR
     AMENT_CMAKE_SYMLINK_INSTALL OR CMAKE_UNITY_BUILD OR
     (DEFINED S10_JOINT_OBJECTS AND NOT S10_JOINT_OBJECTS) OR
     (DEFINED S10_NATIVE_HUMBLE AND NOT S10_NATIVE_HUMBLE))
    return()
  endif()
  set(stage "${CMAKE_BINARY_DIR}/CMakeFiles/s10_discovery")
  if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_CROSSCOMPILING OR
     NOT CMAKE_GENERATOR STREQUAL "Ninja" OR NOT BUILD_PLATFORM STREQUAL "x86" OR
     NOT "$ENV{CC}" STREQUAL "/usr/bin/gcc" OR NOT "$ENV{CXX}" STREQUAL "/usr/bin/g++" OR
     NOT "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" MATCHES "^[0-9]+$" OR
     "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" LESS 4 OR CMAKE_TOOLCHAIN_FILE OR
     EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt" OR EXISTS "${stage}" OR
     DEFINED CMAKE_C_COMPILER OR DEFINED CMAKE_CXX_COMPILER OR DEFINED CMAKE_C_FLAGS OR
     DEFINED CMAKE_CXX_FLAGS OR DEFINED CMAKE_C_COMPILER_LAUNCHER OR
     DEFINED CMAKE_CXX_COMPILER_LAUNCHER OR DEFINED CMAKE_EXE_LINKER_FLAGS OR
     CMAKE_C_COMPILER_TARGET OR CMAKE_CXX_COMPILER_TARGET OR
     CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN OR CMAKE_C_COMPILER_EXTERNAL_TOOLCHAIN OR
     CMAKE_SYSROOT OR CMAKE_PROJECT_INCLUDE OR CMAKE_PROJECT_INCLUDE_BEFORE OR
     (DEFINED CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE STREQUAL "Release") OR
     DEFINED CMAKE_AR OR DEFINED CMAKE_LINKER OR
     DEFINED CMAKE_RANLIB OR DEFINED Python3_EXECUTABLE OR DEFINED PYTHON_EXECUTABLE OR
     DEFINED ENV{VIRTUAL_ENV} OR DEFINED ENV{CONDA_PREFIX})
    return()
  endif()
  file(TO_CMAKE_PATH "$ENV{AMENT_PREFIX_PATH}" roots)
  list(LENGTH roots count)
  find_program(python NAMES python3 NO_CACHE)
  set(xml "${roots}/share/ament_cmake_core/cmake/core/package_xml_2_cmake.py")
  set(writer "${roots}/share/rosidl_cmake/cmake/rosidl_write_generator_arguments.cmake")
  set(generator "${CMAKE_SOURCE_DIR}/../S10_sdk_deploy/scripts/rosgen.py")
  if(NOT count EQUAL 1 OR NOT python OR NOT EXISTS "${xml}" OR
     NOT EXISTS "${writer}" OR NOT EXISTS "${generator}")
    return()
  endif()
  include("${writer}")
  file(GLOB_RECURSE msg RELATIVE "${CMAKE_SOURCE_DIR}" "msg/*.msg")
  file(GLOB_RECURSE srv RELATIVE "${CMAKE_SOURCE_DIR}" "srv/*.srv")
  set(sources ${msg} ${srv})
  if(NOT sources)
    return()
  endif()
  list(TRANSFORM sources PREPEND "${CMAKE_SOURCE_DIR}:")
  rosidl_write_generator_arguments("${stage}/adapter.json"
    PACKAGE_NAME drdds NON_IDL_TUPLES "${sources}")
  foreach(lang C CXX)
    file(WRITE "${stage}/${lang}/CMakeLists.txt"
      "cmake_minimum_required(VERSION 3.5)\nproject(drdds LANGUAGES ${lang})\n")
  endforeach()
  set(sdk "${CMAKE_SOURCE_DIR}/../S10_sdk_deploy/package.xml")
  if(NOT EXISTS "${sdk}")
    return()
  endif()
  file(SHA256 "${sdk}" before)
  # execute_process runs all COMMANDs in one pipeline. Each job reads
  # only its own input files, writes to a private directory and is joined.
  # Drain each stdout into its own log. The next job never reads it and
  # may exit earlier, which would otherwise give its producer SIGPIPE.
  set(build_args)
  if(DEFINED CMAKE_BUILD_TYPE)
    list(APPEND build_args "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}")
  endif()
  # Convert both manifests with the installed Humble converter. One
  # interpreter loads its Python dependencies once for both main() calls.
  # This leaves a fourth slot for interface conversion on a four-core build.
  set(convert [[
import runpy, sys
# The standard Ubuntu interpreter can report its own ABI while converting
# the two manifests. Share only data, never executable CMake fragments.
if sys.implementation.name == 'cpython' and sys.executable == '/usr/bin/python3' and sys.version_info[:2] == (3, 10):
    import json, os, sysconfig
    prefix = sys.argv[6]
    pure = os.path.relpath(sysconfig.get_path('purelib', vars={'base': prefix}), prefix)
    info = ['.'.join(map(str, sys.version_info[:3])), sysconfig.get_config_var('SOABI'), pure]
    with open(sys.argv[7], 'w') as f:
        json.dump(info, f)
convert = runpy.run_path(sys.argv[1])['main']
convert(sys.argv[2:4])
convert(sys.argv[4:6])
# This is the installed ament template extractor. Execute it inside
# this configure only. Leave normal template discovery as the fallback.
from pathlib import Path
from hashlib import sha256
tool, output = map(Path, sys.argv[8:10])
if tool.is_file() and sha256(tool.read_bytes()).hexdigest() == '696037d4de7b593bce6ca467480ee35076eb3efc49a94fa0af7e909fe0c96ebb':
    runpy.run_path(str(tool))['main'](sys.argv[9:10])
    from ament_package import templates
    module = Path(templates.__file__).resolve()
    digest = lambda file: sha256(file.read_bytes()).hexdigest()
    token = '|'.join((str(tool), digest(tool), str(module), digest(module), sys.executable, digest(output)))
    output.with_suffix('.key').write_text(sha256(token.encode()).hexdigest())
]])
  set(run /bin/sh -c [[exec "$@" < /dev/null > "$0"]])
  execute_process(
    COMMAND ${run} "${stage}/C.log" "${CMAKE_COMMAND}" -G Ninja -S "${stage}/C" -B "${stage}/C/out" ${build_args}
    COMMAND ${run} "${stage}/CXX.log" "${CMAKE_COMMAND}" -G Ninja -S "${stage}/CXX" -B "${stage}/CXX/out" ${build_args}
    COMMAND ${run} "${stage}/xml.log" "${python}" -B -c "${convert}" "${xml}"
            "${CMAKE_SOURCE_DIR}/package.xml" "${stage}/package.cmake" "${sdk}" "${stage}/sdk.cmake"
            "${CMAKE_INSTALL_PREFIX}" "${stage}/python.json"
            "${roots}/share/ament_cmake_core/cmake/package_templates/templates_2_cmake.py"
            "${stage}/templates.cmake"
    COMMAND ${run} "${stage}/adapter.log" "${python}" -B -S "${generator}" --adapt --package-name drdds
            --arguments-file "${stage}/adapter.json"
            --output-dir "${CMAKE_BINARY_DIR}/rosidl_adapter/drdds"
            --output-file "${CMAKE_BINARY_DIR}/rosidl_adapter/drdds.idls"
    RESULTS_VARIABLE codes OUTPUT_QUIET ERROR_VARIABLE report)
  if(NOT codes STREQUAL "0;0;0;0" OR NOT EXISTS "${stage}/package.cmake" OR
     NOT EXISTS "${stage}/sdk.cmake")
    message(STATUS "S10 ordinary discovery after parallel probe (${codes}) ${report}")
    return()
  endif()
  foreach(lang C CXX)
    set(file "${stage}/${lang}/out/CMakeFiles/${CMAKE_VERSION}/CMake${lang}Compiler.cmake")
    if(NOT EXISTS "${file}" OR EXISTS "${CMAKE_PLATFORM_INFO_DIR}/CMake${lang}Compiler.cmake")
      return()
    endif()
  endforeach()
  # The platform files alone omit the binary format and cached binutils.
  # Require both probes to agree, including for the RPATH edit at install.
  set(tools AR RANLIB LINKER STRIP NM ADDR2LINE OBJCOPY OBJDUMP READELF DLLTOOL)
  list(TRANSFORM tools PREPEND "CMAKE_")
  foreach(lang C CXX)
    # load_cache unsets names with empty values. Verify the entry really
    # exists before comparing an empty value to the environment.
    file(STRINGS "${stage}/${lang}/out/CMakeCache.txt" flags_entry
         REGEX "^CMAKE_${lang}_FLAGS:STRING=")
    if(NOT flags_entry)
      return()
    endif()
    load_cache("${stage}/${lang}/out" READ_WITH_PREFIX "${lang}_"
      CMAKE_BUILD_TYPE CMAKE_EXECUTABLE_FORMAT CMAKE_${lang}_COMPILER CMAKE_${lang}_FLAGS
      CMAKE_${lang}_COMPILER_AR CMAKE_${lang}_COMPILER_RANLIB ${tools})
  endforeach()
  if(NOT "${C_CMAKE_BUILD_TYPE}" STREQUAL "${CMAKE_BUILD_TYPE}" OR
     NOT "${CXX_CMAKE_BUILD_TYPE}" STREQUAL "${CMAKE_BUILD_TYPE}" OR
     NOT C_CMAKE_C_COMPILER STREQUAL "$ENV{CC}" OR NOT CXX_CMAKE_CXX_COMPILER STREQUAL "$ENV{CXX}" OR
     NOT "${C_CMAKE_C_FLAGS}" STREQUAL "$ENV{CFLAGS}" OR NOT "${CXX_CMAKE_CXX_FLAGS}" STREQUAL "$ENV{CXXFLAGS}" OR
     NOT C_CMAKE_EXECUTABLE_FORMAT STREQUAL "ELF")
    return()
  endif()
  foreach(item CMAKE_EXECUTABLE_FORMAT ${tools})
    if(NOT "${C_${item}}" STREQUAL "${CXX_${item}}" OR DEFINED ${item})
      return()
    endif()
  endforeach()
  set(CMAKE_EXECUTABLE_FORMAT "${C_CMAKE_EXECUTABLE_FORMAT}" CACHE INTERNAL "Target executable format")
  foreach(item IN LISTS tools)
    if(DEFINED C_${item})
      set(${item} "${C_${item}}" CACHE FILEPATH "Detected tool")
      mark_as_advanced(${item})
    endif()
  endforeach()
  foreach(lang C CXX)
    foreach(tool AR RANLIB)
      set(item CMAKE_${lang}_COMPILER_${tool})
      set(${item} "${${lang}_${item}}" CACHE FILEPATH "Compiler tool")
      mark_as_advanced(${item})
    endforeach()
    set(name "CMake${lang}Compiler.cmake")
    configure_file("${stage}/${lang}/out/CMakeFiles/${CMAKE_VERSION}/${name}"
                   "${CMAKE_PLATFORM_INFO_DIR}/${name}" COPYONLY)
    if(lang STREQUAL "C")
      set(compiler "$ENV{CC}")
    else()
      set(compiler "$ENV{CXX}")
    endif()
    set(CMAKE_${lang}_COMPILER "${compiler}" CACHE FILEPATH "${lang} compiler")
    mark_as_advanced(CMAKE_${lang}_COMPILER)
  endforeach()
  # Record the input, converter, interpreter
  # and generated file identity for the other package in this joint tree.
  file(SHA256 "${xml}" helper)
  file(SHA256 "${stage}/sdk.cmake" digest)
  string(SHA256 identity "${before}|${python}|${xml}|${helper}|${digest}")
  file(WRITE "${stage}/sdk.key" "${identity}")
  set(_s10_probe_dir "${stage}" PARENT_SCOPE)
  set(_s10_probe_python "${python}" PARENT_SCOPE)
  set(_s10_probe_xml "${xml}" PARENT_SCOPE)
  message(STATUS "S10 parallel C and C++ discovery in this configure")
endfunction()

# Move the unmodified Eigen statements into a small translation unit. No
# compiler launchers, new libraries, custom passes or depfile rewriting.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_script "${CMAKE_CURRENT_LIST_DIR}/gains.py")
set(_source "${CMAKE_CURRENT_SOURCE_DIR}/run_policy/s10_policy_runner.hpp")
set(_out "${CMAKE_CURRENT_BINARY_DIR}")
set(_view "${_out}/s10_policy_runner.hpp")
set(_unit "${_out}/gains.cpp")
set(_state "${CMAKE_CURRENT_SOURCE_DIR}/state_machine/quadruped_wheel")
set(_headers "${_out}/quadruped_wheel/qw_state_machine.hpp" "${_out}/quadruped_wheel/rl_control_state.hpp")
set(_prep "${CMAKE_CURRENT_LIST_DIR}/outline.py")
if(CMAKE_GENERATOR STREQUAL "Unix Makefiles")
  # Make has no Ninja restat. Refresh all missing or changed files before
  # scanning dependencies. Unchanged files keep their original timestamps.
  add_custom_target(s10_refresh
    COMMAND "${Python3_EXECUTABLE}" -B "${_script}" "${_source}" "${_out}"
    COMMAND "${Python3_EXECUTABLE}" -B "${_prep}" "${_state}" "${_out}"
    BYPRODUCTS "${_view}" "${_unit}" ${_headers} "${_out}/udp.cpp" "${_out}/policy.cpp"
    VERBATIM)
  add_dependencies(s10_main s10_refresh)
else()
add_custom_command(OUTPUT "${_view}" "${_unit}"
  COMMAND "${Python3_EXECUTABLE}" -B "${_script}" "${_source}" "${_out}"
  DEPENDS "${_source}" "${_script}" VERBATIM)
add_custom_command(OUTPUT ${_headers} ${_sensor_unit} "${_out}/udp.cpp" "${_out}/policy.cpp"
  COMMAND "${Python3_EXECUTABLE}" -B "${_prep}" "${_state}" "${_out}" ${_sensor_args}
  DEPENDS "${_prep}" "${_script}" "${_state}/qw_state_machine.hpp" "${_state}/rl_control_state.hpp"
  VERBATIM)
endif()
target_include_directories(s10_main BEFORE PRIVATE "${_out}")
target_sources(s10_main PRIVATE "${_unit}" "${_view}")
set_property(SOURCE main.cpp APPEND PROPERTY OBJECT_DEPENDS "${_view}")
target_sources(s10_main PRIVATE ${_headers} "${_out}/udp.cpp" "${_out}/policy.cpp")
set_property(SOURCE main.cpp APPEND PROPERTY OBJECT_DEPENDS ${_headers})
# Build this PCH in the current tree. Only the three units that normally
# start by including common_types.h (including through custom_types.h)
# share it. The main file and ROS instantiations remain independent.
target_precompile_headers(s10_main PRIVATE <common_types.h>)
set_source_files_properties(main.cpp "${_out}/udp.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
foreach(_n RANGE 0 5)
  set_source_files_properties("${_out}/ros${_n}.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endforeach()
if(CMAKE_GENERATOR STREQUAL "Unix Makefiles")
  # Start JSON and the PCH together. Otherwise UDP can wait until the
  # publisher has compiled, even though neither depends on the other.
  get_target_property(_units s10_main SOURCES)
  list(REMOVE_ITEM _units "${_out}/udp.cpp")
  list(INSERT _units 1 "${_out}/udp.cpp")
  set_property(TARGET s10_main PROPERTY SOURCES ${_units})
endif()

# Only normalize known absolute ROS package paths in the interface pass.
# Other inputs retain ament's validation and path handling.
if(COMMAND normalize_path AND NOT COMMAND _normalize_path)
  function(normalize_path var path)
    if(_s10_paths_active AND ARGC EQUAL 2 AND
       path MATCHES "^/opt/ros/jazzy/share/[a-zA-Z0-9_]+/cmake/[.][.](/[.][.]/[.][.])?(/[a-zA-Z0-9_][-a-zA-Z0-9_.+]*)+$")
      cmake_path(NORMAL_PATH path OUTPUT_VARIABLE answer)
    else()
      _normalize_path(answer "${path}" ${ARGN})
    endif()
    set("${var}" "${answer}" PARENT_SCOPE)
  endfunction()
  set(_s10_paths_active TRUE)
endif()

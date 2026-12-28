# Fails when a source file under DIRS uses floating point.
# Run: cmake -DDIRS="dir1;dir2" -P CheckNoFloat.cmake
#
# Line comments and string literals are ignored. Block comments aren't, so use
# line comments in Core.

if(NOT DIRS)
  message(FATAL_ERROR "CheckNoFloat needs DIRS")
endif()

set(patterns)
foreach(dir IN LISTS DIRS)
  if(NOT IS_DIRECTORY "${dir}")
    message(FATAL_ERROR "CheckNoFloat: no such folder: ${dir}")
  endif()
  list(APPEND patterns "${dir}/*.h" "${dir}/*.cpp" "${dir}/*.inl")
endforeach()
file(GLOB_RECURSE files ${patterns})
if(NOT files)
  message(FATAL_ERROR "CheckNoFloat found no source files in ${DIRS}")
endif()

set(problems "")
foreach(file IN LISTS files)
  file(READ "${file}" text)
  string(REGEX REPLACE "\"[^\"\n]*\"" "\"\"" text "${text}")
  string(REGEX REPLACE "//[^\n]*" "" text "${text}")
  set(found "")
  if(text MATCHES "(^|[^A-Za-z0-9_])(float|double|float_t|double_t)([^A-Za-z0-9_]|$)")
    set(found "the type ${CMAKE_MATCH_2}")
  elseif(text MATCHES "(^|[^A-Za-z0-9_.])([0-9]+\\.[0-9]*|\\.[0-9]+|[0-9]+[eE][-+]?[0-9]+)")
    set(found "the number ${CMAKE_MATCH_2}")
  elseif(text MATCHES "#[ \t]*include[ \t]*<(cmath|math\\.h|cfloat|float\\.h|complex|random)>")
    set(found "the header <${CMAKE_MATCH_1}>")
  endif()
  if(found)
    string(APPEND problems "\n  ${file}: ${found}")
  endif()
endforeach()

if(problems)
  message(FATAL_ERROR "Core must not use floating point. Use sumo::Fixed.${problems}")
endif()

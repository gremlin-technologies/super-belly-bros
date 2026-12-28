# Fails when a source file under DIRS uses floating point, or could hide it.
# Run: cmake -DDIRS="dir1;dir2" -P CheckNoFloat.cmake
#
# Line comments and string literals are ignored. Block comments and raw strings are
# refused, and so is any file type this script doesn't read, because each could hide
# a type from it.

if(NOT DIRS)
  message(FATAL_ERROR "CheckNoFloat needs DIRS")
endif()

set(files)
foreach(dir IN LISTS DIRS)
  if(NOT IS_DIRECTORY "${dir}")
    message(FATAL_ERROR "CheckNoFloat: no such folder: ${dir}")
  endif()
  file(GLOB_RECURSE found LIST_DIRECTORIES false "${dir}/*")
  list(APPEND files ${found})
endforeach()
if(NOT files)
  message(FATAL_ERROR "CheckNoFloat found no files in ${DIRS}")
endif()

set(line_start "(^|\n)[ \t]*")
set(before "(^|[^A-Za-z0-9_])")
set(problems "")
foreach(file IN LISTS files)
  set(found "")
  if(NOT file MATCHES "\\.(h|cpp|inl)$")
    string(APPEND problems "\n  ${file}: only .h, .cpp and .inl files belong here")
    continue()
  endif()
  file(READ "${file}" text)

  # Headers first: the next step blanks quoted names.
  if(text MATCHES "${line_start}#[ \t]*include[ \t]*[<\"](cmath|math\\.h|cfloat|float\\.h|complex|random|numbers)[>\"]")
    set(found "the header ${CMAKE_MATCH_2}")
  endif()

  string(REGEX REPLACE "'\\\\?\"'" "' '" text "${text}")
  if(NOT found AND text MATCHES "${before}(u8|u|U|L)?R\"")
    set(found "a raw string, which this check can't read")
  endif()
  string(REGEX REPLACE "\"([^\"\\\\\n]|\\\\.)*\"" "\"\"" text "${text}")
  string(REGEX REPLACE "//[^\n]*" "" text "${text}")

  if(found)
  elseif(text MATCHES "/\\*")
    set(found "a block comment, which this check can't read")
  elseif(text MATCHES "${before}(float|double|float_t|double_t|_Float[A-Za-z0-9_]*|__float[A-Za-z0-9_]*|bfloat16_t|float[0-9]+_t)([^A-Za-z0-9_]|$)")
    set(found "the type ${CMAKE_MATCH_2}")
  elseif(text MATCHES "${before}(0[xX][0-9a-fA-F']*\\.?[0-9a-fA-F']*[pP][-+]?[0-9]+)")
    set(found "the number ${CMAKE_MATCH_2}")
  elseif(text MATCHES "(^|[^A-Za-z0-9_.])([0-9]+\\.[0-9]*|\\.[0-9]+|[0-9]+[eE][-+]?[0-9]+)")
    set(found "the number ${CMAKE_MATCH_2}")
  endif()
  if(found)
    string(APPEND problems "\n  ${file}: ${found}")
  endif()
endforeach()

if(problems)
  message(FATAL_ERROR "Core must not use floating point. Use sumo::Fixed.${problems}")
endif()

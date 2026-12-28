# Fails when Unreal's wrapper module doesn't build every source file in Core/src.
# Run: cmake -DSRC=<Core/src> -DWRAPPER=<CoreSources.cpp> -P CheckUnrealSources.cmake
file(GLOB_RECURSE sources RELATIVE "${SRC}" "${SRC}/*.cpp")
if(NOT sources)
  message(FATAL_ERROR "No source files in ${SRC}")
endif()
file(READ "${WRAPPER}" text)
foreach(source IN LISTS sources)
  string(FIND "${text}" "\n#include \"../../../../Core/src/${source}\"" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "${WRAPPER} doesn't include Core/src/${source}")
  endif()
endforeach()

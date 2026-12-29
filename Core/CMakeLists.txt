cmake_minimum_required(VERSION 3.20)
project(SumoCore LANGUAGES CXX)

option(SUMO_SANITIZE "Build with the address and undefined-behavior sanitizers" OFF)
option(SUMO_TESTS "Build the tests" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(sumo_options INTERFACE)
target_compile_features(sumo_options INTERFACE cxx_std_17)
if(MSVC)
  target_compile_options(sumo_options INTERFACE /W4 /WX /permissive-)
else()
  target_compile_options(sumo_options INTERFACE
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)
endif()
if(SUMO_SANITIZE)
  target_compile_options(sumo_options INTERFACE
    -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  target_link_options(sumo_options INTERFACE -fsanitize=address,undefined)
endif()

# Runs before every compile of the core, so a float can't slip in.
set(CHECK_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckNoFloat.cmake)
add_custom_target(sumo_check_no_float
  COMMAND ${CMAKE_COMMAND}
    "-DDIRS=${CMAKE_CURRENT_SOURCE_DIR}/include;${CMAKE_CURRENT_SOURCE_DIR}/src"
    -P ${CHECK_SCRIPT}
  COMMENT "Checking that Core uses no floating point"
  VERBATIM)

add_library(sumo_core STATIC
  include/sumo/Fixed.h
  include/sumo/InputPacket.h
  include/sumo/KnownHashes.h
  include/sumo/LocalMatch.h
  include/sumo/LockstepMatch.h
  include/sumo/Random.h
  include/sumo/Seats.h
  include/sumo/ShowTuning.h
  include/sumo/Sim.h
  include/sumo/TickClock.h
  include/sumo/Transport.h
  include/sumo/TuningFile.h
  include/sumo/Vec2.h
  src/InputPacket.cpp
  src/LockstepMatch.cpp
  src/Sim.cpp
  src/TuningFile.cpp)
set_target_properties(sumo_core PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(sumo_core PUBLIC include)
target_link_libraries(sumo_core PRIVATE sumo_options)
target_compile_features(sumo_core PUBLIC cxx_std_17)
add_dependencies(sumo_core sumo_check_no_float)

add_executable(sumo_hashes tools/hashes.cpp)
set_target_properties(sumo_hashes PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(sumo_hashes PRIVATE sumo_core sumo_options)

add_executable(sumo_feel_report tools/Bot.h tools/Bot.cpp tools/feel_report.cpp)
set_target_properties(sumo_feel_report PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(sumo_feel_report PRIVATE sumo_core sumo_options)

if(SUMO_TESTS)
  enable_testing()
  add_executable(sumo_core_tests
    tests/DecimalCases.h
    tests/MemoryLink.h
    tests/Match.h
    tests/Test.h
    tests/main.cpp
    tests/ridiculous_test.cpp
    tests/fixed_test.cpp
    tests/group_test.cpp
    tests/guard_test.cpp
    tests/hit_test.cpp
    tests/input_packet_test.cpp
    tests/launch_test.cpp
    tests/local_match_test.cpp
    tests/lockstep_match_test.cpp
    tests/match_test.cpp
    tests/random_test.cpp
    tests/ring_test.cpp
    tests/seats_test.cpp
    tests/session_test.cpp
    tests/shrink_test.cpp
    tests/sim_test.cpp
    tests/tuning_file_test.cpp
    tests/vec2_test.cpp)
  set_target_properties(sumo_core_tests PROPERTIES CXX_EXTENSIONS OFF)
  target_link_libraries(sumo_core_tests PRIVATE sumo_core sumo_options)
  target_compile_definitions(sumo_core_tests PRIVATE
    SUMO_TUNING_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Tuning")

  foreach(suite Fixed Vec2 Random Sim Launch Hit Ring Group Guard Ridiculous Match Shrink Session Seats LocalMatch InputPacket LockstepMatch TuningFile)
    add_test(NAME ${suite} COMMAND sumo_core_tests ${suite}.)
  endforeach()

  add_test(NAME UnrealBuildsEverySource COMMAND ${CMAKE_COMMAND}
    -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/src
    -DWRAPPER=${CMAKE_CURRENT_SOURCE_DIR}/../Game/Source/SumoCore/Private/CoreSources.cpp
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckUnrealSources.cmake)

  foreach(players 2 3 4)
    add_test(NAME FeelReport.${players}
      COMMAND sumo_feel_report ${CMAKE_CURRENT_SOURCE_DIR}/../Tuning 1000 1 ${players})
    add_test(NAME FeelReport.${players}.matches
      COMMAND sumo_feel_report ${CMAKE_CURRENT_SOURCE_DIR}/../Tuning 100 1 ${players} matches)
  endforeach()

  add_test(NAME FeelReport.styles
    COMMAND sumo_feel_report ${CMAKE_CURRENT_SOURCE_DIR}/../Tuning 100 1 2 styles)

  # Each folder but "clean" holds one planted problem the check must catch.
  foreach(plant
      keyword literal header extension hex_number extended_type gnu_type quoted_header
      block_comment raw_string after_string after_quote_char)
    add_test(NAME NoFloatCheck.${plant} COMMAND ${CMAKE_COMMAND}
      -DDIRS=${CMAKE_CURRENT_SOURCE_DIR}/tests/float_fixture/${plant} -P ${CHECK_SCRIPT})
    set_tests_properties(NoFloatCheck.${plant} PROPERTIES
      PASS_REGULAR_EXPRESSION "Core must not use floating point")
  endforeach()
  add_test(NAME NoFloatCheck.clean COMMAND ${CMAKE_COMMAND}
    -DDIRS=${CMAKE_CURRENT_SOURCE_DIR}/tests/float_fixture/clean -P ${CHECK_SCRIPT})
endif()

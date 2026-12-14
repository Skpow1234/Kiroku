cmake_minimum_required(VERSION 3.20)

project(Kiroku VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)

# Tests and examples default to ON only when Kiroku is the top-level project.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(KIROKU_IS_TOP_LEVEL ON)
else()
  set(KIROKU_IS_TOP_LEVEL OFF)
endif()

option(KIROKU_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(KIROKU_BUILD_TESTS "Build the Kiroku tests" ${KIROKU_IS_TOP_LEVEL})
option(KIROKU_BUILD_EXAMPLES "Build the Kiroku examples" ${KIROKU_IS_TOP_LEVEL})
option(KIROKU_BUILD_FUZZ "Build the opt-in fuzz harness (not part of the default ctest run)" OFF)
option(KIROKU_WITH_IRODORI "Build the optional styled console formatter (planned for M2, not available yet)" OFF)
set(KIROKU_STACK_BUF_SIZE "1024" CACHE STRING
    "Bytes of the default per-call stack buffer (64..16384); bounds the size of one record")

# The optional Irodori target arrives with M2 (v0.3.0). The core never fetches anything.
if(KIROKU_WITH_IRODORI)
  message(FATAL_ERROR "KIROKU_WITH_IRODORI=ON: the optional kiroku_irodori target is planned for M2 "
                      "(v0.3.0) and is not implemented in this version. Leave the option OFF.")
endif()

# C17 where CMake knows it (3.21+); CMake 3.20 only knows up to C11.
if(CMAKE_VERSION VERSION_LESS 3.21)
  set(KIROKU_C_STANDARD 11)
else()
  set(KIROKU_C_STANDARD 17)
endif()

# Compiler warnings, applied per target (never leaked to consumers).
function(kiroku_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(KIROKU_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes)
    if(KIROKU_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

function(kiroku_set_standard target)
  set_target_properties(${target} PROPERTIES
    C_STANDARD ${KIROKU_C_STANDARD}
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
endfunction()

# ---------------------------------------------------------------------------
# Library (static, C standard library only, fetches nothing)
# ---------------------------------------------------------------------------
add_library(kiroku STATIC
  src/kiroku_logger.c
  src/kiroku_time.c
  src/kiroku_format_text.c
  src/kiroku_sink.c
  src/kiroku_field.c
  src/kiroku_escape.c
  src/kiroku_number.c)
add_library(Kiroku::kiroku ALIAS kiroku)

target_include_directories(kiroku
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(kiroku PUBLIC KIROKU_STACK_BUF_SIZE=${KIROKU_STACK_BUF_SIZE})
kiroku_set_standard(kiroku)
kiroku_set_warnings(kiroku)

# ---------------------------------------------------------------------------
# Tests: `unit` = deterministic (fixed clock, in-memory sink, anonymous temp file at most);
# `integration` = real named files, the real clock, the example program.
# ---------------------------------------------------------------------------
if(KIROKU_BUILD_TESTS)
  enable_testing()

  function(kiroku_add_test name label)
    add_executable(${name} tests/${name}.c)
    target_link_libraries(${name} PRIVATE kiroku)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    kiroku_set_standard(${name})
    kiroku_set_warnings(${name})
    add_test(NAME ${name} COMMAND ${name} ${ARGN})
    set_tests_properties(${name} PROPERTIES LABELS ${label})
  endfunction()

  foreach(test_name
    level_filter level_floor clock_time format_text fields_typed escaping truncation
    hostile_input sink_file_callback logger_init version_api)
    kiroku_add_test(${test_name} unit)
  endforeach()

  # A separate executable with a compile-time level floor of WARN (3).
  target_compile_definitions(level_floor PRIVATE KIROKU_COMPILE_LEVEL=3)

  # Keep the version macros in kiroku.h in sync with project().
  target_compile_definitions(version_api PRIVATE
    KIROKU_EXPECTED_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    KIROKU_EXPECTED_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    KIROKU_EXPECTED_VERSION_PATCH=${PROJECT_VERSION_PATCH})

  foreach(test_name file_sink_real default_clock)
    kiroku_add_test(${test_name} integration)
    set_tests_properties(${test_name} PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
  endforeach()
endif()

# ---------------------------------------------------------------------------
# Examples
# ---------------------------------------------------------------------------
if(KIROKU_BUILD_EXAMPLES)
  add_executable(stderr_demo examples/stderr_demo.c)
  target_link_libraries(stderr_demo PRIVATE kiroku)
  kiroku_set_standard(stderr_demo)
  kiroku_set_warnings(stderr_demo)

  if(KIROKU_BUILD_TESTS)
    add_test(NAME example_stderr_demo COMMAND stderr_demo)
    set_tests_properties(example_stderr_demo PROPERTIES
      LABELS integration
      PASS_REGULAR_EXPRESSION "INFO  \"listening\" port=8080")
  endif()
endif()

# ---------------------------------------------------------------------------
# Opt-in fuzz harness for the text formatter and the escape layer. Not part of the default
# ctest run: configure with -DKIROKU_BUILD_FUZZ=ON. The `fuzz` smoke test (label fuzz) replays a
# fixed number of deterministic pseudo-random inputs; for a coverage-guided fuzzer see docs/development.md.
# ---------------------------------------------------------------------------
if(KIROKU_BUILD_FUZZ)
  enable_testing()
  add_executable(fuzz_text tests/fuzz_text.c)
  target_link_libraries(fuzz_text PRIVATE kiroku)
  target_include_directories(fuzz_text PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  kiroku_set_standard(fuzz_text)
  kiroku_set_warnings(fuzz_text)
  add_test(NAME fuzz_text COMMAND fuzz_text 200000)
  set_tests_properties(fuzz_text PROPERTIES LABELS fuzz)
endif()

# ---------------------------------------------------------------------------
# Install: static library + public headers (+ exported targets)
# ---------------------------------------------------------------------------
install(TARGETS kiroku
  EXPORT KirokuTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT KirokuTargets
  NAMESPACE Kiroku::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Kiroku)

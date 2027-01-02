# See https://honeytreelabs.com/posts/cmake-unity-integration

cmake_minimum_required(VERSION 3.16...3.31)
project(libenigma VERSION 0.1.0 LANGUAGES C)
include(CTest)

option(TEST "Build tests" OFF)
option(LIBONLY "Build libenigma only" OFF)
option(ENIGMA_WERROR "Treat compiler warnings as errors" OFF)
option(ENIGMA_ACCESSORS "Build the getters and setters (enigma/accessors.h)" ON)

# Optimise by default; Debug, RelWithDebInfo and so on are still available
get_property(ENIGMA_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CMAKE_BUILD_TYPE AND NOT ENIGMA_MULTI_CONFIG)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_subdirectory(docs/man)

# Version: the project version, plus the commit when built from a git checkout
set(ENIGMA_VERSION_STRING "${PROJECT_VERSION}")
find_package(Git QUIET)
if(GIT_FOUND)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  if(GIT_COMMIT_HASH)
    string(APPEND ENIGMA_VERSION_STRING "+${GIT_COMMIT_HASH}")
  endif()
endif()
add_compile_definitions("ENIGMA_VERSION=\"${ENIGMA_VERSION_STRING}\"")

# C Standard
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -pedantic -D_DEFAULT_SOURCE -D_BSD_SOURCE -D_XOPEN_SOURCE=700 -D_FILE_OFFSET_BITS=64")

# Warnings
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Wno-missing-field-initializers")
if(ENIGMA_WERROR)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Werror")
endif()

macro(Enable_Tests)
  # Directory options, so that they reach the library, the tools and the tests
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(--coverage)
    add_link_options(--coverage)
    if(NOT WIN32) # MinGW has no sanitizer runtimes
      set(SANITIZER_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=undefined)
      add_compile_options(${SANITIZER_FLAGS} -fno-omit-frame-pointer)
      add_link_options(${SANITIZER_FLAGS})
    endif()
  endif()
endmacro()

if(TEST)
  Enable_Tests()
endif()

add_subdirectory(src)

if(TEST)
  add_subdirectory(external)
  add_subdirectory(test)
endif()
if(NOT LIBONLY OR TEST)
  add_subdirectory(tools)
endif()

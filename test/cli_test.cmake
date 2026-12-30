# Run a command-line tool and check its exit status and output.
#
# Usage: cmake -DCLI=<path> -DARGS=<;-list> -DINPUT=<text> -DWORK=<scratch file>
#              [-DEXPECT=<text> | -DFAIL=ON] [-DCONTAINS=<text>] [-DFIRST=<text>]
#              [-DLACKS=<text>] [-DLINES=<n>] [-DERROR_EXPECT=<text>] -P cli_test.cmake
#
# EXPECT: the whole output. CONTAINS: text the output must contain. FIRST: text the first
# line must contain. LACKS: text the output must not contain. LINES: the number of lines.
# ERROR_EXPECT: the whole standard error. FAIL: the tool must exit with status 1.
# Script mode starts with old policies, under which "@WORK@" is read as a variable reference
cmake_minimum_required(VERSION 3.16)

# "@WORK@" in ARGS names the file holding INPUT, which is also the standard input.
file(WRITE "${WORK}" "${INPUT}\n")
string(REPLACE "@WORK@" "${WORK}" ARGS "${ARGS}")
execute_process(
  COMMAND "${CLI}" ${ARGS}
  INPUT_FILE "${WORK}"
  OUTPUT_VARIABLE output
  ERROR_VARIABLE error
  RESULT_VARIABLE result
)
string(REPLACE "\r" "" output "${output}")
string(REPLACE "\r" "" error "${error}")
# Coverage builds can report on standard error ("profiling: ... cannot merge ..."); ignore that
string(REGEX REPLACE "profiling:[^\n]*\n" "" error "${error}")

if(FAIL)
  # A crash is reported as text (e.g. "Segmentation fault") or as another status
  if(NOT result STREQUAL "1")
    message(FATAL_ERROR "Expected exit status 1, got ${result}: ${output}${error}")
  endif()
  return()
endif()

if(NOT result STREQUAL "0")
  message(FATAL_ERROR "Expected exit status 0, got ${result}:\n${output}${error}")
endif()
if(DEFINED EXPECT AND NOT output STREQUAL "${EXPECT}\n")
  message(FATAL_ERROR "Expected:\n${EXPECT}\nGot:\n${output}${error}")
endif()
if(DEFINED ERROR_EXPECT)
  if(ERROR_EXPECT STREQUAL "")
    set(want "")
  else()
    set(want "${ERROR_EXPECT}\n")
  endif()
  if(NOT error STREQUAL want)
    message(FATAL_ERROR "Expected on standard error:\n${ERROR_EXPECT}\nGot:\n${error}")
  endif()
endif()
if(DEFINED CONTAINS)
  string(FIND "${output}" "${CONTAINS}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "Expected the output to contain:\n${CONTAINS}\nGot:\n${output}${error}")
  endif()
endif()
if(DEFINED LACKS)
  string(FIND "${output}" "${LACKS}" at)
  if(NOT at EQUAL -1)
    message(FATAL_ERROR "Expected the output not to contain:\n${LACKS}\nGot:\n${output}")
  endif()
endif()
if(DEFINED FIRST)
  string(FIND "${output}" "\n" end)
  string(SUBSTRING "${output}" 0 ${end} first)
  string(FIND "${first}" "${FIRST}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "Expected the first line to contain:\n${FIRST}\nGot:\n${output}${error}")
  endif()
endif()
if(DEFINED LINES)
  string(REGEX MATCHALL "\n" breaks "${output}")
  list(LENGTH breaks count)
  if(NOT count EQUAL LINES)
    message(FATAL_ERROR "Expected ${LINES} lines, got ${count}:\n${output}")
  endif()
endif()

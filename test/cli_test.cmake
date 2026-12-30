# Run enigmacli and check its exit status and output.
#
# Usage: cmake -DCLI=<path> -DARGS=<;-list> -DINPUT=<text> -DEXPECT=<text>|-DFAIL=ON
#              -DWORK=<scratch file> -P cli_test.cmake
file(WRITE "${WORK}" "${INPUT}\n")
execute_process(
  COMMAND "${CLI}" ${ARGS}
  INPUT_FILE "${WORK}"
  OUTPUT_VARIABLE output
  ERROR_VARIABLE error
  RESULT_VARIABLE result
)
string(REPLACE "\r" "" output "${output}")

if(FAIL)
  # A crash is reported as text (e.g. "Segmentation fault") or as another status
  if(NOT result STREQUAL "1")
    message(FATAL_ERROR "Expected exit status 1, got ${result}: ${output}${error}")
  endif()
elseif(NOT result STREQUAL "0" OR NOT output STREQUAL "${EXPECT}\n")
  message(FATAL_ERROR "Expected:\n${EXPECT}\nGot (${result}):\n${output}${error}")
endif()

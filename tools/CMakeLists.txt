set(ENIGMA_BINARY_NAME "enigmacli")
set(CRACK_BINARY_NAME "enigmacrack")
set(GENNGRAMS_SCRIPT_NAME "genngrams.sh")
set(GENNGRAMS_SCRIPT_TARGET_NAME "genngrams")
set(INDEXGEN_SCRIPT_NAME "indexgen.py")
set(INDEXGEN_SCRIPT_TARGET_NAME "indexgen")

add_executable(${ENIGMA_BINARY_NAME} enigma/main.c)
add_executable(${CRACK_BINARY_NAME} enigmacrack/main.c enigmacrack/shell.c)

target_link_libraries(${ENIGMA_BINARY_NAME} enigma_static m)
target_link_libraries(${CRACK_BINARY_NAME} enigma_static m)

install(TARGETS ${ENIGMA_BINARY_NAME} ${CRACK_BINARY_NAME}
  RUNTIME DESTINATION bin)
install(PROGRAMS ${GENNGRAMS_SCRIPT_NAME} DESTINATION bin RENAME ${GENNGRAMS_SCRIPT_TARGET_NAME})
install(PROGRAMS ${INDEXGEN_SCRIPT_NAME} DESTINATION bin RENAME ${INDEXGEN_SCRIPT_TARGET_NAME})

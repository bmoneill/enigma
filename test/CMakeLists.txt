function(add_enigma_test name)
  set(test_src "${CMAKE_CURRENT_SOURCE_DIR}/test_${name}.c")
  set(runner_src "${CMAKE_CURRENT_BINARY_DIR}/test_${name}_runner.c")

  add_custom_command(
        OUTPUT ${runner_src}
        COMMAND ruby ${CMAKE_SOURCE_DIR}/external/Unity/auto/generate_test_runner.rb ${test_src} ${runner_src}
        DEPENDS ${test_src} ${CMAKE_SOURCE_DIR}/external/Unity/auto/generate_test_runner.rb
        COMMENT "Generating ${runner_src}"
    )

  # Define the test executable
  add_executable(${name}_tests ${test_src} ${runner_src})
  target_link_libraries(${name}_tests enigma_static Unity)
  target_compile_definitions(${name}_tests PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/")

  # Register as a CTest test
  add_test(NAME ${name} COMMAND ${name}_tests)
endfunction()

add_enigma_test(brute)
add_enigma_test(crack)
add_enigma_test(enigma)
add_enigma_test(io)
add_enigma_test(ioc)
add_enigma_test(ngram)
add_enigma_test(reflector)
add_enigma_test(rotor)
add_enigma_test(score)

# Command-line tests. Expected ciphertext comes from an independent model.
function(add_cli_test name args)
  add_test(NAME cli_${name} COMMAND ${CMAKE_COMMAND}
    "-DCLI=$<TARGET_FILE:enigmacli>" "-DARGS=${args}" ${ARGN}
    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_${name}.txt"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cli_test.cmake")
endfunction()

add_cli_test(default "" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DEXPECT=I II III|AAA|B|None\nKLZFMNNTWLLLNDNFEQOZLQEVCJZQXUATE")
add_cli_test(settings "-w;II IV V;-p;BLA;-u;C;-s;avbscg" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DEXPECT=II IV V|BLA|C|AVBSCG\nKVFEOBLCQCNSGBABBAZEKNEZWSVWTKQRM")
add_cli_test(four_rotors "-w;I II III IV" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DEXPECT=I II III IV|AAAA|B|None\nRXZDTAJIKHFOBAIHECUSCTIKHAOEDHCJU")
add_cli_test(m4 "-w;Beta II IV I;-u;B-thin;-p;AAAA" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DEXPECT=Beta II IV I|AAAA|B-thin|None\nXQBRWTCGBYTGZMSWNTOSTFHXCNIHIGBSV")
add_cli_test(m4_gamma "-w;gamma vi vii viii;-u;c-thin;-p;QRST;-s;AVBSCG"
  "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DEXPECT=Gamma VI VII VIII|QRST|C-thin|AVBSCG\nANOOJFBEULEZQZJBBLXQGYIPVZXQTTVPW")
add_cli_test(too_many_rotors "-w;I I I I I I I I I I I I" -DINPUT=A -DFAIL=ON)
add_cli_test(positions_mismatch "-w;I II III IV;-p;AAA" -DINPUT=A -DFAIL=ON)
add_cli_test(odd_plugboard "-s;ABC" -DINPUT=A -DFAIL=ON)
add_cli_test(repeated_plug "-s;ABAC" -DINPUT=A -DFAIL=ON)
add_cli_test(long_plugboard "-s;ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ" -DINPUT=A -DFAIL=ON)
add_cli_test(unknown_reflector "-u;Z" -DINPUT=A -DFAIL=ON)
add_cli_test(m4_needs_thin_reflector "-w;Beta I II III;-p;AAAA" -DINPUT=A -DFAIL=ON)
add_cli_test(thin_reflector_needs_m4 "-u;B-thin" -DINPUT=A -DFAIL=ON)
add_cli_test(greek_wheel_not_left "-w;I Beta II III;-u;B-thin;-p;AAAA" -DINPUT=A -DFAIL=ON)

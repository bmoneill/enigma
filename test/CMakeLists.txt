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

# enigmacrack tests: the ciphertext is WEATHERREPORTFORTHENORTHERNSECTORSTRONGWINDSFROMTHEWEST
# encrypted with II IV I|QEV|B (CT) and Gamma II IV I|QAAA|B-thin (M4_CT)
set(CT "XQJJYIUBDEQPGJCMDPRBLBVKAELFZFBYMFQNTBNRXGNJEGUZKECJKUG")
set(CT_GROUPED "xqjjy iubde qpgjc mdprb lbvka elfzf bymfq ntbnr xgnje guzke cjkug.")
set(M4_CT "DOYUUPOYGRDIDLUDOFUFEHIBODOBHEZYJIGBBGZPSMAYUGBJHMHHMPF")
set(DATA "${CMAKE_CURRENT_SOURCE_DIR}/data")
function(add_crack_test name args)
  add_test(NAME crack_${name} COMMAND ${CMAKE_COMMAND}
    "-DCLI=$<TARGET_FILE:enigmacrack>" "-DARGS=${args}" ${ARGN}
    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/crack_${name}.txt"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cli_test.cmake")
endfunction()

add_crack_test(stdin_grouped "ioc;reflector;-w;II IV I;-p;QEV;-t;1" "-DINPUT=${CT_GROUPED}"
  "-DFIRST=\tII IV I|QEV|B|None" -DLINES=1)
add_crack_test(options_after_text "ioc;reflector;${CT};-w;II IV I;-p;QEV;-t;2" -DINPUT=
  "-DFIRST=\tII IV I|QEV|B|None" -DLINES=2)
add_crack_test(file "ioc;reflector;@WORK@;-w;II IV I;-p;QEV;-t;1" "-DINPUT=${CT_GROUPED}"
  "-DFIRST=\tII IV I|QEV|B|None")
add_crack_test(double_dash "ioc;reflector;-w;II IV I;-pQEV;-t1;--;${CT}" -DINPUT=
  "-DFIRST=\tII IV I|QEV|B|None" -DLINES=1)
add_crack_test(sorted "ioc;position3;-w;II IV I;-p;QEA;-t;3;${CT}" -DINPUT=
  "-DFIRST=II IV I|QEV|B|None" -DLINES=3)
add_crack_test(known_plaintext "ioc;reflector;-w;II IV I;-p;QEV;-c;weatherreport;-t;1;${CT}"
  -DINPUT= "-DFIRST=P\tII IV I|QEV|B|None")
add_crack_test(dict_method "dict;position3;-w;II IV I;-p;QEA;-d;${DATA}/dict.txt;-t;1;${CT}"
  -DINPUT= "-DFIRST=1.000000\tD\tII IV I|QEV|B|None")
add_crack_test(score_filter "ioc;reflector;-w;II IV I;-p;QEV;-m;0.08;-t;0;${CT}" -DINPUT=
  -DLINES=1)
add_crack_test(plaintext "ioc;reflector;-w;II IV I;-p;QEV;-t;1;-o;${CT}" -DINPUT=
  "-DFIRST=WEATHERREPORTFORTHENORTHERNSECTORSTRONGWINDSFROMTHEWEST")
add_crack_test(m4_greek_wheel "ioc;rotor1;-w;Beta II IV I;-u;B-thin;-p;QAAA;-t;1;${M4_CT}"
  -DINPUT= "-DFIRST=Gamma II IV I|QAAA|B-thin|None")
add_crack_test(m4_reflector "ioc;reflector;-w;Gamma II IV I;-u;C-thin;-p;QAAA;-t;1;${M4_CT}"
  -DINPUT= "-DFIRST=Gamma II IV I|QAAA|B-thin|None")
add_crack_test(help "-h" -DINPUT= "-DCONTAINS=Usage:")
add_crack_test(version "-v" -DINPUT= "-DCONTAINS=enigmacrack")
add_crack_test(unknown_target "ioc;rotorsX;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(unknown_method "brute;rotors;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(bad_reflector "ioc;reflector;-u;Z;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(bad_number "ioc;reflector;-k;abc;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(rotors_and_machine "ngram;all;-w;I II III;-r;4;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(thick_m4 "ioc;reflector;-w;Beta I II III;-u;B;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(dict_needs_file "dict;reflector;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(all_needs_ngram "ioc;all;${CT}" -DINPUT= -DFAIL=ON)
add_crack_test(no_letters "ioc;reflector" -DINPUT=123 -DFAIL=ON)
add_crack_test(two_texts "ioc;reflector;ABC;DEF" -DINPUT= -DFAIL=ON)
add_crack_test(shell
  "shell" "-DINPUT=set cipher ${CT_GROUPED}\nset rotors ii iv i\nset positions qev\nattr reflector on\nanalyze\nq"
  "-DCONTAINS=1    0.086869      ---  II IV I|QEV|B|None")
add_crack_test(shell_failed_lddict_keeps_dictionary
  "shell" "-DINPUT=lddict ${DATA}/dict.txt\nlddict ${DATA}/missing.txt\nset cipher ${CT}\nset rotors II IV I\nset positions QEV\nattr reflector on\nan\nq"
  "-DCONTAINS=1    0.086869      D--  II IV I|QEV|B|None")
string(REPEAT "a" 600 LONG)
add_crack_test(shell_long_line
  "shell" "-DINPUT=set cipher ${LONG}\nshow config\nq" "-DCONTAINS=(600 chars)"
  "-DLACKS=Unknown command")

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

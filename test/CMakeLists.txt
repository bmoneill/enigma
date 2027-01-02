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
  # Test the getters and setters even when the library is built without them
  if(NOT ENIGMA_ACCESSORS)
    target_sources(${name}_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/enigma/accessors.c)
  endif()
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
  "-DERROR_EXPECT=I II III|AAA|B|None" "-DEXPECT=KLZFMNNTWLLLNDNFEQOZLQEVCJZQXUATE")
add_cli_test(settings "-w;II IV V;-p;BLA;-u;C;-s;avbscg" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=II IV V|BLA|C|AVBSCG" "-DEXPECT=KVFEOBLCQCNSGBABBAZEKNEZWSVWTKQRM")
add_cli_test(ring_settings "-w;II IV V;-p;BLA;-R;BUL;-s;AVBSCG"
  "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=II IV V|BLA|B|AVBSCG|BUL" "-DEXPECT=OWKJCGUQFIXAVTDFXDLTUULRMWXCUPPVK")
add_cli_test(ring_settings_numbers "-R;2 21 12;-p;QEV" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=I II III|QEV|B|None|BUL" "-DEXPECT=UAVDDPUBTZUEITVNLBZGHKZDVWAXNMKCE")
add_cli_test(ring_settings_mismatch "-w;I II III IV;-R;AAA" -DINPUT=A -DFAIL=ON)
add_cli_test(ring_settings_out_of_range "-R;1 1 27" -DINPUT=A -DFAIL=ON)
add_cli_test(four_rotors "-w;I II III IV" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=I II III IV|AAAA|B|None" "-DEXPECT=RXZDTAJIKHFOBAIHECUSCTIKHAOEDHCJU")
add_cli_test(m4 "-w;Beta II IV I;-u;B-thin;-p;AAAA" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=Beta II IV I|AAAA|B-thin|None" "-DEXPECT=XQBRWTCGBYTGZMSWNTOSTFHXCNIHIGBSV")
add_cli_test(m4_gamma "-w;gamma vi vii viii;-u;c-thin;-p;QRST;-s;AVBSCG"
  "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=Gamma VI VII VIII|QRST|C-thin|AVBSCG" "-DEXPECT=ANOOJFBEULEZQZJBBLXQGYIPVZXQTTVPW")
add_cli_test(too_many_rotors "-w;I I I I I I I I I I I I" -DINPUT=A -DFAIL=ON)
add_cli_test(positions_mismatch "-w;I II III IV;-p;AAA" -DINPUT=A -DFAIL=ON)
add_cli_test(odd_plugboard "-s;ABC" -DINPUT=A -DFAIL=ON)
add_cli_test(repeated_plug "-s;ABAC" -DINPUT=A -DFAIL=ON)
add_cli_test(long_plugboard "-s;ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ" -DINPUT=A -DFAIL=ON)
add_cli_test(unknown_reflector "-u;Z" -DINPUT=A -DFAIL=ON)
add_cli_test(m4_needs_thin_reflector "-w;Beta I II III;-p;AAAA" -DINPUT=A -DFAIL=ON)
add_cli_test(thin_reflector_needs_m4 "-u;B-thin" -DINPUT=A -DFAIL=ON)
add_cli_test(greek_wheel_not_left "-w;I Beta II III;-u;B-thin;-p;AAAA" -DINPUT=A -DFAIL=ON)
add_cli_test(random_settings "-r" -DINPUT=HELLO)
add_cli_test(quiet "-q" "-DINPUT=WEATHERREPORTFORTHENORTHERNSECTOR"
  "-DERROR_EXPECT=" "-DEXPECT=KLZFMNNTWLLLNDNFEQOZLQEVCJZQXUATE")
add_cli_test(keeps_case_and_spacing "-q" "-DINPUT=Weather report, for the north."
  "-DEXPECT=Klzfmnn twllln, dnf eqo zlqev.")
add_cli_test(help "-h" -DINPUT= "-DCONTAINS=Usage:")
add_cli_test(long_help "--help" -DINPUT= "-DCONTAINS=Usage:")
add_cli_test(version "-v" -DINPUT= "-DCONTAINS=enigmacli (libenigma)")
add_cli_test(unexpected_argument "-w;I II III;HELLO" -DINPUT=A -DFAIL=ON)
add_cli_test(unknown_option "-z" -DINPUT=A -DFAIL=ON)

# Scripts
find_program(BASH_PROGRAM bash)
find_package(Python3 COMPONENTS Interpreter)
function(add_script_test name program script args)
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
    "-DCLI=${program}" "-DARGS=${script};${args}" ${ARGN}
    "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}.txt"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cli_test.cmake")
endfunction()
if(BASH_PROGRAM)
  set(GENNGRAMS "${PROJECT_SOURCE_DIR}/tools/genngrams.sh")
  add_script_test(genngrams_words "${BASH_PROGRAM}" "${GENNGRAMS}" "3;@WORK@"
    "-DINPUT=The\tcat, THE hat. 'that'" "-DEXPECT=3 16\n2 hat\n2 the\n1 cat\n1 tha")
  add_script_test(genngrams_n_too_small "${BASH_PROGRAM}" "${GENNGRAMS}" "1;@WORK@" -DINPUT=abc
    -DFAIL=ON)
  add_script_test(genngrams_n_not_whole "${BASH_PROGRAM}" "${GENNGRAMS}" "3.5;@WORK@"
    -DINPUT=abc -DFAIL=ON)
  add_script_test(genngrams_missing_file "${BASH_PROGRAM}" "${GENNGRAMS}"
    "3;${CMAKE_CURRENT_BINARY_DIR}/no such file" -DINPUT= -DFAIL=ON)
  add_script_test(genngrams_no_letters "${BASH_PROGRAM}" "${GENNGRAMS}" "3;@WORK@" -DINPUT=12
    -DFAIL=ON)
endif()
if(Python3_Interpreter_FOUND)
  set(INDEXGEN "${PROJECT_SOURCE_DIR}/tools/indexgen.py")
  add_script_test(indexgen_rotor_i "${Python3_EXECUTABLE}" "${INDEXGEN}"
    "ekmflgdqvzntowyhxuspaibrcj" -DINPUT=
    "-DEXPECT=[4, 10, 12, 5, 11, 6, 3, 16, 21, 25, 13, 19, 14, 22, 24, 7, 23, 20, 18, 15, 0, 8, 1, 17, 2, 9]\n[20, 22, 24, 6, 0, 3, 5, 15, 21, 25, 1, 4, 2, 10, 12, 19, 7, 23, 18, 11, 17, 8, 13, 16, 14, 9]")
  add_script_test(indexgen_repeated_letter "${Python3_EXECUTABLE}" "${INDEXGEN}"
    "EKMFLGDQVZNTOWYHXUSPAIBRCC" -DINPUT= -DFAIL=ON)
  add_script_test(indexgen_no_arguments "${Python3_EXECUTABLE}" "${INDEXGEN}" "" -DINPUT=
    -DFAIL=ON)
endif()

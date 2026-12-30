#include "enigma/enigma.h"
#include "enigma/io.h"

#include <ctype.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

static void print_usage(const char*);

int         main(int argc, char* argv[]) {
    int    opt;
    Enigma enigma;
    char   buf[256];

    enigma_init_default_config(&enigma);

    // Parse command line options
    char* rotorpos = NULL;
    while ((opt = getopt(argc, argv, "s:p:u:w:rv")) != -1) {
        switch (opt) {
        case 's':
            if (enigma_load_plugboard_config(&enigma, optarg))
                print_usage(argv[0]);
            break;
        case 'p':
            rotorpos = optarg;
            break;
        case 'u':
            if (enigma_load_reflector_config(&enigma, optarg))
                print_usage(argv[0]);
            break;
        case 'w':
            if (enigma_load_rotor_config(&enigma, optarg))
                print_usage(argv[0]);
            break;
        case 'r':
            enigma_init_random_config(&enigma);
            break;
        case 'v':
            printf("Version: %s\n", enigma_version());
            exit(EXIT_SUCCESS);
        default:
            print_usage(argv[0]);
            exit(EXIT_FAILURE);
        }
    }

    if (rotorpos && enigma_load_rotor_positions(&enigma, rotorpos)) {
        print_usage(argv[0]);
        exit(EXIT_FAILURE);
    }

    // The options are checked one at a time; check that they also work together (an M4's Greek
    // wheel needs a thin reflector, for example)
    if (enigma_validate_config(&enigma)) {
        print_usage(argv[0]);
        exit(EXIT_FAILURE);
    }

    enigma_print_config(&enigma, buf);
    printf("%s\n", buf);

    // Main loop
    int c;
    int lastc = 0;
    while ((c = fgetc(stdin)) != EOF) {
        if (!isalpha(c)) {
            fputc(c, stdout);
            lastc = c;
            continue;
        }

        char output = enigma_encode(&enigma, toupper(c));
        if (isupper(c)) {
            fputc(output, stdout);
        } else {
            fputc(tolower(output), stdout);
        }
        lastc = c;
    }

    if (lastc != '\n') {
        fputc('\n', stdout);
    }
    return EXIT_SUCCESS;
}

/**
 * @brief Print usage information for the Enigma CLI.
 *
 * This function prints the command line options and their descriptions.
 *
 * @param argv0 The name of the program, typically `argv[0]`.
 */
static void print_usage(const char* argv0) {
    fprintf(stderr, "Usage: %s [-p positions] [-s plugboard] [-u reflector] [-w rotors]\n", argv0);
    fprintf(stderr, "Options:\n");
    fprintf(stderr, "  -p positions   Set the initial position of each rotor (e.g., 'ABC')\n");
    fprintf(stderr,
            "  -s plugboard   Set the plugboard (Steckerbrett) configuration (e.g., 'ABCDEF')\n");
    fprintf(stderr, "  -u reflector   Set the reflector (Umkehrwalze) configuration (e.g., 'B')\n");
    fprintf(stderr, "  -w rotors      Set the rotor (Walzen) configuration (e.g., 'I II III')\n");
    fprintf(stderr, "  -r             Generate a random configuration\n");
    fprintf(stderr,
            "Rotors and positions are listed left to right: the last one is the fast rotor.\n");
    fprintf(stderr, "Available rotors: I, II, III, IV, V, VI, VII, VIII\n");
    fprintf(stderr, "Available reflectors: A, B, C\n");
    fprintf(stderr,
            "M4: list Beta or Gamma first, then three rotors, with reflector B-thin or C-thin\n");
    fprintf(stderr, "    (e.g., -w 'Beta II IV I' -u B-thin -p AAAA)\n");
    exit(EXIT_FAILURE);
}

#include "enigma/enigma.h"
#include "enigma/io.h"

#include <ctype.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void print_usage(FILE*, const char*);
static void usage_error(const char*);

int         main(int argc, char* argv[]) {
    int    opt;
    int    quiet = 0;
    Enigma enigma;
    char   buf[256];

    enigma_init_default_config(&enigma);

    for (int i = 1; i < argc && strcmp(argv[i], "--"); i++) {
        if (!strcmp(argv[i], "--help")) {
            print_usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        }
        if (!strcmp(argv[i], "--version")) {
            printf("enigmacli (libenigma) %s\n", enigma_version());
            return EXIT_SUCCESS;
        }
    }

    // Parse command line options
    char* rotorpos = NULL;
    char* rings    = NULL;
    while ((opt = getopt(argc, argv, "s:p:u:w:R:rqhv")) != -1) {
        switch (opt) {
        case 's':
            if (enigma_load_plugboard_config(&enigma, optarg))
                usage_error(argv[0]);
            break;
        case 'p':
            rotorpos = optarg;
            break;
        case 'R':
            rings = optarg;
            break;
        case 'u':
            if (enigma_load_reflector_config(&enigma, optarg))
                usage_error(argv[0]);
            break;
        case 'w':
            if (enigma_load_rotor_config(&enigma, optarg))
                usage_error(argv[0]);
            break;
        case 'r':
            srand(time(NULL));
            enigma_init_random_config(&enigma);
            break;
        case 'q':
            quiet = 1;
            break;
        case 'h':
            print_usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        case 'v':
            printf("enigmacli (libenigma) %s\n", enigma_version());
            return EXIT_SUCCESS;
        default:
            usage_error(argv[0]);
        }
    }
    if (optind < argc) {
        fprintf(stderr,
                "%s: unexpected argument: %s (the text is read from standard input)\n",
                argv[0],
                argv[optind]);
        usage_error(argv[0]);
    }

    if (rotorpos && enigma_load_rotor_positions(&enigma, rotorpos)) {
        usage_error(argv[0]);
    }

    // Like the positions, these need the number of rotors, so they are loaded after -w
    if (rings && enigma_load_ring_settings(&enigma, rings)) {
        usage_error(argv[0]);
    }

    // The options are checked one at a time; check that they also work together (an M4's Greek
    // wheel needs a thin reflector, for example)
    if (enigma_validate_config(&enigma)) {
        usage_error(argv[0]);
    }

    // The settings go to standard error, so that standard output holds only the text
    if (!quiet) {
        enigma_print_config(&enigma, buf);
        fprintf(stderr, "%s\n", buf);
    }

    // Main loop
    int c;
    int lastc = '\n';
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

/* Print a short hint after an error (the library has already said what is wrong) and exit 1. */
static void usage_error(const char* argv0) {
    fprintf(stderr, "Run '%s -h' for help.\n", argv0);
    exit(EXIT_FAILURE);
}

/**
 * @brief Print usage information for the Enigma CLI.
 *
 * @param out   Where to print it.
 * @param argv0 The name of the program, typically `argv[0]`.
 */
static void print_usage(FILE* out, const char* argv0) {
    fprintf(out,
            "Usage: %s [-q] [-r] [-w rotors] [-p positions] [-R rings]\n"
            "       [-u reflector] [-s plugboard]\n",
            argv0);
    fprintf(out, "       %s -h | -v\n\n", argv0);
    fprintf(out, "Encrypts (or decrypts) standard input to standard output. The settings are\n");
    fprintf(out, "printed to standard error first.\n\n");
    fprintf(out, "Options:\n");
    fprintf(out, "  -w rotors      Rotors (Walzen), left to right (e.g. 'I II III')\n");
    fprintf(out, "  -p positions   Start position of each rotor, left to right (e.g. 'ABC')\n");
    fprintf(out,
            "  -R rings       Ring settings (Ringstellung), left to right ('BUL' or '2 21 12')\n");
    fprintf(out, "  -u reflector   Reflector (Umkehrwalze) (e.g. 'B')\n");
    fprintf(out, "  -s plugboard   Plugboard (Steckerbrett) pairs (e.g. 'ABCDEF')\n");
    fprintf(out, "  -r             Random settings (printed to standard error)\n");
    fprintf(out, "  -q             Do not print the settings\n");
    fprintf(out, "  -h, --help     Print this help\n");
    fprintf(out, "  -v, --version  Print the version\n\n");
    fprintf(out,
            "Rotors and positions are listed left to right: the last one is the fast rotor.\n");
    fprintf(out, "Available rotors: I, II, III, IV, V, VI, VII, VIII\n");
    fprintf(out, "Available reflectors: A, B, C\n");
    fprintf(out,
            "M4: list Beta or Gamma first, then three rotors, with reflector B-thin or C-thin\n");
    fprintf(out, "    (e.g. -w 'Beta II IV I' -u B-thin -p AAAA)\n");
}

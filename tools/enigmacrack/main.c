#include "enigma/brute.h"
#include "enigma/common.h"
#include "enigma/crack.h"
#include "enigma/enigma.h"
#include "enigma/io.h"
#include "enigma/ioc.h"
#include "enigma/ngram.h"
#include "shell.h"

#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define USAGE                                                                                      \
    "Usage: %s method target [options] [ciphertext | file]\n\
       %s shell\n\
       %s -h | -v\n\n\
The ciphertext is the argument itself, or the contents of the file it names, or\n\
standard input when there is no argument (or it is '-'). Letters are kept and\n\
upper-cased; spaces, punctuation and line breaks are removed.\n\n\
Methods:\n\
  ioc              Score by Index of Coincidence\n\
  ngram            Score by n-grams (needs -n)\n\
  dict             Score 1 if two dictionary words appear, else 0 (needs -d)\n\n\
Targets (each varies one part of the key and keeps the rest from -w, -p, -u, -s):\n\
  rotor[1-4]       One rotor, numbered left to right as in -w\n\
  rotors           The rotor order\n\
  position[1-4]    One start position, numbered left to right as in -p\n\
  positions        All start positions\n\
  reflector        The reflector\n\
  plugboard        One more plugboard pair\n\
  all              Rotor order, positions, reflector and plugboard together\n\
                   (ngram method only; see below)\n\n\
Enigma settings:\n\
  -w rotors        Rotors, left to right (e.g. 'I II III', or 'Beta II IV I' for an M4)\n\
  -p positions     Start positions, left to right (e.g. 'ABC')\n\
  -u reflector     Reflector (A, B, C, or B-thin, C-thin for an M4)\n\
  -s plugboard     Plugboard pairs (e.g. 'ABCDEF')\n\
  -r machine       For 'all' without -w: 3 (default), 4 or M4\n\n\
Search settings for 'all':\n\
  -w and -u keep the rotor order and the reflector instead of searching them;\n\
  -s is the plugboard the search starts from; -p is not used.\n\
  -k count         Candidates to refine (default 20000)\n\
  -P moves         Plugboard moves per setting in the coarse stage (default 13;\n\
                   0 is much faster but only handles light plugboards)\n\
  -F percent       Climb only this share of start positions per rotor order,\n\
                   picked by plain IOC (default 100)\n\n\
Scoring and output:\n\
  -n file          n-gram file (from genngrams)\n\
  -d file          Dictionary, one word per line, in any order and case: results\n\
                   with two dictionary words are marked D\n\
  -x               Words in the plaintext are separated by X (for -d)\n\
  -c plaintext     Known plaintext: results that contain it are marked P\n\
  -m score         Print only results scoring at least this\n\
  -M score         Print only results scoring at most this\n\
  -t count         Print the best count results (default 10, 0 for all)\n\
  -o               Also print each result's plaintext\n\
  -h               Print this help\n\
  -v               Print the version\n\n\
Results are printed best first as: score, markers (D: dictionary words,\n\
P: known plaintext), then rotors|positions|reflector|plugboard.\n"

#define TARGET_ROTOR     1
#define TARGET_ROTORS    2
#define TARGET_POSITION  3
#define TARGET_POSITIONS 4
#define TARGET_REFLECTOR 5
#define TARGET_PLUGBOARD 6
#define TARGET_ALL       7

typedef float (*ScoreFunc)(const EnigmaCrackParams*, const char*);

static void               fail(const char*, const char*);
static int                numbered_target(const char*, const char*);
static int                parse_int(const char*, int*);
static int                parse_float(const char*, float*);
static char*              read_ciphertext(const char*);
static int                print_results(const EnigmaCrackParams*, int, float, float, int, int);

static const char*        g_argv0 = "enigmacrack";
static EnigmaCrackParams* g_cfg   = NULL;
static char*              g_text  = NULL;
static char**             g_opts  = NULL;

int                       main(int argc, char* argv[]) {
    g_argv0 = argv[0];

    if (argc >= 2 && !strcmp(argv[1], "shell")) {
        return start_shell();
    }
    if (argc >= 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
        printf(USAGE, argv[0], argv[0], argv[0]);
        return 0;
    }
    if (argc >= 2 && (!strcmp(argv[1], "-v") || !strcmp(argv[1], "--version"))) {
        printf("enigmacrack (libenigma) %s\n", enigma_version());
        return 0;
    }
    if (argc < 3) {
        fail("expected a method and a target%s", "");
    }

    const char* methodName = argv[1];
    const char* targetName = argv[2];
    int         target     = 0;
    int         param      = 0;

    if (strcmp(methodName, "ioc") && strcmp(methodName, "ngram") && strcmp(methodName, "dict")) {
        fail("unknown method: %s", methodName);
    }

    if (!strcmp(targetName, "all")) {
        target = TARGET_ALL;
    } else if (!strcmp(targetName, "rotors")) {
        target = TARGET_ROTORS;
    } else if (!strcmp(targetName, "positions")) {
        target = TARGET_POSITIONS;
    } else if (!strcmp(targetName, "reflector")) {
        target = TARGET_REFLECTOR;
    } else if (!strcmp(targetName, "plugboard")) {
        target = TARGET_PLUGBOARD;
    } else if ((param = numbered_target(targetName, "rotor"))) {
        target = TARGET_ROTOR;
    } else if ((param = numbered_target(targetName, "position"))) {
        target = TARGET_POSITION;
    } else {
        fail("unknown target: %s", targetName);
    }

    g_cfg = enigma_crack_params_new();
    if (!g_cfg) {
        fail("out of memory%s", "");
    }

    const char* rotors       = NULL;
    const char* positions    = NULL;
    const char* reflector    = NULL;
    const char* machine      = NULL;
    const char* input        = NULL;
    int         candidates   = 20000;
    int         plugMoves    = 13;
    float       climbPercent = 100.0f;
    float       minScore     = 0.0f;
    float       maxScore     = 0.0f;
    int         bounds       = 0; // 1: -m given, 2: -M given
    int         top          = 10;
    int         showText     = 0;

    /*
     * Options may come before or after the ciphertext. getopt implementations differ in how they
     * treat arguments after a non-option (BSD stops, glibc reorders argv), so take the
     * non-options out first and give getopt only the options.
     */
    const char* optstring = "w:p:u:s:r:c:d:F:k:l:m:M:n:P:t:ox";
    char**      opts = g_opts = malloc((size_t) argc * sizeof(char*));
    int         nopts         = 1;
    if (!opts) {
        fail("out of memory%s", "");
    }
    opts[0] = argv[0];
    for (int i = 3; i < argc; i++) {
        const char* arg = argv[i];
        if (!strcmp(arg, "--")) {
            for (i++; i < argc; i++) {
                if (input) {
                    fail("more than one ciphertext argument: %s", argv[i]);
                }
                input = argv[i];
            }
            break;
        }
        if (arg[0] != '-' || arg[1] == '\0') {
            if (input) {
                fail("more than one ciphertext argument: %s", arg);
            }
            input = arg;
            continue;
        }
        opts[nopts++] = argv[i];
        // An option that takes a value written as a separate argument brings that argument along
        for (const char* c = arg + 1; *c; c++) {
            const char* spec = strchr(optstring, *c);
            if (spec && spec[1] == ':') {
                if (c[1] == '\0' && i + 1 < argc) {
                    opts[nopts++] = argv[++i];
                }
                break;
            }
        }
    }

    optind = 1;
    for (;;) {
        int opt = getopt(nopts, opts, optstring);
        if (opt == -1) {
            break;
        }
        switch (opt) {
        case 'w':
            rotors = optarg;
            break;
        case 'p':
            positions = optarg;
            break;
        case 'u':
            reflector = optarg;
            break;
        case 'r':
            machine = optarg;
            break;
        case 's':
            if (enigma_load_plugboard_config(&g_cfg->enigma, optarg)) {
                fail("invalid plugboard: %s", optarg);
            }
            break;
        case 'c':
            for (char* p = optarg; *p; p++) {
                if (!isalpha((unsigned char) *p)) {
                    fail("the known plaintext must be letters only: %s", optarg);
                }
                *p = (char) toupper((unsigned char) *p);
            }
            g_cfg->flags |= ENIGMA_FLAG_KNOWN_PLAINTEXT;
            g_cfg->known_plaintext        = optarg;
            g_cfg->known_plaintext_length = (int) strlen(optarg);
            break;
        case 'd':
            if (enigma_load_dict_f(g_cfg, optarg)) {
                fail("cannot load the dictionary: %s", optarg);
            }
            g_cfg->flags |= ENIGMA_FLAG_DICTIONARY_MATCH;
            break;
        case 'F':
            if (parse_float(optarg, &climbPercent) || !(climbPercent > 0.0f)
                || climbPercent > 100.0f) {
                fail("-F must be above 0 and at most 100: %s", optarg);
            }
            break;
        case 'k':
            if (parse_int(optarg, &candidates) || candidates < 1) {
                fail("-k must be a positive whole number: %s", optarg);
            }
            break;
        case 'l':
            fprintf(stderr,
                    "%s: warning: -l has been removed and does nothing; use -m and -M to filter "
                                          "results by score\n",
                    argv[0]);
            break;
        case 'm':
            if (parse_float(optarg, &minScore)) {
                fail("-m must be a number: %s", optarg);
            }
            bounds |= 1;
            break;
        case 'M':
            if (parse_float(optarg, &maxScore)) {
                fail("-M must be a number: %s", optarg);
            }
            bounds |= 2;
            break;
        case 'n':
            if (enigma_load_ngrams(g_cfg, optarg)) {
                fail("cannot load the n-grams: %s", optarg);
            }
            break;
        case 'P':
            if (parse_int(optarg, &plugMoves) || plugMoves < 0) {
                fail("-P must be a whole number, 0 or more: %s", optarg);
            }
            break;
        case 't':
            if (parse_int(optarg, &top) || top < 0) {
                fail("-t must be a whole number, 0 or more: %s", optarg);
            }
            break;
        case 'o':
            showText = 1;
            break;
        case 'x':
            g_cfg->flags |= ENIGMA_FLAG_X_SEPARATED;
            break;
        default:
            fail("invalid option%s", "");
        }
    }

    free(opts);
    g_opts = NULL;

    /* The machine: -w, or a template from -r; then the reflector and positions */
    if (rotors && machine) {
        fail("-w and -r cannot be used together%s", "");
    }
    if (machine) {
        const char* config = NULL;
        if (!strcmp(machine, "3")) {
            config = "I II III|AAA|B|";
        } else if (!strcmp(machine, "4")) {
            config = "I II III IV|AAAA|B|";
        } else if (!strcmp(machine, "M4") || !strcmp(machine, "m4")) {
            config = "Beta I II III|AAAA|B-thin|";
        } else {
            fail("-r must be 3, 4 or M4: %s", machine);
        }
        char buf[64];
        snprintf(buf, sizeof(buf), "%s%s", config, g_cfg->enigma.plugboard);
        if (enigma_load_config(&g_cfg->enigma, buf)) {
            fail("cannot set up machine %s", machine);
        }
    }
    if (rotors && enigma_load_rotor_config(&g_cfg->enigma, rotors)) {
        fail("invalid rotors: %s", rotors);
    }
    if (rotors && g_cfg->enigma.rotor_count == 4 && enigma_is_greek_rotor(g_cfg->enigma.rotors[3])
        && !reflector) {
        enigma_load_reflector_config(&g_cfg->enigma, "B-thin"); // an M4 needs a thin reflector
    }
    if (reflector && enigma_load_reflector_config(&g_cfg->enigma, reflector)) {
        fail("invalid reflector: %s", reflector);
    }
    if (positions && enigma_load_rotor_positions(&g_cfg->enigma, positions)) {
        fail("invalid positions (one letter per rotor): %s", positions);
    }
    if (enigma_validate_config(&g_cfg->enigma)) {
        fail("these settings do not make a valid machine%s", "");
    }

    // Targets number the rotors left to right, but slot 0 of an Enigma is the right-most rotor
    if (param > g_cfg->enigma.rotor_count) {
        fail("target %s needs four rotors (see -w)", targetName);
    }
    int slot = g_cfg->enigma.rotor_count - param;

    /* The scoring function */
    ScoreFunc scoreFunc = NULL;
    if (!strcmp(methodName, "ioc")) {
        scoreFunc = enigma_ioc_score;
    } else if (!strcmp(methodName, "dict")) {
        if (!g_cfg->dictionary) {
            fail("the dict method needs a dictionary (-d)%s", "");
        }
        scoreFunc = enigma_brute_score;
    } else {
        if (!g_cfg->ngrams) {
            fail("the ngram method needs an n-gram file (-n)%s", "");
        }
        scoreFunc = g_cfg->n == 2   ? enigma_bigram_score
                                          : g_cfg->n == 3 ? enigma_trigram_score
                                                          : enigma_quadgram_score;
    }
    if (target == TARGET_ALL && strcmp(methodName, "ngram")) {
        fail("the 'all' target needs the ngram method (and -n)%s", "");
    }

    /* The ciphertext */
    g_text                   = read_ciphertext(input);
    g_cfg->ciphertext        = g_text;
    g_cfg->ciphertext_length = strlen(g_text);

    int ret                  = ENIGMA_FAILURE;
    switch (target) {
    case TARGET_ROTOR:
        ret = enigma_crack_rotor(g_cfg, slot, scoreFunc);
        break;
    case TARGET_ROTORS:
        ret = enigma_crack_rotors(g_cfg, scoreFunc);
        break;
    case TARGET_POSITION:
        ret = enigma_crack_rotor_position(g_cfg, slot, scoreFunc);
        break;
    case TARGET_POSITIONS:
        ret = enigma_crack_rotor_positions(g_cfg, scoreFunc);
        break;
    case TARGET_REFLECTOR:
        ret = enigma_crack_reflector(g_cfg, scoreFunc);
        break;
    case TARGET_PLUGBOARD:
        ret = enigma_crack_plugboard(g_cfg, scoreFunc);
        break;
    case TARGET_ALL:
        if (positions) {
            fprintf(stderr,
                    "%s: warning: the 'all' target searches every start position, so -p is "
                                          "not used\n",
                    argv[0]);
        }
        if (g_cfg->ciphertext_length < 4) {
            fail("the 'all' target needs at least 4 letters of ciphertext%s", "");
        }
        g_cfg->fixed
            = (rotors ? ENIGMA_ROTORS_DEFINED : 0) | (reflector ? ENIGMA_REFLECTOR_DEFINED : 0);
        ret = enigma_crack_all(g_cfg, candidates, plugMoves, climbPercent / 100.0f, scoreFunc);
        break;
    }
    if (ret != ENIGMA_SUCCESS) {
        fail("the search failed%s", "");
    }

    ret = print_results(g_cfg, bounds, minScore, maxScore, top, showText);
    enigma_crack_params_free(g_cfg);
    free(g_text);
    return ret ? 1 : 0;
}

/* Print an error (format has one %s, for arg) and a usage hint, free everything and exit 1. */
static void fail(const char* format, const char* arg) {
    fprintf(stderr, "%s: ", g_argv0);
    fprintf(stderr, format, arg);
    fprintf(stderr, "\nRun '%s -h' for help.\n", g_argv0);
    enigma_crack_params_free(g_cfg);
    free(g_text);
    free(g_opts);
    exit(1);
}

/**
 * @brief Parse a target made of a name and a rotor number, such as "rotor2".
 *
 * @param arg  The target given on the command line.
 * @param name The name of the target, without the number.
 *
 * @return The rotor number, or 0 if `arg` is not `name` followed by a digit from 1 to 4.
 */
static int numbered_target(const char* arg, const char* name) {
    size_t len = strlen(name);
    if (strncmp(arg, name, len) || arg[len] < '1' || arg[len] > '0' + ENIGMA_MAX_ROTOR_COUNT
        || arg[len + 1]) {
        return 0;
    }
    return arg[len] - '0';
}

/* Parse a whole number; returns non-zero if the text is not one. */
static int parse_int(const char* s, int* out) {
    char* end;
    errno    = 0;
    long val = strtol(s, &end, 10);
    if (end == s || *end || errno || val < -2147483647L || val > 2147483647L) {
        return 1;
    }
    *out = (int) val;
    return 0;
}

/* Parse a number; returns non-zero if the text is not one. */
static int parse_float(const char* s, float* out) {
    char* end;
    errno     = 0;
    float val = strtof(s, &end);
    if (end == s || *end || errno) {
        return 1;
    }
    *out = val;
    return 0;
}

/*
 * Read the ciphertext: the contents of the file `arg` names, `arg` itself if it names no file,
 * or standard input if `arg` is NULL or "-". Only letters are kept, upper-cased.
 */
static char* read_ciphertext(const char* arg) {
    FILE* f = NULL;
    if (!arg || !strcmp(arg, "-")) {
        f = stdin;
    } else if (access(arg, R_OK) == 0) {
        f = fopen(arg, "r");
        if (!f) {
            fail("cannot read %s", arg);
        }
    }

    size_t length = 0;
    size_t size   = 256;
    char*  text   = malloc(size);
    if (!text) {
        fail("out of memory%s", "");
    }

    size_t i = 0;
    for (;;) {
        int c = f ? fgetc(f) : (unsigned char) arg[i++];
        if (c == EOF || (!f && c == '\0')) {
            break;
        }
        if (!isalpha(c)) {
            continue;
        }
        if (length + 1 >= size) {
            char* bigger = realloc(text, size * 2);
            if (!bigger) {
                free(text);
                fail("out of memory%s", "");
            }
            text = bigger;
            size *= 2;
        }
        text[length++] = (char) toupper(c);
    }
    text[length] = '\0';
    if (f && f != stdin) {
        fclose(f);
    }

    if (length == 0) {
        free(text);
        fail("the ciphertext has no letters%s", "");
    }
    return text;
}

/*
 * Sort the results and print the best `top` (all if 0) whose scores lie within the bounds given
 * (bit 1: minimum, bit 2: maximum), with their plaintext if `showText` is set.
 */
static int print_results(const EnigmaCrackParams* cfg,
                         int                      bounds,
                         float                    minScore,
                         float                    maxScore,
                         int                      top,
                         int                      showText) {
    EnigmaScoreList* list = cfg->score_list;
    if (enigma_score_list_sort(list)) {
        return 1;
    }

    char* plaintext = showText ? malloc(cfg->ciphertext_length + 1) : NULL;
    if (showText && !plaintext) {
        return 1;
    }

    int printed = 0;
    for (int i = 0; i < list->score_count && (top == 0 || printed < top); i++) {
        const EnigmaScore* s = &list->scores[i];
        if (((bounds & 1) && s->score < minScore) || ((bounds & 2) && s->score > maxScore)) {
            continue;
        }

        char config[64];
        enigma_print_config(&s->enigma, config);
        printf("%.6f\t%s%s%s\t%s",
               s->score,
               (s->flags & ENIGMA_FLAG_DICTIONARY_MATCH) ? "D" : "",
               (s->flags & ENIGMA_FLAG_FREQUENCY) ? "F" : "",
               (s->flags & ENIGMA_FLAG_KNOWN_PLAINTEXT) ? "P" : "",
               config);
        if (showText) {
            Enigma e = s->enigma;
            enigma_encode_string(&e, cfg->ciphertext, plaintext, (int) cfg->ciphertext_length);
            printf("\t%s", plaintext);
        }
        printf("\n");
        printed++;
    }

    free(plaintext);
    return 0;
}

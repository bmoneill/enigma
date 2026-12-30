/**
 * @file enigmacrack/shell.c
 *
 * Interactive shell for cracking Enigma machine configurations. The commands are listed by
 * cmd_help() and in docs/enigmacrack.md; they are case-insensitive.
 */
#include "shell.h"

#include "enigma/brute.h"
#include "enigma/crack.h"
#include "enigma/enigma.h"
#include "enigma/io.h"
#include "enigma/ioc.h"
#include "enigma/ngram.h"
#include "enigma/score.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ─────────────────────────────────────────────────────────────────────────
 * Internal types
 * ───────────────────────────────────────────────────────────────────────── */
typedef float (*ScoreFunc)(const EnigmaCrackParams*, const char*);

/* ─────────────────────────────────────────────────────────────────────────
 * Shell state
 * ───────────────────────────────────────────────────────────────────────── */
static EnigmaCrackParams g_cfg;
static char*             g_cipher      = NULL;
static char*             g_known       = NULL;
static int               g_method      = SHELL_METHOD_IOC;
static int               g_vary        = 0;
static int               g_freq_loaded = 0;
static int               g_bounds      = 0; /* 1: minimum score set, 2: maximum score set */
static int               g_candidates  = 20000;
static int               g_plug_moves  = 13;
static float             g_climb       = 100.0f;

/* ─────────────────────────────────────────────────────────────────────────
 * Forward declarations
 * ───────────────────────────────────────────────────────────────────────── */
static void        cmd_lddict(const char*);
static void        cmd_ldfreq(const char*);
static void        cmd_ldngram(const char*);
static void        cmd_ldcipher(const char*);
static void        cmd_score(void);
static void        cmd_set(const char*);
static void        cmd_attribute(const char*);
static void        cmd_analyze(void);
static void        cmd_search(void);
static void        cmd_show(const char*);
static void        cmd_clear(const char*);
static void        cmd_help(void);

static void        set_cipher_str(const char*);
static void        set_cipher_file(const char*);
static void        print_scores_top(int);
static ScoreFunc   pick_score_func(void);
static void        lower_copy(char*, const char*, size_t);
static const char* skip_ws(const char*);
static void        extract_token(const char*, char*, size_t, const char**);
static char*       read_line(FILE*);
static int         set_flag(const char*, const char*, int);

/* ─────────────────────────────────────────────────────────────────────────
 * Entry point
 * ───────────────────────────────────────────────────────────────────────── */
int start_shell(void) {
    EnigmaCrackParams* params = enigma_crack_params_new();
    if (!params) {
        fprintf(stderr, "Out of memory\n");
        return 1;
    }
    g_cfg = *params;
    free(params); // g_cfg now owns the score list
    g_cipher      = NULL;
    g_known       = NULL;
    g_method      = SHELL_METHOD_IOC;
    g_vary        = 0;
    g_freq_loaded = 0;
    g_bounds      = 0;

    printf("enigmacrack shell  (libenigma %s)\n", enigma_version());
    printf("Type 'help' or '?' for available commands.\n\n");

    char* input   = NULL;
    int   running = 1;

    while (running) {
        printf("enigmacrack> ");
        fflush(stdout);

        free(input);
        input = read_line(stdin);
        if (!input) {
            printf("\n");
            break;
        }

        int len = (int) strlen(input);
        while (len > 0 && isspace((unsigned char) input[len - 1]))
            input[--len] = '\0';

        if (len == 0)
            continue;

        char        first[64] = { 0 };
        const char* args      = NULL;
        extract_token(input, first, sizeof(first), &args);

        if (!strcmp(first, "exit") || !strcmp(first, "quit") || !strcmp(first, "q")) {
            running = 0;

        } else if (!strcmp(first, "lddict") || !strcmp(first, "ldd")) {
            cmd_lddict(args);

        } else if (!strcmp(first, "ldfreq") || !strcmp(first, "ldf")) {
            cmd_ldfreq(args);

        } else if (!strcmp(first, "ldngram") || !strcmp(first, "ldn")) {
            cmd_ldngram(args);

        } else if (!strcmp(first, "ldcipher") || !strcmp(first, "ldc")) {
            cmd_ldcipher(args);

        } else if (!strcmp(first, "score") || !strcmp(first, "sc")) {
            cmd_score();

        } else if (!strcmp(first, "set")) {
            cmd_set(args);

        } else if (!strcmp(first, "sm")) {
            char tmp[64];
            snprintf(tmp, sizeof(tmp), "method %.40s", args ? args : "");
            cmd_set(tmp);

        } else if (!strcmp(first, "attribute") || !strcmp(first, "attr")) {
            cmd_attribute(args);

        } else if (!strcmp(first, "analyze") || !strcmp(first, "analyse") || !strcmp(first, "an")) {
            cmd_analyze();

        } else if (!strcmp(first, "search") || !strcmp(first, "all")) {
            cmd_search();

        } else if (!strcmp(first, "show")) {
            cmd_show(args);

        } else if (!strcmp(first, "cfg") || !strcmp(first, "config")) {
            cmd_show("config");

        } else if (!strcmp(first, "vars") || !strcmp(first, "vary")) {
            cmd_show("vary");

        } else if (!strcmp(first, "clear")) {
            cmd_clear(args);

        } else if (!strcmp(first, "help") || !strcmp(first, "h") || !strcmp(first, "?")) {
            cmd_help();

        } else {
            printf("Unknown command: '%s'. Type 'help' for usage.\n", first);
        }
    }

    free(input);
    enigma_free_dict(&g_cfg);
    free(g_cfg.ngrams);
    free(g_cfg.score_list->scores);
    free(g_cfg.score_list);
    free(g_cipher);
    free(g_known);

    return 0;
}

/* ─────────────────────────────────────────────────────────────────────────
 * Command implementations
 * ───────────────────────────────────────────────────────────────────────── */

static void cmd_lddict(const char* path) {
    if (!path || !*path) {
        printf("Usage: lddict <file>  (ldd)\n");
        return;
    }
    // Load into a scratch copy, so a failed load keeps the dictionary already loaded
    EnigmaCrackParams loaded;
    memset(&loaded, 0, sizeof(loaded));
    if (enigma_load_dict_f(&loaded, path)) {
        enigma_free_dict(&loaded);
        printf("Error: failed to load dictionary from '%s'.\n", path);
        return;
    }
    enigma_free_dict(&g_cfg);
    g_cfg.dictionary = loaded.dictionary;
    g_cfg.flags |= ENIGMA_FLAG_DICTIONARY_MATCH;
    printf("Dictionary loaded from '%s'. Results with two dictionary words are marked D.\n", path);
}

static void cmd_ldfreq(const char* path) {
    if (!path || !*path) {
        printf("Usage: ldfreq <file>  (ldf)\n");
        printf("File format: one 'LETTER FREQUENCY' pair per line (e.g. 'A 0.08167').\n");
        return;
    }
    FILE* f = fopen(path, "r");
    if (!f) {
        printf("Error: cannot open '%s'.\n", path);
        return;
    }

    char  line[64];
    int   loaded = 0;
    float freqs[26];
    memset(freqs, 0, sizeof(freqs));

    while (fgets(line, sizeof(line), f) && loaded < 26) {
        char  letter;
        float freq;
        if (sscanf(line, " %c %f", &letter, &freq) == 2) {
            int idx = toupper((unsigned char) letter) - 'A';
            if (idx >= 0 && idx < 26) {
                freqs[idx] = freq;
                loaded++;
            }
        }
    }
    fclose(f);

    if (loaded == 0) {
        printf("Error: no valid frequency entries found in '%s'.\n", path);
        return;
    }
    if (loaded < 26)
        printf("Warning: only %d/26 letter frequencies loaded from '%s'.\n", loaded, path);

    memcpy(g_cfg.frequency_targets, freqs, sizeof(freqs));
    g_cfg.frequency_offset = 0.01f;
    g_cfg.flags |= ENIGMA_FLAG_FREQUENCY;
    g_freq_loaded = 1;
    printf("Frequency table loaded (%d entries) from '%s'.\n", loaded, path);
}

static void cmd_ldngram(const char* path) {
    if (!path || !*path) {
        printf("Usage: ldngram <file>  (ldn)\n");
        return;
    }
    // A failed load keeps the table already loaded
    if (enigma_load_ngrams(&g_cfg, path)) {
        printf("Error: failed to load n-grams from '%s'.\n", path);
    } else {
        printf("N-grams (n=%d) loaded from '%s'.\n", g_cfg.n, path);
    }
}

static void cmd_ldcipher(const char* path) {
    if (!path || !*path) {
        printf("Usage: ldcipher <file>  (ldc)\n");
        return;
    }
    set_cipher_file(path);
}

static void cmd_score(void) { print_scores_top(SHELL_DISPLAY_SCORES); }

static void cmd_set(const char* args) {
    if (!args || !*args) {
        printf("Usage: set <attribute> [value]\n");
        printf("Attributes: method, minscore, maxscore, cipher, known, xsep, rotors,\n");
        printf("            positions, reflector, plugboard, candidates, plugmoves,\n");
        printf("            climb, keep\n");
        return;
    }

    char        attr[64] = { 0 };
    const char* val      = NULL;
    extract_token(args, attr, sizeof(attr), &val);

    if (!strcmp(attr, "method") || !strcmp(attr, "meth") || !strcmp(attr, "m")) {
        if (!val || !*val) {
            printf("Usage: set method <ioc|ngram|dict>\n");
            return;
        }
        char mlow[16] = { 0 };
        lower_copy(mlow, val, sizeof(mlow));
        if (!strcmp(mlow, "ioc")) {
            g_method = SHELL_METHOD_IOC;
            printf("Method set to IOC.\n");
        } else if (!strcmp(mlow, "ngram")) {
            g_method = SHELL_METHOD_NGRAM;
            printf("Method set to ngram.\n");
        } else if (!strcmp(mlow, "dict")) {
            g_method = SHELL_METHOD_DICT;
            printf("Method set to dict (1 if two dictionary words appear, else 0).\n");
        } else {
            printf("Unknown method '%s'. Use 'ioc', 'ngram' or 'dict'.\n", val);
        }

    } else if (!strcmp(attr, "lang") || !strcmp(attr, "language")) {
        printf("'set lang' has been removed: it did not change the results. Use 'set minscore'\n");
        printf("and 'set maxscore' to show only results within a score range.\n");

    } else if (!strcmp(attr, "minscore") || !strcmp(attr, "mins") || !strcmp(attr, "maxscore")
               || !strcmp(attr, "maxs")) {
        int   isMin = attr[2] == 'n';
        int   bit   = isMin ? 1 : 2;
        char  low[16];
        char* end;
        lower_copy(low, (val && *val) ? val : "", sizeof(low));
        if (!*low) {
            printf("Usage: set %s <score|off>\n", isMin ? "minscore" : "maxscore");
            return;
        }
        if (!strcmp(low, "off")) {
            g_bounds &= ~bit;
            printf("%s score filter off.\n", isMin ? "Minimum" : "Maximum");
            return;
        }
        float score = strtof(val, &end);
        if (end == val || *skip_ws(end)) {
            printf("Error: '%s' is not a number.\n", val);
            return;
        }
        if (isMin) {
            g_cfg.min_score = score;
        } else {
            g_cfg.max_score = score;
        }
        g_bounds |= bit;
        printf("Showing only results scoring %s %.6f.\n", isMin ? "at least" : "at most", score);

    } else if (!strcmp(attr, "known") || !strcmp(attr, "crib")) {
        char low[8];
        lower_copy(low, (val && *val) ? val : "", sizeof(low));
        if (!*low) {
            printf("Usage: set known <plaintext|off>\n");
            return;
        }
        if (!strcmp(low, "off")) {
            g_cfg.flags &= ~ENIGMA_FLAG_KNOWN_PLAINTEXT;
            printf("Known plaintext off.\n");
            return;
        }
        char* known = malloc(strlen(val) + 1);
        if (!known) {
            printf("Error: out of memory.\n");
            return;
        }
        size_t n = 0;
        for (const char* p = val; *p; p++) {
            if (isalpha((unsigned char) *p)) {
                known[n++] = (char) toupper((unsigned char) *p);
            }
        }
        known[n] = '\0';
        if (n == 0) {
            free(known);
            printf("Error: the known plaintext has no letters.\n");
            return;
        }
        free(g_known);
        g_known                      = known;
        g_cfg.known_plaintext        = g_known;
        g_cfg.known_plaintext_length = (int) n;
        g_cfg.flags |= ENIGMA_FLAG_KNOWN_PLAINTEXT;
        printf("Known plaintext set: results that contain %s are marked P.\n", g_known);

    } else if (!strcmp(attr, "xsep") || !strcmp(attr, "x")) {
        if (set_flag(val, "X-separated words", ENIGMA_FLAG_X_SEPARATED)) {
            printf("Usage: set xsep <on|off>\n");
        }

    } else if (!strcmp(attr, "candidates") || !strcmp(attr, "plugmoves")
               || !strcmp(attr, "climb")) {
        char* end;
        float v = (val && *val) ? strtof(val, &end) : 0.0f;
        if (!val || !*val || end == val || *skip_ws(end)) {
            printf("Usage: set %s <number>\n", attr);
            return;
        }
        if (attr[0] == 'c' && attr[1] == 'a') {
            if (v < 1 || v != (int) v) {
                printf("Error: candidates must be a positive whole number.\n");
                return;
            }
            g_candidates = (int) v;
        } else if (attr[0] == 'p') {
            if (v < 0 || v != (int) v) {
                printf("Error: plugmoves must be a whole number, 0 or more.\n");
                return;
            }
            g_plug_moves = (int) v;
        } else {
            if (!(v > 0.0f) || v > 100.0f) {
                printf("Error: climb must be above 0 and at most 100.\n");
                return;
            }
            g_climb = v;
        }
        printf("%s set to %g.\n", attr, v);

    } else if (!strcmp(attr, "keep")) {
        char low[16];
        lower_copy(low, (val && *val) ? val : "", sizeof(low));
        if (!strcmp(low, "none")) {
            g_cfg.fixed = 0;
        } else if (!strcmp(low, "rotors")) {
            g_cfg.fixed = ENIGMA_ROTORS_DEFINED;
        } else if (!strcmp(low, "reflector")) {
            g_cfg.fixed = ENIGMA_REFLECTOR_DEFINED;
        } else if (!strcmp(low, "both")) {
            g_cfg.fixed = ENIGMA_ROTORS_DEFINED | ENIGMA_REFLECTOR_DEFINED;
        } else {
            printf("Usage: set keep <none|rotors|reflector|both>\n");
            printf("  What 'search' keeps from the current settings instead of searching.\n");
            return;
        }
        printf("'search' will keep: %s.\n", low);

    } else if (!strcmp(attr, "cipher") || !strcmp(attr, "ciphertext") || !strcmp(attr, "ct")) {
        if (!val || !*val) {
            printf("Usage: set cipher <text>\n");
            return;
        }
        set_cipher_str(val);

    } else if (!strcmp(attr, "rotors") || !strcmp(attr, "rots") || !strcmp(attr, "w")) {
        if (!val || !*val) {
            printf("Usage: set rotors <I II III>  (3 or 4 rotors, left to right)\n");
            return;
        }
        if (enigma_load_rotor_config(&g_cfg.enigma, val)) {
            printf("Error: invalid rotor spec '%s'.\n", val);
            printf("Valid rotor names: I to VIII, or Beta or Gamma first of four for an M4\n");
        } else {
            printf("Rotors set to: %s\n", val);
        }

    } else if (!strcmp(attr, "positions") || !strcmp(attr, "pos") || !strcmp(attr, "p")) {
        if (!val || !*val) {
            printf("Usage: set positions <ABC>  (one letter per rotor, left to right)\n");
            return;
        }
        if (enigma_load_rotor_positions(&g_cfg.enigma, val)) {
            printf("Error: invalid positions '%s'. Must be one letter per rotor (%d).\n",
                   val,
                   g_cfg.enigma.rotor_count);
        } else {
            printf("Rotor positions set to: %s\n", val);
        }

    } else if (!strcmp(attr, "reflector") || !strcmp(attr, "refl") || !strcmp(attr, "u")) {
        if (!val || !*val) {
            printf("Usage: set reflector <A|B|C|B-thin|C-thin>\n");
            return;
        }
        if (enigma_load_reflector_config(&g_cfg.enigma, val)) {
            printf("Error: invalid reflector '%s'. Valid: A, B, C, B-thin, C-thin\n", val);
        } else {
            printf("Reflector set to: %s\n", val);
        }

    } else if (!strcmp(attr, "plugboard") || !strcmp(attr, "plug") || !strcmp(attr, "s")) {
        if (!val || !*val) {
            printf("Usage: set plugboard <ABCD>  (letter pairs, e.g. 'ABCD' for A<->B, C<->D)\n");
            return;
        }
        if (enigma_load_plugboard_config(&g_cfg.enigma, val)) {
            printf("Error: invalid plugboard '%s'. Must be pairs of letters, each used once.\n",
                   val);
        } else {
            printf("Plugboard set to: %s\n", val);
        }

    } else {
        printf("Unknown attribute '%s'. Type 'set' for the list.\n", attr);
    }
}

static void cmd_attribute(const char* args) {
    if (!args || !*args) {
        printf("Usage: attribute <name> <on|off>  (attr)\n");
        printf("Names: r0 r1 r2 r3  r0p r1p r2p r3p  reflector  plugboard\n");
        return;
    }

    char        name[32] = { 0 };
    const char* rest     = NULL;
    extract_token(args, name, sizeof(name), &rest);

    char state[8] = { 0 };
    lower_copy(state, (rest && *rest) ? rest : "", sizeof(state));

    if (!*state) {
        printf("Usage: attribute %s <on|off>\n", name);
        return;
    }

    int turn_on;
    if (!strcmp(state, "on") || !strcmp(state, "1") || !strcmp(state, "yes")) {
        turn_on = 1;
    } else if (!strcmp(state, "off") || !strcmp(state, "0") || !strcmp(state, "no")) {
        turn_on = 0;
    } else {
        printf("Invalid state '%s'. Use 'on' or 'off'.\n", state);
        return;
    }

    int flag = 0;
    if (!strcmp(name, "r0"))
        flag = SHELL_VARY_R0;
    else if (!strcmp(name, "r1"))
        flag = SHELL_VARY_R1;
    else if (!strcmp(name, "r2"))
        flag = SHELL_VARY_R2;
    else if (!strcmp(name, "r3"))
        flag = SHELL_VARY_R3;
    else if (!strcmp(name, "r0p"))
        flag = SHELL_VARY_R0P;
    else if (!strcmp(name, "r1p"))
        flag = SHELL_VARY_R1P;
    else if (!strcmp(name, "r2p"))
        flag = SHELL_VARY_R2P;
    else if (!strcmp(name, "r3p"))
        flag = SHELL_VARY_R3P;
    else if (!strcmp(name, "reflector") || !strcmp(name, "refl"))
        flag = SHELL_VARY_REFLECTOR;
    else if (!strcmp(name, "plugboard") || !strcmp(name, "plug"))
        flag = SHELL_VARY_PLUGBOARD;
    else {
        printf("Unknown attribute '%s'.\n", name);
        printf("Valid: r0, r1, r2, r3, r0p, r1p, r2p, r3p, reflector, plugboard\n");
        return;
    }

    if (turn_on) {
        g_vary |= flag;
        printf("Attribute '%s' ON  -- will be varied in analysis.\n", name);
    } else {
        g_vary &= ~flag;
        printf("Attribute '%s' OFF -- will be held fixed.\n", name);
    }
}

static void cmd_analyze(void) {
    if (!g_cfg.ciphertext || g_cfg.ciphertext_length == 0) {
        printf("Error: no ciphertext set.\n");
        printf("  Use 'set cipher <text>' or 'ldcipher <file>'.\n");
        return;
    }
    if (g_vary == 0) {
        printf("Error: no attributes set to vary.\n");
        printf("  Use 'attribute <name> on' (e.g. 'attribute r0p on').\n");
        return;
    }

    ScoreFunc scoreFunc = pick_score_func();
    if (!scoreFunc)
        return;
    if (enigma_validate_config(&g_cfg.enigma)) {
        printf("Error: the current settings do not make a valid machine (see 'show config').\n");
        return;
    }

    g_cfg.score_list->score_count = 0;

    int rotor_count               = g_cfg.enigma.rotor_count;
    int analyzed                  = 0;

    /* ── Rotor identity ── */
    int r_on[4] = {
        !!(g_vary & SHELL_VARY_R0),
        !!(g_vary & SHELL_VARY_R1),
        !!(g_vary & SHELL_VARY_R2),
        !!(g_vary & SHELL_VARY_R3),
    };
    int any_rotor     = r_on[0] | r_on[1] | r_on[2] | r_on[3];
    int all_rotors_on = 1;
    for (int i = 0; i < rotor_count; i++) {
        if (!r_on[i]) {
            all_rotors_on = 0;
            break;
        }
    }

    if (any_rotor) {
        if (all_rotors_on) {
            printf("  Cracking all %d rotor slots (exhaustive)...\n", rotor_count);
            enigma_crack_rotors(&g_cfg, scoreFunc);
        } else {
            for (int i = 0; i < 4; i++) {
                if (r_on[i]) {
                    printf("  Cracking rotor in slot %d...\n", i);
                    enigma_crack_rotor(&g_cfg, i, scoreFunc);
                }
            }
        }
        analyzed = 1;
    }

    /* ── Rotor starting positions ── */
    int rp_on[4] = {
        !!(g_vary & SHELL_VARY_R0P),
        !!(g_vary & SHELL_VARY_R1P),
        !!(g_vary & SHELL_VARY_R2P),
        !!(g_vary & SHELL_VARY_R3P),
    };
    int any_pos    = rp_on[0] | rp_on[1] | rp_on[2] | rp_on[3];
    int all_pos_on = 1;
    for (int i = 0; i < rotor_count; i++) {
        if (!rp_on[i]) {
            all_pos_on = 0;
            break;
        }
    }

    if (any_pos) {
        if (all_pos_on) {
            printf("  Cracking all %d rotor positions (exhaustive)...\n", rotor_count);
            enigma_crack_rotor_positions(&g_cfg, scoreFunc);
        } else {
            for (int i = 0; i < 4; i++) {
                if (rp_on[i]) {
                    printf("  Cracking starting position of slot %d...\n", i);
                    enigma_crack_rotor_position(&g_cfg, i, scoreFunc);
                }
            }
        }
        analyzed = 1;
    }

    /* ── Reflector ── */
    if (g_vary & SHELL_VARY_REFLECTOR) {
        printf("  Cracking reflector...\n");
        enigma_crack_reflector(&g_cfg, scoreFunc);
        analyzed = 1;
    }

    /* ── Plugboard ── */
    if (g_vary & SHELL_VARY_PLUGBOARD) {
        printf("  Cracking plugboard...\n");
        enigma_crack_plugboard(&g_cfg, scoreFunc);
        analyzed = 1;
    }

    if (!analyzed) {
        printf("Nothing to analyze.\n");
        return;
    }

    printf("Analysis complete. %d configuration(s) evaluated.\n\n", g_cfg.score_list->score_count);
    print_scores_top(SHELL_DISPLAY_SCORES);
}

static void cmd_search(void) {
    if (!g_cfg.ciphertext || g_cfg.ciphertext_length < 4) {
        printf("Error: set at least 4 letters of ciphertext first ('set cipher' or 'ldcipher').\n");
        return;
    }
    if (!g_cfg.ngrams) {
        printf("Error: the joint search scores with n-grams. Use 'ldngram <file>' first.\n");
        return;
    }
    if (enigma_validate_config(&g_cfg.enigma)) {
        printf("Error: the current settings do not make a valid machine (see 'show config').\n");
        return;
    }
    ScoreFunc fine = g_cfg.n == 2   ? enigma_bigram_score
                     : g_cfg.n == 3 ? enigma_trigram_score
                                    : enigma_quadgram_score;

    printf("Searching rotor order, positions, reflector and plugboard together"
           " (%d rotors%s)...\n",
           g_cfg.enigma.rotor_count,
           enigma_is_greek_rotor(g_cfg.enigma.rotors[3]) ? ", M4" : "");
    printf("This can take minutes to hours; see 'help search'.\n");
    fflush(stdout);

    g_cfg.score_list->score_count = 0;
    if (enigma_crack_all(&g_cfg, g_candidates, g_plug_moves, g_climb / 100.0f, fine)) {
        printf("Error: the search failed.\n");
        return;
    }
    printf("Search complete. %d result(s).\n\n", g_cfg.score_list->score_count);
    print_scores_top(SHELL_DISPLAY_SCORES);
}

static void cmd_show(const char* args) {
    char what[32] = { 0 };
    lower_copy(what, (args && *args) ? args : "", sizeof(what));

    if (!*what || !strcmp(what, "config") || !strcmp(what, "cfg")) {
        char buf[128];
        enigma_print_config(&g_cfg.enigma, buf);
        printf("Enigma config  : %s\n", buf);
        printf("Method         : %s\n",
               g_method == SHELL_METHOD_IOC     ? "IOC"
               : g_method == SHELL_METHOD_NGRAM ? "ngram"
                                                : "dict");
        printf("N-gram n       : %d\n", g_cfg.n);
        printf("Score filter   : ");
        if (g_bounds & 1)
            printf("at least %.6f ", g_cfg.min_score);
        if (g_bounds & 2)
            printf("at most %.6f", g_cfg.max_score);
        printf("%s\n", g_bounds ? "" : "none");
        printf("Known text     : %s\n",
               (g_cfg.flags & ENIGMA_FLAG_KNOWN_PLAINTEXT) ? g_cfg.known_plaintext : "(not set)");
        printf("X-separated    : %s\n", (g_cfg.flags & ENIGMA_FLAG_X_SEPARATED) ? "on" : "off");
        printf("Search         : candidates %d, plugmoves %d, climb %g%%, keep %s\n",
               g_candidates,
               g_plug_moves,
               g_climb,
               g_cfg.fixed == 0                          ? "none"
               : g_cfg.fixed == ENIGMA_ROTORS_DEFINED    ? "rotors"
               : g_cfg.fixed == ENIGMA_REFLECTOR_DEFINED ? "reflector"
                                                         : "both");
        printf("Ciphertext     : ");
        if (g_cfg.ciphertext && g_cfg.ciphertext_length > 0) {
            int show = (int) g_cfg.ciphertext_length > 52 ? 52 : (int) g_cfg.ciphertext_length;
            printf("%.*s", show, g_cfg.ciphertext);
            if ((int) g_cfg.ciphertext_length > show)
                printf("...");
            printf("  (%zu chars)\n", g_cfg.ciphertext_length);
        } else {
            printf("(not set)\n");
        }
        printf("Dictionary     : %s\n", g_cfg.dictionary ? "loaded" : "not loaded");
        printf("N-grams        : %s\n", g_cfg.ngrams ? "loaded" : "not loaded");
        printf("Freq table     : %s\n", g_freq_loaded ? "loaded" : "not loaded");
        printf("Scores cached  : %d\n", g_cfg.score_list->score_count);

    } else if (!strcmp(what, "vary") || !strcmp(what, "vars")) {
        static const struct {
            int         flag;
            const char* name;
            const char* desc;
        } attrs[] = {
            { SHELL_VARY_R0, "r0", "rotor at slot 0 (right-most)" },
            { SHELL_VARY_R1, "r1", "rotor at slot 1" },
            { SHELL_VARY_R2, "r2", "rotor at slot 2" },
            { SHELL_VARY_R3, "r3", "rotor at slot 3 (4-rotor)" },
            { SHELL_VARY_R0P, "r0p", "starting position of r0" },
            { SHELL_VARY_R1P, "r1p", "starting position of r1" },
            { SHELL_VARY_R2P, "r2p", "starting position of r2" },
            { SHELL_VARY_R3P, "r3p", "starting position of r3" },
            { SHELL_VARY_REFLECTOR, "reflector", "reflector (UKW)" },
            { SHELL_VARY_PLUGBOARD, "plugboard", "plugboard (Steckerbrett)" },
        };
        printf("Varied attributes:\n");
        for (int i = 0; i < 10; i++) {
            printf("  %-10s  [%s]  %s\n",
                   attrs[i].name,
                   (g_vary & attrs[i].flag) ? " ON" : "OFF",
                   attrs[i].desc);
        }

    } else if (!strcmp(what, "scores") || !strcmp(what, "score")) {
        cmd_score();

    } else {
        printf("Usage: show <config|vary|scores>\n");
    }
}

static void cmd_clear(const char* args) {
    char what[32] = { 0 };
    lower_copy(what, (args && *args) ? args : "scores", sizeof(what));
    if (!strcmp(what, "scores") || !strcmp(what, "score")) {
        g_cfg.score_list->score_count = 0;
        printf("Score list cleared.\n");
    } else {
        printf("Usage: clear [scores]\n");
    }
}

static void cmd_help(void) {
    printf("enigmacrack shell -- interactive Enigma cryptanalysis\n\n"
           "Data loading:\n"
           "  lddict  <file>    ldd   Dictionary (one word per line, any order or case)\n"
           "  ldfreq  <file>    ldf   Letter frequencies ('A 0.08167' per line)\n"
           "  ldngram <file>    ldn   N-gram file (from genngrams)\n"
           "  ldcipher <file>   ldc   Ciphertext file (letters only are kept)\n\n"
           "Configuration  (set):\n"
           "  set method  <ioc|ngram|dict>     sm <m>    Scoring method\n"
           "  set cipher  <text>                       Ciphertext (letters only are kept)\n"
           "  set known   <text|off>                   Known plaintext: matches marked P\n"
           "  set xsep    <on|off>                     Words separated by X (for lddict)\n"
           "  set minscore <f|off>                     Show only results scoring >= f\n"
           "  set maxscore <f|off>                     Show only results scoring <= f\n"
           "  set rotors  <I II III>                   Rotors, left to right (last is fastest);\n"
           "                                           for an M4, Beta or Gamma first\n"
           "  set positions <ABC>                      Starting positions, left to right\n"
           "  set reflector <A|B|C|B-thin|C-thin>      Reflector (UKW)\n"
           "  set plugboard <ABCD>                     Plugboard pairs\n\n"
           "Vary attributes  (attribute / attr):\n"
           "  attribute <name> on|off\n"
           "  Names: r0  r1  r2  r3            rotor in slot 0-3 (slot 0 is right-most,\n"
           "                                          the last one in 'set rotors')\n"
           "         r0p r1p r2p r3p           starting position of slot 0-3\n"
           "         reflector  plugboard\n"
           "  When ALL slots for the current rotor count are ON, an exhaustive\n"
           "  combined search is used; otherwise each slot is cracked independently.\n\n"
           "Analysis:\n"
           "  analyze  an   Crack the varied attributes; show the top 10 results\n"
           "  search   all  Joint search of rotor order, positions, reflector and\n"
           "                plugboard (needs ldngram; minutes for 3 rotors, hours for an M4)\n"
           "    set candidates <n>   Candidates to refine (default 20000)\n"
           "    set plugmoves  <n>   Plugboard moves per setting (default 13; 0 is faster\n"
           "                         but only handles light plugboards)\n"
           "    set climb      <p>   Percent of start positions to climb (default 100)\n"
           "    set keep <none|rotors|reflector|both>  Keep these from the current settings\n\n"
           "Display:\n"
           "  score    sc              Top 10 scores from the last analysis\n"
           "  show config    cfg       Enigma + shell state\n"
           "  show vary      vars      Which attributes are varied\n"
           "  show scores              Same as 'score'\n"
           "  clear [scores]           Discard the current score list\n"
           "  Markers: D two dictionary words, F letter frequencies match, P known text\n\n"
           "Other:\n"
           "  help  h  ?   This help\n"
           "  exit  quit q Quit\n");
}

/* ─────────────────────────────────────────────────────────────────────────
 * Internal helpers
 * ───────────────────────────────────────────────────────────────────────── */

/* Set the ciphertext: the letters of `s`, upper-cased. Spaces and punctuation are dropped, as
 * they were not enciphered. */
static void set_cipher_str(const char* s) {
    char* cipher = malloc(strlen(s) + 1);
    if (!cipher) {
        printf("Error: out of memory.\n");
        return;
    }
    size_t n = 0;
    for (size_t i = 0; s[i]; i++) {
        unsigned char c = (unsigned char) s[i];
        if (isalpha(c)) {
            cipher[n++] = (char) toupper(c);
        }
    }
    cipher[n] = '\0';
    free(g_cipher);
    g_cipher                      = cipher;
    g_cfg.ciphertext              = g_cipher;
    g_cfg.ciphertext_length       = n;
    g_cfg.score_list->score_count = 0; // scores for another ciphertext no longer apply
    printf("Ciphertext set (%lu letters).\n", (unsigned long) n);
}

/* Set the ciphertext from a whole file. */
static void set_cipher_file(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) {
        printf("Error: cannot open '%s'.\n", path);
        return;
    }
    size_t size = 4096, length = 0;
    char*  buf = malloc(size);
    int    c;
    while (buf && (c = fgetc(f)) != EOF) {
        if (length + 1 >= size) {
            char* bigger = realloc(buf, size * 2);
            if (!bigger) {
                free(buf);
                buf = NULL;
                break;
            }
            buf = bigger;
            size *= 2;
        }
        buf[length++] = (char) c;
    }
    fclose(f);
    if (!buf) {
        printf("Error: out of memory.\n");
        return;
    }
    buf[length] = '\0';
    set_cipher_str(buf);
    free(buf);
}

/* Read a line of any length, without its line break. Returns NULL at end of input. */
static char* read_line(FILE* f) {
    size_t size = 256, length = 0;
    char*  line = malloc(size);
    int    c;
    if (!line) {
        return NULL;
    }
    while ((c = fgetc(f)) != EOF && c != '\n') {
        if (length + 1 >= size) {
            char* bigger = realloc(line, size * 2);
            if (!bigger) {
                free(line);
                return NULL;
            }
            line = bigger;
            size *= 2;
        }
        line[length++] = (char) c;
    }
    if (c == EOF && length == 0) {
        free(line);
        return NULL;
    }
    line[length] = '\0';
    return line;
}

/* Turn a flag on or off from "on"/"off"; returns non-zero if the value is neither. */
static int set_flag(const char* val, const char* name, int flag) {
    char low[8];
    lower_copy(low, (val && *val) ? val : "", sizeof(low));
    if (!strcmp(low, "on")) {
        g_cfg.flags |= flag;
    } else if (!strcmp(low, "off")) {
        g_cfg.flags &= ~flag;
    } else {
        return 1;
    }
    printf("%s %s.\n", name, low);
    return 0;
}

static void print_scores_top(int n) {
    if (!g_cfg.score_list || g_cfg.score_list->score_count == 0) {
        printf("No scores yet. Run 'analyze' first.\n");
        return;
    }
    enigma_score_list_sort(g_cfg.score_list);

    printf("Top %d of %d%s:\n",
           n,
           g_cfg.score_list->score_count,
           g_bounds ? " (score filter on)" : "");
    printf("  %-3s  %-12s  %-3s  %s\n", "#", "Score", "Fl.", "Config");
    printf("  ---  ------------  ---  ------\n");

    char buf[128];
    int  shown = 0;
    for (int i = 0; i < g_cfg.score_list->score_count && shown < n; i++) {
        EnigmaScore* s = &g_cfg.score_list->scores[i];
        if (((g_bounds & 1) && s->score < g_cfg.min_score)
            || ((g_bounds & 2) && s->score > g_cfg.max_score)) {
            continue;
        }
        shown++;
        enigma_print_config(&s->enigma, buf);
        char flags[4] = "---";
        if (s->flags & ENIGMA_FLAG_DICTIONARY_MATCH)
            flags[0] = 'D';
        if (s->flags & ENIGMA_FLAG_FREQUENCY)
            flags[1] = 'F';
        if (s->flags & ENIGMA_FLAG_KNOWN_PLAINTEXT)
            flags[2] = 'P';
        printf("  %-3d  %-12.6f  %s  %s\n", shown, s->score, flags, buf);
    }
}

static ScoreFunc pick_score_func(void) {
    if (g_method == SHELL_METHOD_IOC) {
        return enigma_ioc_score;
    }
    if (g_method == SHELL_METHOD_DICT) {
        if (!g_cfg.dictionary) {
            printf("Error: no dictionary loaded. Use 'lddict <file>'.\n");
            return NULL;
        }
        return enigma_brute_score;
    }
    if (g_method == SHELL_METHOD_NGRAM) {
        if (!g_cfg.ngrams) {
            printf("Error: no n-grams loaded. Use 'ldngram <file>'.\n");
            return NULL;
        }
        switch (g_cfg.n) {
        case 2:
            return enigma_bigram_score;
        case 3:
            return enigma_trigram_score;
        case 4:
            return enigma_quadgram_score;
        default:
            printf("Error: n-gram length %d is not supported (must be 2-4).\n", g_cfg.n);
            return NULL;
        }
    }
    printf("Error: unknown method %d.\n", g_method);
    return NULL;
}

static void lower_copy(char* dest, const char* src, size_t n) {
    size_t i = 0;
    while (i < n - 1 && src[i]) {
        dest[i] = (char) tolower((unsigned char) src[i]);
        i++;
    }
    dest[i] = '\0';
}

static const char* skip_ws(const char* s) {
    while (*s && isspace((unsigned char) *s))
        s++;
    return s;
}

static void extract_token(const char* s, char* tok, size_t tok_sz, const char** rest) {
    s        = skip_ws(s);
    size_t i = 0;
    while (i < tok_sz - 1 && *s && !isspace((unsigned char) *s)) {
        tok[i++] = (char) tolower((unsigned char) *s++);
    }
    tok[i] = '\0';
    while (*s && !isspace((unsigned char) *s))
        s++;
    if (rest)
        *rest = skip_ws(s);
}

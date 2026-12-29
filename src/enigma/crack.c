/**
 * @file enigma/crack.c
 *
 * This file implements functions for cracking Enigma machine configurations
 * using various methods such as brute force and n-gram analysis. It includes
 * functions for loading dictionaries, scoring decrypted text, and finding
 * potential indices in the ciphertext where known plaintext may exist.
 */
#include "crack.h"

#ifdef __STDC_ALLOC_LIB__
#define __STDC_WANT_LIB_EXT2__ 1
#else
#define _POSIX_C_SOURCE 200809L
#endif

#include "common.h"
#include "enigma.h"
#include "io.h"
#include "reflector.h"
#include "rotor.h"

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ENIGMA_STATIC int  enigma_dict_match_word(const EnigmaCrackParams*, char*);
ENIGMA_STATIC void enigma_free_dictionary_node(EnigmaTrie*);

/**
 * @brief Create a new EnigmaCrackParams structure.
 *
 * This function allocates memory for a new EnigmaCrackParams structure.
 *
 * @return Pointer to the newly created EnigmaCrackParams structure, or NULL on failure.
 */
EMSCRIPTEN_KEEPALIVE EnigmaCrackParams* enigma_crack_params_new(void) {
    EnigmaCrackParams* params = malloc(sizeof(EnigmaCrackParams));
    if (!params) {
        return NULL;
    }
    return params;
}

/**
 * @brief Check what capabilities the EnigmaCrackParams structure has.
 *
 * This function checks if the EnigmaCrackParams structure is able to
 * be used to perform cracking operations.
 * The following flags are checked:
 * - ENIGMA_DICTIONARY_EXISTS: The dictionary exists and is not empty.
 * - ENIGMA_N_GRAMS_EXIST: The n-grams exist and are valid.
 * - ENIGMA_IOC_FREQS_EXIST: The IOC frequencies exist and are valid.
 * - ENIGMA_CIPHERTEXT_EXISTS: The ciphertext exists and is not empty.
 * - ENIGMA_SCORE_BOUNDS_EXIST: The score bounds exist and are valid.
 *
 * @param cfg Pointer to the EnigmaCrackParams structure.
 * @return A bitmask indicating the capabilities of the EnigmaCrackParams structure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_params_validate(const EnigmaCrackParams* cfg) {
    int    flags = 0;
    Enigma defaultEnigma;
    enigma_init_default_config(&defaultEnigma);

    if (cfg->dictionary) {
        flags |= ENIGMA_DICTIONARY_EXISTS;
    }

    if (cfg->ngrams && cfg->ngrams_length > 0 && cfg->n > 1 && cfg->n < 5) {
        flags |= ENIGMA_N_GRAMS_EXIST;
    }

    if (cfg->frequency_offset >= 0.0 && cfg->frequency_offset <= 1.0) {
        flags |= ENIGMA_IOC_FREQS_EXIST;
        for (int i = 0; i < 26; i++) {
            if (cfg->frequency_targets[i] < 0.0 || cfg->frequency_targets[i] > 1.0) {
                flags ^= ENIGMA_IOC_FREQS_EXIST;
            }
        }
    }

    if (cfg->ciphertext && cfg->ciphertext_length > 0) {
        flags |= ENIGMA_CIPHERTEXT_EXISTS;
    }

    if (cfg->max_score >= 0.0 && cfg->max_score <= 1.0 && cfg->min_score >= 0.0
        && cfg->min_score <= 1.0 && cfg->max_score > cfg->min_score) {
        flags |= ENIGMA_SCORE_BOUNDS_EXIST;
    }

    /*
     * TODO figure out a better way to do this. Default enigma may be passed to enigma_crack_auto(),
     * or a hypothesized enigma may contain the same values as the default enigma.
     */
    flags |= ENIGMA_ROTORS_DEFINED;
    for (int i = 0; i < cfg->enigma.rotor_count; i++) {
        if (cfg->enigma.rotors[i] == NULL) {
            flags ^= ENIGMA_ROTORS_DEFINED;
            break;
        }
    }

    flags |= ENIGMA_ROTOR_POSITIONS_DEFINED;
    for (int i = 0; i < cfg->enigma.rotor_count; i++) {
        if (cfg->enigma.rotor_indices[i] < 0 || cfg->enigma.rotor_indices[i] > 25) {
            flags ^= ENIGMA_ROTOR_POSITIONS_DEFINED;
            break;
        }
    }

    if (cfg->enigma.reflector != NULL) {
        flags |= ENIGMA_REFLECTOR_DEFINED;
    }

    for (int i = 0; i < 26; i++) {
        if (cfg->enigma.plugboard[i] > 0) {
            flags |= ENIGMA_PLUGBOARD_DEFINED;
            break;
        }
    }

    return flags;
}

/**
 * @brief Crack the plugboard using a scoring function.
 *
 * This function attempts to determine the plugboard settings used in the Enigma
 * machine by evaluating all possible plugboard configurations and scoring the
 * resulting plaintext using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_plugboard(EnigmaCrackParams* cfg,
                                                float (*scoreFunc)(const EnigmaCrackParams*,
                                                                   const char*)) {
    if (!cfg || !scoreFunc) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    Enigma enigma = cfg->enigma;
    Enigma enigmaTmp;
    int    curSettings   = strlen(cfg->enigma.plugboard) / 2;

    char*  plaintext     = malloc((cfg->ciphertext_length + 1) * sizeof(char));
    int    remaining[26] = { 0 };

    memset(remaining, 1, sizeof(remaining));
    for (int i = 0; i < curSettings * 2; i++) {
        if (enigma.plugboard[i] < 'A' || enigma.plugboard[i] > 'Z') {
            return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        }
        remaining[toupper(enigma.plugboard[i]) - 'A'] = 0;
    }

    for (char a = 'A'; a < 'Z'; a++) {
        if (!remaining[a - 'A']) {
            continue;
        }
        for (char b = 'A'; b <= 'Z'; b++) {
            if (a == b || !remaining[b - 'A']) {
                continue;
            }

            enigma.plugboard[curSettings * 2]     = a;
            enigma.plugboard[curSettings * 2 + 1] = b;
            enigma.plugboard[curSettings * 2 + 2] = '\0';
            enigmaTmp                             = enigma;

            enigma_encode_string(&enigmaTmp, cfg->ciphertext, plaintext, cfg->ciphertext_length);
            enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
        }
    }

    free(plaintext);

    return ENIGMA_SUCCESS;
}

/**
 * @brief Crack the reflector using a scoring function.
 *
 * This function attempts to determine the reflector used in the Enigma machine
 * by evaluating all possible reflectors and scoring the resulting plaintext
 * using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_reflector(EnigmaCrackParams* cfg,
                                                float (*scoreFunc)(const EnigmaCrackParams*,
                                                                   const char*)) {
    if (!cfg || !scoreFunc) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    Enigma enigma;
    Enigma enigmaTmp;
    char*  plaintext = malloc((cfg->ciphertext_length + 1) * sizeof(char));

    enigma           = cfg->enigma;
    for (int i = 0; i < ENIGMA_REFLECTOR_COUNT; i++) {
        enigma.reflector = enigma_reflectors[i];
        enigmaTmp        = enigma;

        enigma_encode_string(&enigmaTmp, cfg->ciphertext, plaintext, cfg->ciphertext_length);
        enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
    }

    free(plaintext);

    return ENIGMA_SUCCESS;
}

/**
 * @brief Crack the rotor using a scoring function.
 *
 * This function attempts to determine the rotor used in the Enigma machine
 * by evaluating all possible rotors and scoring the resulting plaintext
 * using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param targetRotor The index of the rotor to crack (0-based).
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_rotor(EnigmaCrackParams* cfg,
                                            int                targetRotor,
                                            float (*scoreFunc)(const EnigmaCrackParams*,
                                                               const char*)) {
    if (!cfg || !scoreFunc || targetRotor > 3) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    Enigma enigma;
    Enigma enigmaTmp;
    char*  plaintext = malloc((cfg->ciphertext_length + 1) * sizeof(char));

    enigma           = cfg->enigma;
    for (int i = 0; i < ENIGMA_ROTOR_COUNT; i++) {
        enigma.rotors[targetRotor] = enigma_rotors[i];
        enigmaTmp                  = enigma;
        enigma_encode_string(&enigmaTmp, cfg->ciphertext, plaintext, cfg->ciphertext_length);
        enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
    }

    free(plaintext);

    return ENIGMA_SUCCESS;
}

/**
 * @brief Crack the rotor order using a scoring function.
 *
 * This function attempts to determine the order of rotors used in the Enigma
 * machine by evaluating all possible rotor orders and scoring the resulting
 * plaintext using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_rotors(EnigmaCrackParams* cfg,
                                             float (*scoreFunc)(const EnigmaCrackParams*,
                                                                const char*)) {
    if (!cfg || !scoreFunc) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    Enigma enigma;
    Enigma enigmaTmp;
    char*  plaintext = malloc((cfg->ciphertext_length + 1) * sizeof(char));

    enigma           = cfg->enigma;
    for (int i = 0; i < ENIGMA_ROTOR_COUNT; i++) {
        for (int j = 0; j < ENIGMA_ROTOR_COUNT; j++) {
            if (i == j)
                continue;
            for (int k = 0; k < ENIGMA_ROTOR_COUNT; k++) {
                if (j == k || i == k)
                    continue;

                if (enigma.rotor_count == 4) {
                    for (int l = 0; l < ENIGMA_ROTOR_COUNT; l++) {
                        if (i == l || j == l || k == l)
                            continue;

                        enigma.rotors[0] = enigma_rotors[i];
                        enigma.rotors[1] = enigma_rotors[j];
                        enigma.rotors[2] = enigma_rotors[k];
                        enigma.rotors[3] = enigma_rotors[l];
                        enigmaTmp        = enigma;

                        enigma_encode_string(&enigmaTmp,
                                             cfg->ciphertext,
                                             plaintext,
                                             cfg->ciphertext_length);
                        enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
                    }
                } else {
                    enigma.rotors[0] = enigma_rotors[i];
                    enigma.rotors[1] = enigma_rotors[j];
                    enigma.rotors[2] = enigma_rotors[k];
                    enigmaTmp        = enigma;

                    enigma_encode_string(&enigmaTmp,
                                         cfg->ciphertext,
                                         plaintext,
                                         cfg->ciphertext_length);
                    enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
                }
            }
        }
    }

    free(plaintext);
    return ENIGMA_SUCCESS;
}

/**
 * @brief Crack a rotor's position using a scoring function.
 *
 * This function attempts to determine the starting position of the given rotor
 * by evaluating all possible rotor positions and scoring the
 * resulting plaintext using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_rotor_position(
    EnigmaCrackParams* cfg, int rotor, float (*scoreFunc)(const EnigmaCrackParams*, const char*)) {
    if (!cfg || !scoreFunc) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    Enigma enigma;
    Enigma enigmaTmp;
    char*  plaintext = malloc((cfg->ciphertext_length + 1) * sizeof(char));

    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        enigma                      = cfg->enigma;
        enigma.rotor_indices[rotor] = i;
        enigmaTmp                   = enigma;

        enigma_encode_string(&enigmaTmp, cfg->ciphertext, plaintext, cfg->ciphertext_length);
        enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
    }

    free(plaintext);
    return ENIGMA_SUCCESS;
}
/**
 * @brief Crack the rotor positions using a scoring function.
 *
 * This function attempts to determine the rotor starting positions of the
 * Enigma machine by evaluating all possible rotor positions and scoring the
 * resulting plaintext using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_rotor_positions(EnigmaCrackParams* cfg,
                                                      float (*scoreFunc)(const EnigmaCrackParams*,
                                                                         const char*)) {
    if (!cfg || !scoreFunc) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    Enigma enigma;
    Enigma enigmaTmp;
    char*  plaintext = malloc((cfg->ciphertext_length + 1) * sizeof(char));

    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        for (int j = 0; j < ENIGMA_ALPHA_SIZE; j++) {
            for (int k = 0; k < ENIGMA_ALPHA_SIZE; k++) {
                if (cfg->enigma.rotor_count == 4) {
                    for (int l = 0; l < ENIGMA_ALPHA_SIZE; l++) {
                        enigma                  = cfg->enigma;
                        enigma.rotor_indices[0] = i;
                        enigma.rotor_indices[1] = j;
                        enigma.rotor_indices[2] = k;
                        enigma.rotor_indices[3] = l;
                        enigmaTmp               = enigma;

                        enigma_encode_string(&enigmaTmp,
                                             cfg->ciphertext,
                                             plaintext,
                                             cfg->ciphertext_length);
                        enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
                    }
                } else {
                    enigma                  = cfg->enigma;
                    enigma.rotor_indices[0] = i;
                    enigma.rotor_indices[1] = j;
                    enigma.rotor_indices[2] = k;
                    enigmaTmp               = enigma;

                    enigma_encode_string(&enigmaTmp,
                                         cfg->ciphertext,
                                         plaintext,
                                         cfg->ciphertext_length);
                    enigma_score_append(cfg, &enigma, plaintext, scoreFunc(cfg, plaintext));
                }
            }
        }
    }

    free(plaintext);
    return ENIGMA_SUCCESS;
}

/* --- Joint search (enigma_crack_all) --- */

#define ENIGMA_ALL_MAX_RESULTS 100 //!< Maximum number of results appended to the score list
#define ENIGMA_ALL_MAX_CLIMB   64 //!< Maximum number of hill-climbing moves in the refinement stage
#define ENIGMA_ALL_TUPLE_MAX   1680 //!< 8*7*6*5, the most 4-rotor orderings there can be
#define ENIGMA_ALL_LANES       32 //!< Letter histograms are padded to 32 lanes for vectorization

/**
 * @brief A coarse-stage candidate: rotor settings plus a plugboard estimate.
 */
typedef struct {
    float         score; //!< Coarse score (Index of Coincidence after the plugboard climb)
    int           rotors[ENIGMA_MAX_ROTOR_COUNT]; //!< Indices into `enigma_rotors`
    int           positions[ENIGMA_MAX_ROTOR_COUNT]; //!< Initial rotor positions
    int           reflector; //!< Index into `enigma_reflectors`
    unsigned char plugs[ENIGMA_ALPHA_SIZE]; //!< Plugboard estimate, as an involution of 0..25
} EnigmaCandidate;

/**
 * @brief Per-thread scratch space for the coarse stage.
 */
typedef struct {
    unsigned char* perm; //!< perm[state * 26 + x]: rotor core output for input x in that state
    int*           next; //!< next[state]: the rotor state after one key press
    int*           states; //!< The rotor state at each message position
    int16_t*       hist; //!< hist[(u * 26 + v) * 32 + x], see enigma_all_coarse_score()
} EnigmaCoarseScratch;

ENIGMA_STATIC void   enigma_heap_sift_down(EnigmaCandidate*, int, int);
ENIGMA_STATIC void   enigma_heap_offer(EnigmaCandidate*, int*, int, const EnigmaCandidate*);
ENIGMA_STATIC int    enigma_all_rotor_tuples(int, int (*)[ENIGMA_MAX_ROTOR_COUNT]);
ENIGMA_STATIC Enigma enigma_all_build(const EnigmaCrackParams*, const EnigmaCandidate*);
ENIGMA_STATIC int    enigma_all_state(const int*, int);
ENIGMA_STATIC void
enigma_all_tables(const EnigmaCrackParams*, const EnigmaCandidate*, int, unsigned char*, int*);
ENIGMA_STATIC void enigma_all_move(const unsigned char*, unsigned char*, int, int);
ENIGMA_STATIC float
enigma_all_coarse_score(const EnigmaCrackParams*, EnigmaCoarseScratch*, int, int, unsigned char*);
ENIGMA_STATIC int   enigma_all_parse_plugs(const char*, unsigned char*);
ENIGMA_STATIC float enigma_all_select(float*, int, int);
ENIGMA_STATIC int   enigma_all_coarse(EnigmaCrackParams*, int, float, EnigmaCandidate*, int);
ENIGMA_STATIC void
enigma_all_decode(const unsigned char*, const char*, size_t, const unsigned char*, char*);
ENIGMA_STATIC float enigma_all_refine(const EnigmaCrackParams*,
                                      float (*)(const EnigmaCrackParams*, const char*),
                                      const EnigmaCandidate*,
                                      Enigma*,
                                      unsigned char*,
                                      char*,
                                      char*);
ENIGMA_STATIC int   enigma_all_score_compare(const void*, const void*);

/* Binary min-heap on EnigmaCandidate.score: the root is the weakest candidate kept. */
ENIGMA_STATIC void enigma_heap_sift_down(EnigmaCandidate* h, int n, int i) {
    for (;;) {
        int l = 2 * i + 1, r = l + 1, m = i;
        if (l < n && h[l].score < h[m].score)
            m = l;
        if (r < n && h[r].score < h[m].score)
            m = r;
        if (m == i)
            return;
        EnigmaCandidate t = h[i];
        h[i]              = h[m];
        h[m]              = t;
        i                 = m;
    }
}

ENIGMA_STATIC void
enigma_heap_offer(EnigmaCandidate* h, int* n, int capacity, const EnigmaCandidate* c) {
    if (*n < capacity) {
        int i = (*n)++;
        h[i]  = *c;
        while (i > 0 && h[(i - 1) / 2].score > h[i].score) {
            EnigmaCandidate t = h[i];
            h[i]              = h[(i - 1) / 2];
            h[(i - 1) / 2]    = t;
            i                 = (i - 1) / 2;
        }
    } else if (c->score > h[0].score) {
        h[0] = *c;
        enigma_heap_sift_down(h, *n, 0);
    }
}

/* Enumerate every ordered selection of `count` distinct rotors. */
ENIGMA_STATIC int enigma_all_rotor_tuples(int count, int (*tuples)[ENIGMA_MAX_ROTOR_COUNT]) {
    int total = 0;
    int cur[ENIGMA_MAX_ROTOR_COUNT];
    for (int a = 0; a < ENIGMA_ROTOR_COUNT; a++) {
        for (int b = 0; b < ENIGMA_ROTOR_COUNT; b++) {
            for (int c = 0; c < ENIGMA_ROTOR_COUNT; c++) {
                for (int d = 0; d < (count == 4 ? ENIGMA_ROTOR_COUNT : 1); d++) {
                    cur[0] = a;
                    cur[1] = b;
                    cur[2] = c;
                    cur[3] = d;
                    int ok = 1;
                    for (int i = 0; i < count && ok; i++) {
                        for (int j = 0; j < i; j++) {
                            if (cur[i] == cur[j]) {
                                ok = 0;
                                break;
                            }
                        }
                    }
                    if (ok) {
                        memcpy(tuples[total++], cur, sizeof(cur));
                    }
                }
            }
        }
    }
    return total;
}

/* Build an Enigma from a candidate's rotor settings (the plugboard is left as in cfg). */
ENIGMA_STATIC Enigma enigma_all_build(const EnigmaCrackParams* cfg, const EnigmaCandidate* c) {
    Enigma e = cfg->enigma;
    for (int i = 0; i < e.rotor_count; i++) {
        e.rotors[i]        = enigma_rotors[c->rotors[i]];
        e.rotor_indices[i] = c->positions[i];
    }
    e.reflector = enigma_reflectors[c->reflector];
    return e;
}

/* Rotor positions to a state index (first rotor most significant). */
ENIGMA_STATIC int enigma_all_state(const int* positions, int rotorCount) {
    int state = 0;
    for (int i = 0; i < rotorCount; i++) {
        state = state * ENIGMA_ALPHA_SIZE + positions[i];
    }
    return state;
}

/*
 * Tabulate the rotor core (rotors and reflector, no plugboard) for one rotor order and
 * reflector. There are only 26^rotors rotor states, and every start position walks through
 * them, so one table serves every start position: perm[] holds what a key press in each state
 * does to each letter (including the step that happens first) and next[] the state after it.
 */
ENIGMA_STATIC void enigma_all_tables(const EnigmaCrackParams* cfg,
                                     const EnigmaCandidate*   c,
                                     int                      stateCount,
                                     unsigned char*           perm,
                                     int*                     next) {
    EnigmaCandidate tmp = *c;
    for (int state = 0; state < stateCount; state++) {
        int rest = state;
        for (int i = cfg->enigma.rotor_count - 1; i >= 0; i--) {
            tmp.positions[i] = rest % ENIGMA_ALPHA_SIZE;
            rest /= ENIGMA_ALPHA_SIZE;
        }
        Enigma e       = enigma_all_build(cfg, &tmp);
        e.plugboard[0] = '\0';
        for (int x = 0; x < ENIGMA_ALPHA_SIZE; x++) {
            Enigma key = e;
            perm[state * ENIGMA_ALPHA_SIZE + x]
                = (unsigned char) (enigma_encode(&key, 'A' + x) - 'A');
            if (x == 0) {
                next[state] = enigma_all_state(key.rotor_indices, key.rotor_count);
            }
        }
    }
}

/* Plugboard move: make a and b partners, or split them if they already are. */
ENIGMA_STATIC void enigma_all_move(const unsigned char* s, unsigned char* t, int a, int b) {
    memcpy(t, s, ENIGMA_ALPHA_SIZE);
    if (t[a] == b) {
        t[a] = (unsigned char) a;
        t[b] = (unsigned char) b;
        return;
    }
    if (t[a] != a) {
        t[t[a]] = t[a];
        t[a]    = (unsigned char) a;
    }
    if (t[b] != b) {
        t[t[b]] = t[b];
        t[b]    = (unsigned char) b;
    }
    t[a] = (unsigned char) b;
    t[b] = (unsigned char) a;
}

/*
 * Coarse score for one start state: the Index of Coincidence reachable by hill-climbing the
 * plugboard, starting from `plugs` (updated in place).
 *
 * The plaintext is S(E_i(S(c_i))) for plugboard S and rotor core E_i. The outer S only relabels
 * letters, which does not change the Index of Coincidence, so only the inner S(c_i) matters.
 * That makes the plugboard cheap to climb: hist[u][v] counts the core's outputs at the positions
 * where the ciphertext letter is u, if u is plugged to v. The letter counts for any plugboard are
 * the sum of hist[u][S[u]] over u, and a move changes at most four of those rows, so its effect
 * on sum(f * (f - 1)) is sum(d * (2c + d)) for the change d to the counts c: a fixed amount of
 * work per move however long the message is.
 */
ENIGMA_STATIC float enigma_all_coarse_score(const EnigmaCrackParams* cfg,
                                            EnigmaCoarseScratch*     sc,
                                            int                      start,
                                            int                      maxMoves,
                                            unsigned char*           plugs) {
    const size_t n = cfg->ciphertext_length;
    int16_t      counts[ENIGMA_ALL_LANES];
    memset(counts, 0, sizeof(counts));

    int state = start;
    for (size_t i = 0; i < n; i++) {
        sc->states[i] = state;
        state         = sc->next[state];
    }

    for (size_t i = 0; i < n; i++) {
        int u = cfg->ciphertext[i] - 'A';
        counts[sc->perm[sc->states[i] * ENIGMA_ALPHA_SIZE + plugs[u]]]++;
    }

    long total = 0;
    for (int x = 0; x < ENIGMA_ALPHA_SIZE; x++) {
        total += (long) counts[x] * (counts[x] - 1);
    }

    if (maxMoves > 0) {
        const size_t rowSize = ENIGMA_ALL_LANES;
        memset(sc->hist, 0, ENIGMA_ALPHA_SIZE * ENIGMA_ALPHA_SIZE * rowSize * sizeof(int16_t));
        for (size_t i = 0; i < n; i++) {
            int                  u   = cfg->ciphertext[i] - 'A';
            const unsigned char* out = sc->perm + sc->states[i] * ENIGMA_ALPHA_SIZE;
            int16_t*             h   = sc->hist + (size_t) u * ENIGMA_ALPHA_SIZE * rowSize;
            for (int v = 0; v < ENIGMA_ALPHA_SIZE; v++) {
                h[v * rowSize + out[v]]++;
            }
        }

        for (int move = 0; move < maxMoves; move++) {
            long          bestDelta = 0;
            int           bestA     = -1;
            int           bestB     = -1;
            unsigned char t[ENIGMA_ALPHA_SIZE];

            for (int a = 0; a < ENIGMA_ALPHA_SIZE; a++) {
                for (int b = a + 1; b < ENIGMA_ALPHA_SIZE; b++) {
                    enigma_all_move(plugs, t, a, b);

                    int16_t d[ENIGMA_ALL_LANES];
                    memset(d, 0, sizeof(d));
                    const int letters[4] = { a, b, plugs[a], plugs[b] };
                    for (int k = 0; k < 4; k++) {
                        int u = letters[k];
                        if (t[u] == plugs[u] || (k >= 1 && u == letters[0])
                            || (k >= 2 && u == letters[1]) || (k == 3 && u == letters[2])) {
                            continue;
                        }
                        const int16_t* add
                            = sc->hist + ((size_t) u * ENIGMA_ALPHA_SIZE + t[u]) * rowSize;
                        const int16_t* sub
                            = sc->hist + ((size_t) u * ENIGMA_ALPHA_SIZE + plugs[u]) * rowSize;
                        for (int x = 0; x < ENIGMA_ALL_LANES; x++) {
                            d[x] = (int16_t) (d[x] + add[x] - sub[x]);
                        }
                    }

                    int32_t delta = 0;
                    for (int x = 0; x < ENIGMA_ALL_LANES; x++) {
                        delta += (int32_t) d[x] * (2 * counts[x] + d[x]);
                    }
                    if (delta > bestDelta) {
                        bestDelta = delta;
                        bestA     = a;
                        bestB     = b;
                    }
                }
            }

            if (bestA < 0) {
                break;
            }

            /* Apply the best move to the counts and the plugboard */
            enigma_all_move(plugs, t, bestA, bestB);
            for (int u = 0; u < ENIGMA_ALPHA_SIZE; u++) {
                if (t[u] != plugs[u]) {
                    const int16_t* add
                        = sc->hist + ((size_t) u * ENIGMA_ALPHA_SIZE + t[u]) * rowSize;
                    const int16_t* sub
                        = sc->hist + ((size_t) u * ENIGMA_ALPHA_SIZE + plugs[u]) * rowSize;
                    for (int x = 0; x < ENIGMA_ALL_LANES; x++) {
                        counts[x] = (int16_t) (counts[x] + add[x] - sub[x]);
                    }
                }
            }
            memcpy(plugs, t, ENIGMA_ALPHA_SIZE);
            total += bestDelta;
        }
    }

    return (float) total / (float) (n * (n - 1));
}

/*
 * Parse a plugboard string into an involution of 0..25. Fails (leaving `s` unspecified) if the
 * string has an odd length, a non-letter, a letter plugged to itself or a letter used twice:
 * the plugboard moves assume s[s[a]] == a for every a.
 */
ENIGMA_STATIC int enigma_all_parse_plugs(const char* plugboard, unsigned char* s) {
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        s[i] = (unsigned char) i;
    }
    for (size_t i = 0; plugboard[i]; i += 2) {
        if (!plugboard[i + 1]) {
            return ENIGMA_FAILURE;
        }
        int a = toupper((unsigned char) plugboard[i]) - 'A';
        int b = toupper((unsigned char) plugboard[i + 1]) - 'A';
        if (a < 0 || a >= ENIGMA_ALPHA_SIZE || b < 0 || b >= ENIGMA_ALPHA_SIZE || a == b
            || s[a] != a || s[b] != b) {
            return ENIGMA_FAILURE;
        }
        s[a] = (unsigned char) b;
        s[b] = (unsigned char) a;
    }
    return ENIGMA_SUCCESS;
}

/* Return the k-th largest value (k counted from 0) of v[0..n-1], reordering v (quickselect). */
ENIGMA_STATIC float enigma_all_select(float* v, int n, int k) {
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        float pivot = v[lo + (hi - lo) / 2];
        int   i = lo, j = hi;
        while (i <= j) {
            while (v[i] > pivot)
                i++;
            while (v[j] < pivot)
                j--;
            if (i <= j) {
                float t = v[i];
                v[i]    = v[j];
                v[j]    = t;
                i++;
                j--;
            }
        }
        if (k <= j) {
            hi = j;
        } else if (k >= i) {
            lo = i;
        } else {
            break;
        }
    }
    return v[k];
}

/*
 * Stage 1: score every (rotor order, reflector, position), estimating the plugboard for each
 * with up to `maxMoves` hill-climbing moves, and keep the best `capacity`. If `climbShare` is
 * below 1, each rotor order and reflector first scores its start positions without the climb
 * and only climbs that share of them. Returns the number of candidates kept, or -1 if a
 * buffer could not be allocated (no partial result is returned then: a thread that could not
 * allocate would otherwise skip the jobs it was handed and silently drop those settings).
 */
ENIGMA_STATIC int enigma_all_coarse(
    EnigmaCrackParams* cfg, int maxMoves, float climbShare, EnigmaCandidate* best, int capacity) {
    const int rotorCount = cfg->enigma.rotor_count;
    int       stateCount = 1;
    for (int i = 0; i < rotorCount; i++) {
        stateCount *= ENIGMA_ALPHA_SIZE;
    }

    int(*tuples)[ENIGMA_MAX_ROTOR_COUNT] = malloc(ENIGMA_ALL_TUPLE_MAX * sizeof(*tuples));
    if (!tuples) {
        return -1;
    }
    int tupleCount = enigma_all_rotor_tuples(rotorCount, tuples);
    int jobs       = tupleCount * ENIGMA_REFLECTOR_COUNT;
    int kept       = 0;
    int prefilter  = maxMoves > 0 && climbShare < 1.0f;
    int climbCount = (int) ceilf(climbShare * (float) stateCount);
    if (climbCount < 1) {
        climbCount = 1;
    }

    unsigned char initial[ENIGMA_ALPHA_SIZE];
    if (enigma_all_parse_plugs(cfg->enigma.plugboard, initial)) {
        free(tuples);
        return -1;
    }
    int failed = 0;

#ifdef _OPENMP
#pragma omp parallel
#endif
    {
        EnigmaCandidate*    heap     = malloc((size_t) capacity * sizeof(EnigmaCandidate));
        int                 heapSize = 0;
        EnigmaCoarseScratch sc;
        sc.perm       = malloc((size_t) stateCount * ENIGMA_ALPHA_SIZE);
        sc.next       = malloc((size_t) stateCount * sizeof(int));
        sc.states     = malloc(cfg->ciphertext_length * sizeof(int));
        sc.hist       = malloc((size_t) ENIGMA_ALPHA_SIZE * ENIGMA_ALPHA_SIZE * ENIGMA_ALL_LANES
                         * sizeof(int16_t));
        float* base   = prefilter ? malloc((size_t) stateCount * sizeof(float)) : NULL;
        float* sorted = prefilter ? malloc((size_t) stateCount * sizeof(float)) : NULL;
        int    ok     = heap && sc.perm && sc.next && sc.states && sc.hist
                 && (!prefilter || (base && sorted));
        if (!ok) {
#ifdef _OPENMP
#pragma omp atomic write
#endif
            failed = 1;
        }

#ifdef _OPENMP
#pragma omp for schedule(dynamic)
#endif
        for (int job = 0; job < jobs; job++) {
            if (!ok) {
                continue;
            }
            EnigmaCandidate c;
            memcpy(c.rotors, tuples[job / ENIGMA_REFLECTOR_COUNT], sizeof(c.rotors));
            c.reflector = job % ENIGMA_REFLECTOR_COUNT;
            enigma_all_tables(cfg, &c, stateCount, sc.perm, sc.next);

            /* Optional prefilter: only climb the starts with the best plain IOC */
            float threshold = -FLT_MAX;
            int   budget    = stateCount;
            if (prefilter) {
                for (int start = 0; start < stateCount; start++) {
                    memcpy(c.plugs, initial, sizeof(c.plugs));
                    base[start] = enigma_all_coarse_score(cfg, &sc, start, 0, c.plugs);
                }
                memcpy(sorted, base, (size_t) stateCount * sizeof(float));
                threshold = enigma_all_select(sorted, stateCount, climbCount - 1);
                budget    = climbCount;
            }

            for (int start = 0; start < stateCount && budget > 0; start++) {
                if (prefilter && base[start] < threshold) {
                    continue;
                }
                budget--;
                int rest = start;
                for (int i = rotorCount - 1; i >= 0; i--) {
                    c.positions[i] = rest % ENIGMA_ALPHA_SIZE;
                    rest /= ENIGMA_ALPHA_SIZE;
                }
                memcpy(c.plugs, initial, sizeof(c.plugs));
                c.score = enigma_all_coarse_score(cfg, &sc, start, maxMoves, c.plugs);
                enigma_heap_offer(heap, &heapSize, capacity, &c);
            }
        }

#ifdef _OPENMP
#pragma omp critical
#endif
        {
            for (int i = 0; i < heapSize; i++) {
                enigma_heap_offer(best, &kept, capacity, &heap[i]);
            }
        }
        free(heap);
        free(sc.perm);
        free(sc.next);
        free(sc.states);
        free(sc.hist);
        free(base);
        free(sorted);
    }

    free(tuples);
    return failed ? -1 : kept;
}

/* Apply the plugboard `s` (a permutation of 0..25) to an already-computed rotor core. */
ENIGMA_STATIC void enigma_all_decode(const unsigned char* core,
                                     const char*          ciphertext,
                                     size_t               length,
                                     const unsigned char* s,
                                     char*                out) {
    for (size_t i = 0; i < length; i++) {
        out[i] = (char) ('A' + s[core[i * ENIGMA_ALPHA_SIZE + s[ciphertext[i] - 'A']]]);
    }
    out[length] = '\0';
}

/*
 * Stage 2: refine one candidate's plugboard by hill-climbing on the n-gram score, starting from
 * the coarse stage's estimate. The rotors, reflector and positions fix a substitution for every
 * message position that does not depend on the plugboard, so it is computed once as a table;
 * each plugboard trial is then just table lookups.
 */
ENIGMA_STATIC float enigma_all_refine(const EnigmaCrackParams* cfg,
                                      float (*fine)(const EnigmaCrackParams*, const char*),
                                      const EnigmaCandidate* cand,
                                      Enigma*                result,
                                      unsigned char*         core,
                                      char*                  buf,
                                      char*                  in) {
    const size_t  n = cfg->ciphertext_length;
    Enigma        e = enigma_all_build(cfg, cand);
    unsigned char s[ENIGMA_ALPHA_SIZE];
    memcpy(s, cand->plugs, sizeof(s));

    /* core[i][x] = what the rotors and reflector do to letter x at message position i */
    e.plugboard[0] = '\0';
    for (int x = 0; x < ENIGMA_ALPHA_SIZE; x++) {
        Enigma tmp = e;
        memset(in, 'A' + x, n);
        in[n] = '\0';
        enigma_encode_string(&tmp, in, buf, (int) n);
        for (size_t i = 0; i < n; i++) {
            core[i * ENIGMA_ALPHA_SIZE + x] = (unsigned char) (buf[i] - 'A');
        }
    }

    enigma_all_decode(core, cfg->ciphertext, n, s, buf);
    float current = fine(cfg, buf);

    for (int iter = 0; iter < ENIGMA_ALL_MAX_CLIMB; iter++) {
        float         bestScore = current;
        unsigned char bestS[ENIGMA_ALPHA_SIZE];
        int           improved = 0;

        for (int x = 0; x < ENIGMA_ALPHA_SIZE; x++) {
            for (int y = x + 1; y < ENIGMA_ALPHA_SIZE; y++) {
                unsigned char t[ENIGMA_ALPHA_SIZE];
                enigma_all_move(s, t, x, y);
                enigma_all_decode(core, cfg->ciphertext, n, t, buf);
                float score = fine(cfg, buf);
                if (score > bestScore) {
                    bestScore = score;
                    memcpy(bestS, t, sizeof(bestS));
                    improved = 1;
                }
            }
        }

        if (!improved) {
            break;
        }
        memcpy(s, bestS, sizeof(s));
        current = bestScore;
    }

    *result = enigma_all_build(cfg, cand);
    int k   = 0;
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        if (s[i] > i) {
            result->plugboard[k++] = (char) ('A' + i);
            result->plugboard[k++] = (char) ('A' + s[i]);
        }
    }
    result->plugboard[k] = '\0';
    return current;
}

ENIGMA_STATIC int enigma_all_score_compare(const void* a, const void* b) {
    float x = ((const EnigmaScore*) a)->score;
    float y = ((const EnigmaScore*) b)->score;
    return (x < y) - (x > y);
}

/**
 * @brief Search rotor order, reflector, rotor positions and plugboard together.
 *
 * Searching every component jointly is infeasible (there are about 10^23 settings), so this
 * uses a two-stage search:
 *
 * 1. Coarse stage: every rotor order, reflector and initial position is scored by the Index of
 *    Coincidence reached after hill-climbing the plugboard for up to `plugMoves` moves. Index of
 *    Coincidence ignores the plugboard on the output side, so only the input side has to be
 *    estimated, and each move is evaluated in constant time from per-letter histograms (see
 *    enigma_all_coarse_score()). The rotor core is tabulated once per rotor order and reflector.
 *    Without the climb (`plugMoves` = 0) the correct setting is lost in noise once about 7 plug
 *    pairs are in use; with it, it ranks at or near the top even with 10. The best `candidates`
 *    are kept, with their plugboard estimates. This stage runs in parallel when built with
 *    OpenMP.
 * 2. Refinement stage: each surviving candidate's plugboard is refined by hill-climbing with
 *    `fineFunc` (an n-gram score), starting from the coarse estimate.
 *
 * The number of rotors searched (3 or 4) is taken from `cfg->enigma.rotor_count`. A plugboard
 * already set in `cfg->enigma` is used as the starting point. Results are appended to the score
 * list, best first, up to ENIGMA_ALL_MAX_RESULTS.
 *
 * @param cfg Pointer to the cracking configuration structure. The ciphertext must be uppercase
 * letters only.
 * @param candidates Number of coarse-stage candidates to refine.
 * @param plugMoves Plugboard hill-climbing moves per setting in the coarse stage (0 disables the
 * climb, which is much faster but only copes with a light plugboard; 13 is enough for any
 * plugboard).
 * @param climbShare Share (0 to 1] of each rotor order and reflector's start positions to climb,
 * chosen by plain Index of Coincidence. 1 climbs every setting; smaller values are faster (useful
 * for 4-rotor searches) but may drop the correct setting when the plugboard is heavy.
 * @param fineFunc Scoring function for the refinement stage (higher is better).
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_all(EnigmaCrackParams* cfg,
                                          int                candidates,
                                          int                plugMoves,
                                          float              climbShare,
                                          float (*fineFunc)(const EnigmaCrackParams*,
                                                            const char*)) {
    if (!cfg || !fineFunc || !cfg->ciphertext || candidates < 1 || plugMoves < 0
        || !(climbShare > 0.0f && climbShare <= 1.0f) || cfg->ciphertext_length < 4
        || cfg->ciphertext_length > INT16_MAX || cfg->enigma.rotor_count < 3
        || cfg->enigma.rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    for (size_t i = 0; i < cfg->ciphertext_length; i++) {
        if (cfg->ciphertext[i] < 'A' || cfg->ciphertext[i] > 'Z') {
            return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        }
    }
    unsigned char plugs[ENIGMA_ALPHA_SIZE];
    if (enigma_all_parse_plugs(cfg->enigma.plugboard, plugs)) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    EnigmaCandidate* best = malloc((size_t) candidates * sizeof(EnigmaCandidate));
    if (!best) {
        return ENIGMA_FAILURE;
    }
    int kept = enigma_all_coarse(cfg, plugMoves, climbShare, best, candidates);
    if (kept < 0) {
        free(best);
        return ENIGMA_ERROR("%s", "Joint search: out of memory");
    }

    EnigmaScore* refined = malloc((size_t) (kept ? kept : 1) * sizeof(EnigmaScore));
    if (!refined) {
        free(best);
        return ENIGMA_FAILURE;
    }

    const size_t n      = cfg->ciphertext_length;
    int          failed = 0;
#ifdef _OPENMP
#pragma omp parallel
#endif
    {
        unsigned char* core = malloc(n * ENIGMA_ALPHA_SIZE);
        char*          buf  = malloc(n + 1);
        char*          in   = malloc(n + 1);
        int            ok   = core && buf && in;
        if (!ok) {
#ifdef _OPENMP
#pragma omp atomic write
#endif
            failed = 1;
        }
#ifdef _OPENMP
#pragma omp for schedule(dynamic)
#endif
        for (int i = 0; i < kept; i++) {
            if (!ok) {
                continue;
            }
            refined[i].score
                = enigma_all_refine(cfg, fineFunc, &best[i], &refined[i].enigma, core, buf, in);
            refined[i].flags = 0;
        }
        free(core);
        free(buf);
        free(in);
    }

    char* plaintext = failed ? NULL : malloc(n + 1);
    if (!plaintext) {
        free(refined);
        free(best);
        return ENIGMA_ERROR("%s", "Joint search: out of memory");
    }

    qsort(refined, (size_t) kept, sizeof(EnigmaScore), enigma_all_score_compare);

    for (int i = 0; i < kept && i < ENIGMA_ALL_MAX_RESULTS; i++) {
        Enigma e = refined[i].enigma;
        enigma_encode_string(&e, cfg->ciphertext, plaintext, (int) n);
        enigma_score_append(cfg, &refined[i].enigma, plaintext, refined[i].score);
    }

    free(plaintext);
    free(refined);
    free(best);
    return ENIGMA_SUCCESS;
}

/**
 * @brief Checks if multiple words from the dictionary are present in the
 * plaintext.
 *
 * This function checks the plaintext against a dictionary of words and returns
 * 1 if multiple words are found, otherwise returns 0.
 *
 * The dictionary must be uppercase and sorted.
 *
 * @param cfg The EnigmaCrackParams struct containing the dictionary and its size
 * @param plaintext The plaintext to check
 *
 * @return 1 if multiple words are found, 0 if not, `ENIGMA_FAILURE` on error
 */
EMSCRIPTEN_KEEPALIVE int enigma_dict_match(const EnigmaCrackParams* cfg, const char* plaintext) {
    if (!cfg || !plaintext || !cfg->dictionary) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int    matchCount   = 0;
    size_t plaintextLen = strlen(plaintext);

    if (cfg->flags & ENIGMA_FLAG_X_SEPARATED) {
        char* tmpPlaintext = strdup(plaintext);

        // Replace 'X' with '\0'
        for (size_t i = 0; i < plaintextLen; i++) {
            if (tmpPlaintext[i] == 'X') {
                tmpPlaintext[i] = '\0';
            }
        }

        int    plaintextIdx       = 0;
        size_t plaintextEndOfWord = strlen(&tmpPlaintext[plaintextIdx]);
        while (plaintextEndOfWord < plaintextLen) {
            plaintextEndOfWord = plaintextIdx + strlen(&tmpPlaintext[plaintextIdx]);

            matchCount += enigma_dict_match_word(cfg, &tmpPlaintext[plaintextIdx]);
            if (matchCount > 1) {
                free(tmpPlaintext);
                return 1;
            }

            plaintextIdx += strlen(&tmpPlaintext[plaintextIdx]) + 1;
        }

        free(tmpPlaintext);
    } else {
        // Run through dictionary for each character in plaintext
        for (size_t i = 0; i < plaintextLen; i++) {
            EnigmaTrie* node = cfg->dictionary;
            for (size_t j = i; j < plaintextLen; j++) {
                int childIdx = plaintext[j] - 'A';
                if (!node->children[childIdx]) {
                    break;
                }
                node = node->children[childIdx];
                if (node->value == 1) {
                    matchCount++;
                    if (matchCount > 1) {
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

/**
 * @brief Finds potential indices in the ciphertext where the known plaintext
 * may exist.
 *
 * Due to the nature of the Enigma machine, a letter cannot be encoded to
 * itself. This function checks the ciphertext for potential indices where the
 * given string could potentially be in the plaintext.
 *
 * @param ciphertext The ciphertext to analyze
 * @param plaintext The known plaintext string to test against the ciphertext
 * @param indices Pointer to an array (length >= length of ciphertext) to store
 * the indices (-1-terminated)
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int
enigma_find_potential_indices(const char* ciphertext, const char* plaintext, int* indices) {
    if (!ciphertext || !plaintext || !indices) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int matchCount    = 0;
    int plaintextLen  = strlen(plaintext);
    int ciphertextLen = strlen(ciphertext);

    for (int i = 0; i < ciphertextLen - plaintextLen + 1; i++) {
        for (int j = 0; j < plaintextLen; j++) {
            if (ciphertext[i + j] == plaintext[j]) {
                break;
            }
            if (j == plaintextLen - 1) {
                indices[matchCount++] = i;
            }
        }
    }

    indices[matchCount] = -1;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Free all dictionary nodes in cfg
 * @param cfg the config to free dictionary nodes from
 * @return ENIGMA_SUCCESS
 */
EMSCRIPTEN_KEEPALIVE int enigma_free_dict(EnigmaCrackParams* cfg) {
    if (cfg->dictionary) {
        enigma_free_dictionary_node(cfg->dictionary);
    }
    return ENIGMA_SUCCESS;
}

/**
 * @brief Calculate the frequency of characters in the plaintext.
 *
 * This function calculates the frequency of each character in the plaintext
 * and returns a score based on the frequencies.
 *
 * @param plaintext The plaintext to analyze
 * @param len The length of the plaintext
 * @return The frequency score of the plaintext, or `ENIGMA_FAILURE` if the input is invalid.
 */
EMSCRIPTEN_KEEPALIVE float enigma_freq(const char* plaintext, int len) {
    if (!plaintext || len <= 0) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int freq[26] = { 0 };
    for (int i = 0; i < len; i++) {
        if (plaintext[i] >= 'A' && plaintext[i] <= 'Z') {
            freq[plaintext[i] - 'A']++;
        }
    }

    float score = 0.0f;
    for (int i = 0; i < 26; i++) {
        score += (float) freq[i] * (freq[i] - 1);
    }
    return score / (len * (len - 1));
}

/**
 * @brief Check if the letter frequencies in the plaintext match target
 * frequencies within an offset.
 *
 * This function checks if the frequency of each letter in the plaintext is
 * within the specified offset of the target frequencies. If more than ten
 * letters deviate from the target frequencies, the function returns 0 (false).
 * Otherwise, it returns 1 (true).
 *
 * @param cfg       The EnigmaCrackParams struct containing the target frequencies
 * and offset
 * @param plaintext The plaintext to analyze
 *
 * @return 1 if over half of the letter frequencies match within the offset, 0
 * if not, `ENIGMA_FAILURE` if error.
 */
EMSCRIPTEN_KEEPALIVE int enigma_letter_freq(const EnigmaCrackParams* cfg, const char* plaintext) {
    if (!cfg || !plaintext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int letters[26] = { 0 };
    int nonMatching = 0;
    for (size_t i = 0; i < cfg->ciphertext_length; i++) {
        letters[plaintext[i] - 'A']++;
    }

    for (int i = 0; i < 26; i++) {
        float freq = ((float) letters[i]) / cfg->ciphertext_length;
        if (freq < cfg->frequency_targets[i] - cfg->frequency_offset
            || freq > cfg->frequency_targets[i] + cfg->frequency_offset) {
            nonMatching++;
            if (nonMatching > 10) {
                return 0;
            }
        }
    }
    return 1;
}

/**
 * @brief Append a score to an EnigmaScoreList.
 *
 * If the scores array is full, it will be resized to double its current size.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param enigma Pointer to the Enigma structure representing the scored
 * configuration.
 * @param plaintext The plaintext corresponding to the score.
 * @param score The score to append.
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
EMSCRIPTEN_KEEPALIVE int
enigma_score_append(EnigmaCrackParams* cfg, Enigma* enigma, const char* plaintext, float score) {
    if (!cfg || !enigma || !plaintext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    if (cfg->score_list->score_count >= cfg->score_list->max_scores) {
        cfg->score_list->max_scores *= 2;
        cfg->score_list->scores
            = realloc(cfg->score_list->scores, cfg->score_list->max_scores * sizeof(EnigmaScore));
    }

    cfg->score_list->scores[cfg->score_list->score_count].enigma = *enigma;
    cfg->score_list->scores[cfg->score_list->score_count].score  = score;
    cfg->score_list->scores[cfg->score_list->score_count].flags
        = enigma_score_flags(cfg, plaintext);
    cfg->score_list->score_count++;

    return ENIGMA_SUCCESS;
}

/**
 * @brief Get the flags for a given plaintext based on the crack configuration.
 *
 * This function checks the plaintext against the criteria specified in the
 * EnigmaCrackParams and returns a bitmask of flags indicating which
 * criteria were met.
 *
 * @param cfg The EnigmaCrackParams containing the criteria and flags.
 * @param plaintext The plaintext to evaluate.
 * @return A bitmask of flags indicating which criteria were met, or `ENIGMA_FAILURE` if
 * error.
 */
EMSCRIPTEN_KEEPALIVE int enigma_score_flags(const EnigmaCrackParams* cfg, const char* plaintext) {
    if (!cfg || !plaintext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int ret    = 0;
    int subRet = 0;

    if (cfg->flags & ENIGMA_FLAG_DICTIONARY_MATCH) {
        subRet = enigma_dict_match(cfg, plaintext);
        if (subRet == 1) {
            ret |= ENIGMA_FLAG_DICTIONARY_MATCH;
        } else if (subRet == -1) {
            return -1;
        }
    }

    if (cfg->flags & ENIGMA_FLAG_FREQUENCY) {
        float freqScore;
        int   freqRet = enigma_letter_freq(cfg, plaintext);

        if (freqRet == -1) {
            return -1;
        } else if (freqRet == 1) {
            ret |= ENIGMA_FLAG_FREQUENCY;
        }
    }

    if (cfg->flags & ENIGMA_FLAG_KNOWN_PLAINTEXT) {
        if (!cfg->known_plaintext) {
            return -1;
        }

        if (strstr(plaintext, cfg->known_plaintext)) {
            ret |= ENIGMA_FLAG_KNOWN_PLAINTEXT;
        }
    }
    return ret;
}

/**
 * @brief Get the enigma field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The enigma field, or NULL if cfg is NULL.
 */
EMSCRIPTEN_KEEPALIVE const Enigma* enigma_crack_get_enigma(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return &cfg->enigma;
}

/**
 * @brief Get the score_list field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The scores field, or NULL if cfg is NULL.
 */
EMSCRIPTEN_KEEPALIVE const EnigmaScoreList*
enigma_crack_get_score_list(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->score_list;
}

/**
 * @brief Get the dictionary field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The dictionary field, or NULL if cfg is NULL.
 */
EMSCRIPTEN_KEEPALIVE EnigmaTrie* enigma_crack_get_dictionary(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->dictionary;
}

/**
 * @brief Get the ngrams field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The `ngrams` field, or NULL if cfg is NULL.
 */
EMSCRIPTEN_KEEPALIVE const float* enigma_crack_get_ngrams(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->ngrams;
}

/**
 * @brief Get the n field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The n field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_get_n(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->n;
}

/**
 * @brief Get the ngrams_length field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The ngrams_length field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE size_t enigma_crack_get_ngrams_length(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->ngrams_length;
}

/**
 * @brief Get the ciphertext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The ciphertext field, or NULL if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE const char* enigma_crack_get_ciphertext(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->ciphertext;
}

/**
 * @brief Get the ciphertext_length field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The ciphertext_length field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE size_t enigma_crack_get_ciphertext_length(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->ciphertext_length;
}

/**
 * @brief Get the flags field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The flags field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_get_flags(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->flags;
}

/**
 * @brief Get the frequency_targets field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The frequency_targets field, or NULL if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE const float* enigma_crack_get_frequency_targets(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->frequency_targets;
}

/**
 * @brief Get the min_score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The min_score field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE float enigma_crack_get_min_score(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return (float) ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->min_score;
}

/**
 * @brief Get the max_score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The max_score field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE float enigma_crack_get_max_score(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return (float) ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->max_score;
}

/**
 * @brief Get the target_score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The target_score field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE float enigma_crack_get_target_score(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return (float) ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->target_score;
}

/**
 * @brief Get the known_plaintext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The known_plaintext field, or NULL if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE const char* enigma_crack_get_known_plaintext(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->known_plaintext;
}

/**
 * @brief Get the known_plaintext_length field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The known_plaintext_length field, or ENIGMA_FAILURE if cfg is NULL
 */
EMSCRIPTEN_KEEPALIVE size_t enigma_crack_get_known_plaintext_length(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->known_plaintext_length;
}

/**
 * @brief Set the enigma field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param enigma The Enigmainstance
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_enigma(EnigmaCrackParams* cfg, Enigma* enigma) {
    if (!cfg || !enigma) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->enigma = *enigma;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the score_list field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param scoreList The EnigmaScoreList instance
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_score_list(EnigmaCrackParams* cfg,
                                                     EnigmaScoreList*   scoreList) {
    if (!cfg || !scoreList) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->score_list = scoreList;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the dictionary field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param dictionary The dictionary array
 * @return 0 on success, -1 on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_dictionary(EnigmaCrackParams* cfg,
                                                     EnigmaTrie*        dictionary) {
    if (!cfg || !dictionary) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->dictionary = dictionary;
    return 0;
}

/**
 * @brief Set the ngrams field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param ngrams The ngrams array
 * @param n The n value
 * @param length The length of the ngrams array
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int
enigma_crack_set_ngrams(EnigmaCrackParams* cfg, float* ngrams, int n, size_t length) {
    if (!cfg || !ngrams || n < 2 || n > 4) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->ngrams        = ngrams;
    cfg->n             = n;
    cfg->ngrams_length = length;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the n field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param n The n value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_n(EnigmaCrackParams* cfg, int n) {
    if (!cfg || n < 2 || n > 4) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->n = n;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the ciphertext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param ciphertext The ciphertext string
 * @param length The length of the ciphertext string
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int
enigma_crack_set_ciphertext(EnigmaCrackParams* cfg, const char* ciphertext, size_t length) {
    if (!cfg || !ciphertext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->ciphertext        = ciphertext;
    cfg->ciphertext_length = length;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the flags field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param flags The flags value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_flags(EnigmaCrackParams* cfg, int flags) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->flags = flags;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the frequency targets field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param frequencyTargets The frequency targets array
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_frequency_targets(EnigmaCrackParams* cfg,
                                                            float*             frequencyTargets) {
    if (!cfg || !frequencyTargets) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    memcpy(cfg->frequency_targets, frequencyTargets, sizeof(float) * 26);
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the minimum score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param minScore The minimum score value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_min_score(EnigmaCrackParams* cfg, float minScore) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->min_score = minScore;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the maximum score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param maxScore The maximum score value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_max_score(EnigmaCrackParams* cfg, float maxScore) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->max_score = maxScore;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the target score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param targetScore The target score value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_target_score(EnigmaCrackParams* cfg, float targetScore) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->target_score = targetScore;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Set the known plaintext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param knownPlaintext The known plaintext string
 * @param length The length of the known plaintext string
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
EMSCRIPTEN_KEEPALIVE int enigma_crack_set_known_plaintext(EnigmaCrackParams* cfg,
                                                          const char*        knownPlaintext,
                                                          size_t             length) {
    if (!cfg || !knownPlaintext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->known_plaintext        = knownPlaintext;
    cfg->known_plaintext_length = length;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Match a word in the dictionary with the given plaintext
 *
 * cfg->dictionary must be initialized and valid.
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param plaintext The plaintext string to match
 * @return 1 on success, 0 on failure
 */
ENIGMA_STATIC int enigma_dict_match_word(const EnigmaCrackParams* cfg, char* plaintext) {
    EnigmaTrie* node = cfg->dictionary;
    for (int i = 0; plaintext[i] != '\0'; i++) {
        int childIdx = plaintext[i] - 'A';
        if (node->children[childIdx] == NULL) {
            return 0;
        }
        node = node->children[childIdx];
    }

    return node->value == 1;
}

/**
 * @brief Recursively free dictiomnary nodes
 * @param node the node to free
 */
ENIGMA_STATIC void enigma_free_dictionary_node(EnigmaTrie* node) {
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        if (node->children[i]) {
            enigma_free_dictionary_node(node->children[i]);
        }
    }
    free(node);
}

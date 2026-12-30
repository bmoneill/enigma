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
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ENIGMA_STATIC int   enigma_dict_letter(char);
ENIGMA_STATIC int   enigma_crack_is_m4(const Enigma*);
ENIGMA_STATIC char* enigma_crack_begin(const EnigmaCrackParams*,
                                       float (*)(const EnigmaCrackParams*, const char*));
ENIGMA_STATIC int   enigma_crack_try(EnigmaCrackParams*,
                                     const Enigma*,
                                     char*,
                                     float (*)(const EnigmaCrackParams*, const char*));
ENIGMA_STATIC int   enigma_dict_match_word(const EnigmaCrackParams*, const char*, size_t);
ENIGMA_STATIC void  enigma_free_dictionary_node(EnigmaTrie*);

EMSCRIPTEN_KEEPALIVE EnigmaCrackParams* enigma_crack_params_new(void) {
    EnigmaCrackParams* params = calloc(1, sizeof(EnigmaCrackParams));
    if (!params) {
        ENIGMA_ERROR("%s", "Out of memory");
        return NULL;
    }
    params->score_list = calloc(1, sizeof(EnigmaScoreList));
    if (!params->score_list) {
        free(params);
        ENIGMA_ERROR("%s", "Out of memory");
        return NULL;
    }
    enigma_init_default_config(&params->enigma);
    return params;
}

EMSCRIPTEN_KEEPALIVE void enigma_crack_params_free(EnigmaCrackParams* cfg) {
    if (!cfg) {
        return;
    }
    enigma_free_dict(cfg);
    free(cfg->ngrams);
    if (cfg->score_list) {
        free(cfg->score_list->scores);
        free(cfg->score_list);
    }
    free(cfg);
}

/* Whether a machine is an M4: four rotors with a Greek wheel or a thin reflector. */
ENIGMA_STATIC int enigma_crack_is_m4(const Enigma* enigma) {
    return enigma->rotor_count == 4
           && (enigma_is_greek_rotor(enigma->rotors[3])
               || enigma_is_thin_reflector(enigma->reflector));
}

/*
 * Check the arguments every single-component cracker needs and allocate its plaintext buffer.
 * The ciphertext must be uppercase letters only, since enigma_encode_string() rejects anything
 * else.
 */
ENIGMA_STATIC char* enigma_crack_begin(const EnigmaCrackParams* cfg,
                                       float (*scoreFunc)(const EnigmaCrackParams*, const char*)) {
    if (!cfg || !scoreFunc || !cfg->score_list || !cfg->ciphertext || cfg->ciphertext_length == 0
        || cfg->ciphertext_length > INT_MAX - 1) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    for (size_t i = 0; i < cfg->ciphertext_length; i++) {
        if (cfg->ciphertext[i] < 'A' || cfg->ciphertext[i] > 'Z') {
            ENIGMA_ERROR("%s", "The ciphertext must contain only uppercase letters A-Z");
            return NULL;
        }
    }
    char* plaintext = malloc(cfg->ciphertext_length + 1);
    if (!plaintext) {
        ENIGMA_ERROR("%s", "Out of memory");
    }
    return plaintext;
}

/* Decrypt the ciphertext with one setting and append its score. */
ENIGMA_STATIC int enigma_crack_try(EnigmaCrackParams* cfg,
                                   const Enigma*      enigma,
                                   char*              plaintext,
                                   float (*scoreFunc)(const EnigmaCrackParams*, const char*)) {
    Enigma tmp    = *enigma;
    Enigma result = *enigma;
    if (enigma_encode_string(&tmp, cfg->ciphertext, plaintext, (int) cfg->ciphertext_length)) {
        return ENIGMA_FAILURE;
    }
    return enigma_score_append(cfg, &result, plaintext, scoreFunc(cfg, plaintext));
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_params_validate(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return 0;
    }
    int flags = 0;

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

    /* A configuration equal to the default one still counts as defined */
    int rotorCount = cfg->enigma.rotor_count;
    if (rotorCount < 0 || rotorCount > ENIGMA_MAX_ROTOR_COUNT) {
        rotorCount = 0;
    }

    flags |= ENIGMA_ROTORS_DEFINED;
    for (int i = 0; i < rotorCount; i++) {
        if (cfg->enigma.rotors[i] == NULL) {
            flags ^= ENIGMA_ROTORS_DEFINED;
            break;
        }
    }

    flags |= ENIGMA_ROTOR_POSITIONS_DEFINED;
    for (int i = 0; i < rotorCount; i++) {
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

EMSCRIPTEN_KEEPALIVE int enigma_crack_plugboard(EnigmaCrackParams* cfg,
                                                float (*scoreFunc)(const EnigmaCrackParams*,
                                                                   const char*)) {
    char* plaintext = enigma_crack_begin(cfg, scoreFunc);
    if (!plaintext) {
        return ENIGMA_FAILURE;
    }

    /* Normalise and check the existing plugs (upper case, valid pairs) */
    Enigma enigma = cfg->enigma;
    if (enigma_load_plugboard_config(&enigma, cfg->enigma.plugboard)) {
        free(plaintext);
        return ENIGMA_FAILURE;
    }

    size_t used          = strlen(enigma.plugboard);
    int    remaining[26] = { 0 };
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        remaining[i] = 1;
    }
    for (size_t i = 0; i < used; i++) {
        remaining[enigma.plugboard[i] - 'A'] = 0;
    }

    int ret = ENIGMA_SUCCESS;
    for (int a = 0; a < ENIGMA_ALPHA_SIZE && ret == ENIGMA_SUCCESS; a++) {
        if (!remaining[a]) {
            continue;
        }
        for (int b = a + 1; b < ENIGMA_ALPHA_SIZE && ret == ENIGMA_SUCCESS; b++) {
            if (!remaining[b]) {
                continue;
            }
            enigma.plugboard[used]     = (char) ('A' + a);
            enigma.plugboard[used + 1] = (char) ('A' + b);
            enigma.plugboard[used + 2] = '\0';
            ret                        = enigma_crack_try(cfg, &enigma, plaintext, scoreFunc);
        }
    }

    free(plaintext);
    return ret;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_reflector(EnigmaCrackParams* cfg,
                                                float (*scoreFunc)(const EnigmaCrackParams*,
                                                                   const char*)) {
    char* plaintext = enigma_crack_begin(cfg, scoreFunc);
    if (!plaintext) {
        return ENIGMA_FAILURE;
    }

    Enigma                        enigma = cfg->enigma;
    int                           m4     = enigma_crack_is_m4(&enigma);
    const EnigmaReflector* const* list   = m4 ? enigma_thin_reflectors : enigma_reflectors;
    int                           count = m4 ? ENIGMA_THIN_REFLECTOR_COUNT : ENIGMA_REFLECTOR_COUNT;
    int                           ret   = ENIGMA_SUCCESS;

    for (int i = 0; i < count && ret == ENIGMA_SUCCESS; i++) {
        enigma.reflector = list[i];
        ret              = enigma_crack_try(cfg, &enigma, plaintext, scoreFunc);
    }

    free(plaintext);
    return ret;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_rotor(EnigmaCrackParams* cfg,
                                            int                targetRotor,
                                            float (*scoreFunc)(const EnigmaCrackParams*,
                                                               const char*)) {
    if (!cfg || targetRotor < 0 || targetRotor >= cfg->enigma.rotor_count
        || cfg->enigma.rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    char* plaintext = enigma_crack_begin(cfg, scoreFunc);
    if (!plaintext) {
        return ENIGMA_FAILURE;
    }

    Enigma                    enigma = cfg->enigma;
    int                       greek  = targetRotor == 3 && enigma_crack_is_m4(&enigma);
    const EnigmaRotor* const* list   = greek ? enigma_greek_rotors : enigma_rotors;
    int                       count  = greek ? ENIGMA_GREEK_ROTOR_COUNT : ENIGMA_ROTOR_COUNT;
    int                       ret    = ENIGMA_SUCCESS;

    for (int i = 0; i < count && ret == ENIGMA_SUCCESS; i++) {
        int used = 0;
        for (int j = 0; j < enigma.rotor_count; j++) {
            used |= j != targetRotor && enigma.rotors[j] == list[i];
        }
        if (used) {
            continue;
        }
        enigma.rotors[targetRotor] = list[i];
        ret                        = enigma_crack_try(cfg, &enigma, plaintext, scoreFunc);
    }

    free(plaintext);
    return ret;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_rotors(EnigmaCrackParams* cfg,
                                             float (*scoreFunc)(const EnigmaCrackParams*,
                                                                const char*)) {
    if (!cfg || cfg->enigma.rotor_count < 3 || cfg->enigma.rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    char* plaintext = enigma_crack_begin(cfg, scoreFunc);
    if (!plaintext) {
        return ENIGMA_FAILURE;
    }

    Enigma enigma = cfg->enigma;
    int    m4     = enigma_crack_is_m4(&enigma);
    int fourth = enigma.rotor_count == 4 ? (m4 ? ENIGMA_GREEK_ROTOR_COUNT : ENIGMA_ROTOR_COUNT) : 1;
    int ret    = ENIGMA_SUCCESS;

    for (int i = 0; i < ENIGMA_ROTOR_COUNT && ret == ENIGMA_SUCCESS; i++) {
        for (int j = 0; j < ENIGMA_ROTOR_COUNT && ret == ENIGMA_SUCCESS; j++) {
            for (int k = 0; k < ENIGMA_ROTOR_COUNT && ret == ENIGMA_SUCCESS; k++) {
                if (i == j || j == k || i == k) {
                    continue;
                }
                for (int l = 0; l < fourth && ret == ENIGMA_SUCCESS; l++) {
                    if (enigma.rotor_count == 4 && !m4 && (l == i || l == j || l == k)) {
                        continue;
                    }
                    enigma.rotors[0] = enigma_rotors[i];
                    enigma.rotors[1] = enigma_rotors[j];
                    enigma.rotors[2] = enigma_rotors[k];
                    if (enigma.rotor_count == 4) {
                        enigma.rotors[3] = m4 ? enigma_greek_rotors[l] : enigma_rotors[l];
                    }
                    ret = enigma_crack_try(cfg, &enigma, plaintext, scoreFunc);
                }
            }
        }
    }

    free(plaintext);
    return ret;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_rotor_position(
    EnigmaCrackParams* cfg, int rotor, float (*scoreFunc)(const EnigmaCrackParams*, const char*)) {
    if (!cfg || rotor < 0 || rotor >= cfg->enigma.rotor_count
        || cfg->enigma.rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    char* plaintext = enigma_crack_begin(cfg, scoreFunc);
    if (!plaintext) {
        return ENIGMA_FAILURE;
    }

    Enigma enigma = cfg->enigma;
    int    ret    = ENIGMA_SUCCESS;
    for (int i = 0; i < ENIGMA_ALPHA_SIZE && ret == ENIGMA_SUCCESS; i++) {
        enigma.rotor_indices[rotor] = i;
        ret                         = enigma_crack_try(cfg, &enigma, plaintext, scoreFunc);
    }

    free(plaintext);
    return ret;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_rotor_positions(EnigmaCrackParams* cfg,
                                                      float (*scoreFunc)(const EnigmaCrackParams*,
                                                                         const char*)) {
    if (!cfg || cfg->enigma.rotor_count < 3 || cfg->enigma.rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    char* plaintext = enigma_crack_begin(cfg, scoreFunc);
    if (!plaintext) {
        return ENIGMA_FAILURE;
    }

    Enigma enigma = cfg->enigma;
    int    total  = 1;
    for (int i = 0; i < enigma.rotor_count; i++) {
        total *= ENIGMA_ALPHA_SIZE;
    }

    int ret = ENIGMA_SUCCESS;
    for (int n = 0; n < total && ret == ENIGMA_SUCCESS; n++) {
        int rest = n;
        for (int i = enigma.rotor_count - 1; i >= 0; i--) {
            enigma.rotor_indices[i] = rest % ENIGMA_ALPHA_SIZE;
            rest /= ENIGMA_ALPHA_SIZE;
        }
        ret = enigma_crack_try(cfg, &enigma, plaintext, scoreFunc);
    }

    free(plaintext);
    return ret;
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
    float score; //!< Coarse score (Index of Coincidence after the plugboard climb)
    int   rotors[ENIGMA_MAX_ROTOR_COUNT]; //!< Indices into `enigma_rotors`
    int   positions[ENIGMA_MAX_ROTOR_COUNT]; //!< Initial rotor positions
    int   reflector; //!< Index into `enigma_reflectors`, or `enigma_thin_reflectors` for an M4
    int   greek; //!< For an M4, index into `enigma_greek_rotors`; otherwise -1
    int   greek_position; //!< For an M4, the Greek wheel's position (it never moves)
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
ENIGMA_STATIC int    enigma_all_moving(const EnigmaCrackParams*);
ENIGMA_STATIC int    enigma_all_reflector_choices(const EnigmaCrackParams*);
ENIGMA_STATIC void   enigma_all_set_reflector(const EnigmaCrackParams*, EnigmaCandidate*, int);
ENIGMA_STATIC int    enigma_all_fixed(const EnigmaCrackParams*, EnigmaCandidate*);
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

/*
 * The number of rotors that move. An M4's Greek wheel never moves, so together with the thin
 * reflector it acts as one of 2 x 2 x 26 fixed reflectors: the search treats an M4 as a
 * three-rotor machine with that many reflector choices, rather than as four rotors.
 */
ENIGMA_STATIC int enigma_all_moving(const EnigmaCrackParams* cfg) {
    return enigma_crack_is_m4(&cfg->enigma) ? 3 : cfg->enigma.rotor_count;
}

/* The number of reflector choices: A, B and C, or for an M4, every thin reflector, Greek wheel
 * and Greek wheel position. */
ENIGMA_STATIC int enigma_all_reflector_choices(const EnigmaCrackParams* cfg) {
    if (enigma_crack_is_m4(&cfg->enigma)) {
        return ENIGMA_THIN_REFLECTOR_COUNT * ENIGMA_GREEK_ROTOR_COUNT * ENIGMA_ALPHA_SIZE;
    }
    return ENIGMA_REFLECTOR_COUNT;
}

/* Set a candidate's reflector (and for an M4, Greek wheel and its position) from a choice index
 * below enigma_all_reflector_choices(). */
ENIGMA_STATIC void
enigma_all_set_reflector(const EnigmaCrackParams* cfg, EnigmaCandidate* c, int choice) {
    if (enigma_crack_is_m4(&cfg->enigma)) {
        c->reflector = choice % ENIGMA_THIN_REFLECTOR_COUNT;
        choice /= ENIGMA_THIN_REFLECTOR_COUNT;
        c->greek          = choice % ENIGMA_GREEK_ROTOR_COUNT;
        c->greek_position = choice / ENIGMA_GREEK_ROTOR_COUNT;
    } else {
        c->reflector      = choice;
        c->greek          = -1;
        c->greek_position = 0;
    }
}

/*
 * Fill in the candidate's rotors, reflector and Greek wheel from cfg->enigma, as far as they are
 * built in (custom rotors and reflectors are not): -1 marks one that is not. Returns
 * ENIGMA_FAILURE if a setting named in cfg->fixed cannot be used.
 */
ENIGMA_STATIC int enigma_all_fixed(const EnigmaCrackParams* cfg, EnigmaCandidate* c) {
    const Enigma* e      = &cfg->enigma;
    int           m4     = enigma_crack_is_m4(e);
    int           moving = enigma_all_moving(cfg);
    int           ok     = 1;

    c->reflector         = -1;
    c->greek             = -1;
    for (int i = 0; i < moving; i++) {
        c->rotors[i] = -1;
        for (int r = 0; r < ENIGMA_ROTOR_COUNT; r++) {
            if (e->rotors[i] == enigma_rotors[r]) {
                c->rotors[i] = r;
            }
        }
        for (int j = 0; j < i; j++) {
            ok &= c->rotors[i] != c->rotors[j];
        }
        ok &= c->rotors[i] >= 0;
    }
    if (m4) {
        for (int r = 0; r < ENIGMA_GREEK_ROTOR_COUNT; r++) {
            if (e->rotors[3] == enigma_greek_rotors[r]) {
                c->greek = r;
            }
        }
        ok &= c->greek >= 0;
    }
    if ((cfg->fixed & ENIGMA_ROTORS_DEFINED) && !ok) {
        return ENIGMA_ERROR("%s", "Fixed rotors must be different built-in rotors");
    }

    int                           count = m4 ? ENIGMA_THIN_REFLECTOR_COUNT : ENIGMA_REFLECTOR_COUNT;
    const EnigmaReflector* const* list  = m4 ? enigma_thin_reflectors : enigma_reflectors;
    for (int r = 0; r < count; r++) {
        if (e->reflector == list[r]) {
            c->reflector = r;
        }
    }
    if ((cfg->fixed & ENIGMA_REFLECTOR_DEFINED) && c->reflector < 0) {
        return ENIGMA_ERROR("%s",
                            "The fixed reflector must be a built-in one that fits the machine");
    }
    return ENIGMA_SUCCESS;
}

/* Build an Enigma from a candidate's rotor settings (the plugboard is left as in cfg). */
ENIGMA_STATIC Enigma enigma_all_build(const EnigmaCrackParams* cfg, const EnigmaCandidate* c) {
    Enigma e      = cfg->enigma;
    int    moving = c->greek >= 0 ? 3 : e.rotor_count;
    for (int i = 0; i < moving; i++) {
        e.rotors[i]        = enigma_rotors[c->rotors[i]];
        e.rotor_indices[i] = c->positions[i];
    }
    if (c->greek >= 0) {
        e.rotors[3]        = enigma_greek_rotors[c->greek];
        e.rotor_indices[3] = c->greek_position;
        e.reflector        = enigma_thin_reflectors[c->reflector];
    } else {
        e.reflector = enigma_reflectors[c->reflector];
    }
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
    EnigmaCandidate tmp    = *c;
    const int       moving = enigma_all_moving(cfg);
    for (int state = 0; state < stateCount; state++) {
        int rest = state;
        for (int i = moving - 1; i >= 0; i--) {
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
                next[state] = enigma_all_state(key.rotor_indices, moving);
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
    const int rotorCount = enigma_all_moving(cfg);
    const int choices    = enigma_all_reflector_choices(cfg);
    int       stateCount = 1;
    for (int i = 0; i < rotorCount; i++) {
        stateCount *= ENIGMA_ALPHA_SIZE;
    }

    int(*tuples)[ENIGMA_MAX_ROTOR_COUNT] = malloc(ENIGMA_ALL_TUPLE_MAX * sizeof(*tuples));
    if (!tuples) {
        return -1;
    }
    EnigmaCandidate fixed;
    if (enigma_all_fixed(cfg, &fixed)) {
        free(tuples);
        return -1;
    }
    int tupleCount;
    if (cfg->fixed & ENIGMA_ROTORS_DEFINED) {
        memcpy(tuples[0], fixed.rotors, sizeof(tuples[0]));
        tupleCount = 1;
    } else {
        tupleCount = enigma_all_rotor_tuples(rotorCount, tuples);
    }

    /* The reflector choices to search: all of them, or those that keep the fixed settings */
    int validChoices[ENIGMA_THIN_REFLECTOR_COUNT * ENIGMA_GREEK_ROTOR_COUNT * ENIGMA_ALPHA_SIZE];
    int validCount = 0;
    for (int choice = 0; choice < choices; choice++) {
        EnigmaCandidate c;
        enigma_all_set_reflector(cfg, &c, choice);
        if ((cfg->fixed & ENIGMA_REFLECTOR_DEFINED) && c.reflector != fixed.reflector) {
            continue;
        }
        if ((cfg->fixed & ENIGMA_ROTORS_DEFINED) && c.greek != fixed.greek) {
            continue;
        }
        validChoices[validCount++] = choice;
    }

    int jobs       = tupleCount * validCount;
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
            memcpy(c.rotors, tuples[job / validCount], sizeof(c.rotors));
            enigma_all_set_reflector(cfg, &c, validChoices[job % validCount]);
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
        if (enigma_encode_string(&tmp, in, buf, (int) n)) {
            return -FLT_MAX;
        }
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

EMSCRIPTEN_KEEPALIVE int enigma_crack_all(EnigmaCrackParams* cfg,
                                          int                candidates,
                                          int                plugMoves,
                                          float              climbShare,
                                          float (*fineFunc)(const EnigmaCrackParams*,
                                                            const char*)) {
    if (!cfg || !fineFunc || !cfg->ciphertext || !cfg->score_list || candidates < 1 || plugMoves < 0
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
        return ENIGMA_ERROR("%s", "Joint search failed");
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

    int ret = ENIGMA_SUCCESS;
    for (int i = 0; i < kept && i < ENIGMA_ALL_MAX_RESULTS && ret == ENIGMA_SUCCESS; i++) {
        Enigma e = refined[i].enigma;
        ret      = enigma_encode_string(&e, cfg->ciphertext, plaintext, (int) n);
        if (ret == ENIGMA_SUCCESS) {
            ret = enigma_score_append(cfg, &refined[i].enigma, plaintext, refined[i].score);
        }
    }

    free(plaintext);
    free(refined);
    free(best);
    return ret;
}

EMSCRIPTEN_KEEPALIVE int enigma_dict_match(const EnigmaCrackParams* cfg, const char* plaintext) {
    if (!cfg || !plaintext || !cfg->dictionary) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int    matchCount   = 0;
    size_t plaintextLen = strlen(plaintext);

    if (cfg->flags & ENIGMA_FLAG_X_SEPARATED) {
        size_t start = 0;
        while (start < plaintextLen) {
            size_t end = start;
            while (end < plaintextLen && enigma_dict_letter(plaintext[end]) >= 0
                   && enigma_dict_letter(plaintext[end]) != 'X' - 'A') {
                end++;
            }
            if (end > start && enigma_dict_match_word(cfg, plaintext + start, end - start)) {
                if (++matchCount > 1) {
                    return 1;
                }
            }
            start = end + 1;
        }
    } else {
        size_t i = 0;
        while (i < plaintextLen) {
            EnigmaTrie* node    = cfg->dictionary;
            size_t      longest = 0;
            for (size_t j = i; j < plaintextLen; j++) {
                int childIdx = enigma_dict_letter(plaintext[j]);
                if (childIdx < 0 || !node->children[childIdx]) {
                    break;
                }
                node = node->children[childIdx];
                if (node->value == 1) {
                    longest = j - i + 1;
                }
            }
            if (longest > 0) {
                if (++matchCount > 1) {
                    return 1;
                }
                i += longest;
            } else {
                i++;
            }
        }
    }
    return 0;
}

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

EMSCRIPTEN_KEEPALIVE int enigma_free_dict(EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    if (cfg->dictionary) {
        enigma_free_dictionary_node(cfg->dictionary);
        cfg->dictionary = NULL;
    }
    cfg->flags &= ~ENIGMA_FLAG_DICTIONARY_MATCH;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE float enigma_freq(const char* plaintext, int len) {
    if (!plaintext || len <= 0) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int freq[26] = { 0 };
    int letters  = 0;
    for (int i = 0; i < len; i++) {
        if (plaintext[i] >= 'A' && plaintext[i] <= 'Z') {
            freq[plaintext[i] - 'A']++;
            letters++;
        }
    }
    if (letters < 2) {
        return 0.0f;
    }

    float score = 0.0f;
    for (int i = 0; i < 26; i++) {
        score += (float) freq[i] * (freq[i] - 1);
    }
    return score / ((float) letters * (float) (letters - 1));
}

EMSCRIPTEN_KEEPALIVE int enigma_letter_freq(const EnigmaCrackParams* cfg, const char* plaintext) {
    if (!cfg || !plaintext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int    letters[26] = { 0 };
    int    nonMatching = 0;
    size_t total       = 0;
    for (size_t i = 0; i < cfg->ciphertext_length && plaintext[i]; i++) {
        if (plaintext[i] >= 'A' && plaintext[i] <= 'Z') {
            letters[plaintext[i] - 'A']++;
            total++;
        }
    }
    if (total == 0) {
        return 0;
    }

    for (int i = 0; i < 26; i++) {
        float freq = ((float) letters[i]) / (float) total;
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

EMSCRIPTEN_KEEPALIVE int
enigma_score_append(EnigmaCrackParams* cfg, Enigma* enigma, const char* plaintext, float score) {
    if (!cfg || !enigma || !plaintext || !cfg->score_list) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    EnigmaScoreList* list = cfg->score_list;
    if (list->score_count < 0 || list->max_scores < 0 || (list->max_scores > 0 && !list->scores)) {
        return ENIGMA_ERROR("%s", "Invalid score list");
    }
    if (list->score_count >= list->max_scores) {
        if (list->max_scores > INT_MAX / 2) {
            return ENIGMA_ERROR("%s", "Score list is full");
        }
        int          capacity = list->max_scores < 16 ? 16 : list->max_scores * 2;
        EnigmaScore* scores   = realloc(list->scores, (size_t) capacity * sizeof(EnigmaScore));
        if (!scores) {
            return ENIGMA_ERROR("%s", "Out of memory");
        }
        list->scores     = scores;
        list->max_scores = capacity;
    }

    int flags                              = enigma_score_flags(cfg, plaintext);
    list->scores[list->score_count].enigma = *enigma;
    list->scores[list->score_count].score  = score;
    list->scores[list->score_count].flags  = flags < 0 ? 0 : flags;
    list->score_count++;

    return ENIGMA_SUCCESS;
}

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

EMSCRIPTEN_KEEPALIVE const Enigma* enigma_crack_get_enigma(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return &cfg->enigma;
}

EMSCRIPTEN_KEEPALIVE const EnigmaScoreList*
enigma_crack_get_score_list(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->score_list;
}

EMSCRIPTEN_KEEPALIVE EnigmaTrie* enigma_crack_get_dictionary(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->dictionary;
}

EMSCRIPTEN_KEEPALIVE const float* enigma_crack_get_ngrams(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->ngrams;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_get_n(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->n;
}

EMSCRIPTEN_KEEPALIVE size_t enigma_crack_get_ngrams_length(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->ngrams_length;
}

EMSCRIPTEN_KEEPALIVE const char* enigma_crack_get_ciphertext(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->ciphertext;
}

EMSCRIPTEN_KEEPALIVE size_t enigma_crack_get_ciphertext_length(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->ciphertext_length;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_get_flags(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->flags;
}

EMSCRIPTEN_KEEPALIVE const float* enigma_crack_get_frequency_targets(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->frequency_targets;
}

EMSCRIPTEN_KEEPALIVE float enigma_crack_get_min_score(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return (float) ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->min_score;
}

EMSCRIPTEN_KEEPALIVE float enigma_crack_get_max_score(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return (float) ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->max_score;
}

EMSCRIPTEN_KEEPALIVE const char* enigma_crack_get_known_plaintext(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return cfg->known_plaintext;
}

EMSCRIPTEN_KEEPALIVE size_t enigma_crack_get_known_plaintext_length(const EnigmaCrackParams* cfg) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return cfg->known_plaintext_length;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_enigma(EnigmaCrackParams* cfg, Enigma* enigma) {
    if (!cfg || !enigma) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->enigma = *enigma;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_score_list(EnigmaCrackParams* cfg,
                                                     EnigmaScoreList*   scoreList) {
    if (!cfg || !scoreList) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->score_list = scoreList;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_dictionary(EnigmaCrackParams* cfg,
                                                     EnigmaTrie*        dictionary) {
    if (!cfg || !dictionary) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->dictionary = dictionary;
    return 0;
}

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

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_n(EnigmaCrackParams* cfg, int n) {
    if (!cfg || n < 2 || n > 4) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->n = n;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int
enigma_crack_set_ciphertext(EnigmaCrackParams* cfg, const char* ciphertext, size_t length) {
    if (!cfg || !ciphertext) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->ciphertext        = ciphertext;
    cfg->ciphertext_length = length;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_flags(EnigmaCrackParams* cfg, int flags) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->flags = flags;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_frequency_targets(EnigmaCrackParams* cfg,
                                                            float*             frequencyTargets) {
    if (!cfg || !frequencyTargets) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    memcpy(cfg->frequency_targets, frequencyTargets, sizeof(float) * 26);
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_min_score(EnigmaCrackParams* cfg, float minScore) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->min_score = minScore;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_crack_set_max_score(EnigmaCrackParams* cfg, float maxScore) {
    if (!cfg) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    cfg->max_score = maxScore;
    return ENIGMA_SUCCESS;
}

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

/* A plaintext character's index in the dictionary trie (A-Z in either case), or -1. */
ENIGMA_STATIC int enigma_dict_letter(char c) {
    int idx = toupper((unsigned char) c) - 'A';
    return idx >= 0 && idx < ENIGMA_ALPHA_SIZE ? idx : -1;
}

/**
 * @brief Check whether a word is in the dictionary.
 *
 * cfg->dictionary must be initialized and valid.
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param word The word to look up (need not be NUL-terminated)
 * @param length The length of the word
 * @return 1 if it is a dictionary word, 0 if not (including when it has a non-letter)
 */
ENIGMA_STATIC int
enigma_dict_match_word(const EnigmaCrackParams* cfg, const char* word, size_t length) {
    EnigmaTrie* node = cfg->dictionary;
    for (size_t i = 0; i < length; i++) {
        int childIdx = enigma_dict_letter(word[i]);
        if (childIdx < 0 || node->children[childIdx] == NULL) {
            return 0;
        }
        node = node->children[childIdx];
    }

    return node->value == 1;
}

/**
 * @brief Recursively free dictionary nodes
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

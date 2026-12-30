/**
 * @file enigma/reflector.c
 *
 * This file contains functions for reflector manipulation and getters/setters for WASM.
 */
#include "reflector.h"

#include "common.h"
#include "io.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

// clang-format off

/**
 * @brief UKW-A reflector
 *
 * Alphabet: "EJMZALYXVBWFCRQUONTSPIKHGD"
 */
const EnigmaReflector enigma_UKW_A = {
    .name    = "A",
    .indices = { 4,  9,  12, 25, 0,  11, 24, 23, 21, 1,  22, 5, 2,
                 17, 16, 20, 14, 13, 19, 18, 15, 8,  10, 7,  6, 3 },
};

/**
 * @brief UKW-B reflector
 *
 * Alphabet: "YRUHQSLDPXNGOKMIEBFZCWVJAT"
 */
const EnigmaReflector enigma_UKW_B = {
    .name    = "B",
    .indices = { 24, 17, 20, 7, 16, 18, 11, 3, 15, 23, 13, 6, 14,
                 10, 12, 8,  4, 1,  5,  25, 2, 22, 21, 9,  0, 19 },
};

/**
 * @brief UKW-C reflector
 *
 * Alphabet: "FVPJIAOYEDRZXWGCTKUQSBNMHL"
 */
const EnigmaReflector enigma_UKW_C = {
    .name    = "C",
    .indices = { 5,  21, 15, 9,  8,  0,  14, 24, 4, 3,  17, 25, 23,
                 22, 6,  2,  19, 10, 20, 16, 18, 1, 13, 12, 7,  11 },
};

/**
 * @brief Array of available reflectors.
 */
const EnigmaReflector* const enigma_reflectors[ENIGMA_REFLECTOR_COUNT] = {
    &enigma_UKW_A,
    &enigma_UKW_B,
    &enigma_UKW_C,
};

/**
 * @brief M4 thin reflector B (UKW-B dünn). Used with Beta at A, it acts as UKW-B.
 *
 * Alphabet: "ENKQAUYWJICOPBLMDXZVFTHRGS"
 */
const EnigmaReflector enigma_UKW_B_thin = {
    .name    = "B-thin",
    .indices = { 4,  13, 10, 16, 0, 20, 24, 22, 9,  8,  2, 14, 15,
                 1,  11, 12, 3, 23, 25, 21, 5, 19, 7, 17, 6, 18 },
};

/**
 * @brief M4 thin reflector C (UKW-C dünn). Used with Gamma at A, it acts as UKW-C.
 *
 * Alphabet: "RDOBJNTKVEHMLFCWZAXGYIPSUQ"
 */
const EnigmaReflector enigma_UKW_C_thin = {
    .name    = "C-thin",
    .indices = { 17, 3,  14, 1,  9, 13, 19, 10, 21, 4,  7, 12, 11,
                 5,  2,  22, 25, 0, 23, 6, 24, 8,  15, 18, 20, 16 },
};

/**
 * @brief The M4's thin reflectors, which need a Greek wheel.
 */
const EnigmaReflector* const enigma_thin_reflectors[ENIGMA_THIN_REFLECTOR_COUNT] = {
    &enigma_UKW_B_thin,
    &enigma_UKW_C_thin,
};

// clang-format on

EMSCRIPTEN_KEEPALIVE int enigma_reflector_generate_indices(EnigmaReflector* reflector,
                                                           const char*      alphabet) {
    if (!reflector || !alphabet || strlen(alphabet) != ENIGMA_ALPHA_SIZE) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int indices[ENIGMA_ALPHA_SIZE];
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        indices[i] = toupper((unsigned char) alphabet[i]) - 'A';
        if (indices[i] < 0 || indices[i] >= ENIGMA_ALPHA_SIZE || indices[i] == i) {
            return ENIGMA_ERROR("Reflector alphabet must pair up the letters: %s", alphabet);
        }
    }
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        if (indices[indices[i]] != i) {
            return ENIGMA_ERROR("Reflector alphabet must pair up the letters: %s", alphabet);
        }
    }

    memcpy(reflector->indices, indices, sizeof(indices));
    return ENIGMA_SUCCESS;
}
EMSCRIPTEN_KEEPALIVE const char* enigma_reflector_get_name(const EnigmaReflector* reflector) {
    if (!reflector) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return reflector->name;
}

EMSCRIPTEN_KEEPALIVE const int* enigma_reflector_get_indices(const EnigmaReflector* reflector) {
    if (!reflector) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return reflector->indices;
}

EMSCRIPTEN_KEEPALIVE int enigma_reflector_set_name(EnigmaReflector* reflector, const char* name) {
    if (!reflector || !name) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    reflector->name = strdup(name);
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_reflector_set_indices(EnigmaReflector* reflector,
                                                      const int*       indices) {
    if (!reflector || !indices) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    memcpy(reflector->indices, indices, sizeof(int) * 26);
    return ENIGMA_SUCCESS;
}

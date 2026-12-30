/**
 * @file enigma/rotor.c
 *
 * This file contains functions for rotor manipulation and getters/setters for WASM.
 */
#include "rotor.h"

#include "common.h"
#include "io.h"

#include <ctype.h>
#include <string.h>

// clang-format off

/**
 * @brief Wehrmacht/Kriegsmarine rotor I
 *
 * Alphabet: "EKMFLGDQVZNTOWYHXUSPAIBRCJ"
 * Notches: "Q"
 */
const EnigmaRotor enigma_rotor_I = {
    .name          = "I",
    .fwd_indices   = { 4,  10, 12, 5,  11, 6,  3,  16, 21, 25, 13, 19, 14,
                       22, 24, 7,  23, 20, 18, 15, 0,  8,  1,  17, 2,  9 },
    .rev_indices   = { 20, 22, 24, 6, 0,  3,  5,  15, 21, 25, 1,  4,  2,
                       10, 12, 19, 7, 23, 18, 11, 17, 8,  13, 16, 14, 9 },
    .notches       = { 16 },
    .notches_count = 1,
};

/**
 * @brief Wehrmacht/Kriegsmarine rotor II
 *
 * Alphabet: "AJDKSIRUXBLHWTMCQGZNPYFVOE"
 * Notches: "E"
 */
const EnigmaRotor enigma_rotor_II = {
    .name          = "II",
    .fwd_indices   = { 0,  9,  3, 10, 18, 8,  17, 20, 23, 1, 11, 7,  22,
                       19, 12, 2, 16, 6,  25, 13, 15, 24, 5, 21, 14, 4 },
    .rev_indices   = { 0,  9,  15, 2,  25, 22, 17, 11, 5,  1,  3, 10, 14,
                       19, 24, 20, 16, 6,  4,  13, 7,  23, 12, 8, 21, 18 },
    .notches       = { 4 },
    .notches_count = 1,
};

/**
 * @brief Wehrmacht/Kriegsmarine rotor III
 *
 * Alphabet: "BDFHJLCPRTXVZNYEIWGAKMUSQO"
 * Notches: "V"
 */
const EnigmaRotor enigma_rotor_III = {
    .name          = "III",
    .fwd_indices   = { 1,  3,  5, 7, 9,  11, 2, 15, 17, 19, 23, 21, 25,
                       13, 24, 4, 8, 22, 6,  0, 10, 12, 20, 18, 16, 14 },
    .rev_indices   = { 19, 0,  6, 1,  15, 2,  18, 3,  16, 4,  20, 5,  21,
                       13, 25, 7, 24, 8,  23, 9,  22, 11, 17, 10, 14, 12 },
    .notches       = { 21 },
    .notches_count = 1,
};

/**
 * @brief Wehrmacht/Kriegsmarine rotor IV
 *
 * Alphabet: "ESOVPZJAYQUIRHXLNFTGKDCMWB"
 * Notches: "J"
 */
const EnigmaRotor enigma_rotor_IV = {
    .name          = "IV",
    .fwd_indices   = { 4, 18, 14, 21, 15, 25, 9, 0,  24, 16, 20, 8,  17,
                       7, 23, 11, 13, 5,  19, 6, 10, 3,  2,  12, 22, 1 },
    .rev_indices   = { 7,  25, 22, 21, 0,  17, 19, 13, 11, 6,  20, 15, 23,
                       16, 2,  4,  9,  12, 1,  18, 10, 3,  24, 14, 8,  5 },
    .notches       = { 9 },
    .notches_count = 1,
};

/**
 * @brief Wehrmacht/Kriegsmarine rotor V
 *
 * Alphabet: "VZBRGITYUPSDNHLXAWMJQOFECK"
 * Notches: "Z"
 */
const EnigmaRotor enigma_rotor_V = {
    .name          = "V",
    .fwd_indices   = { 21, 25, 1,  17, 6,  8,  19, 24, 20, 15, 18, 3, 13,
                       7,  11, 23, 0,  22, 12, 9,  16, 14, 5,  4,  2, 10 },
    .rev_indices   = { 16, 2,  24, 11, 23, 22, 4, 13, 5, 19, 25, 14, 18,
                       12, 21, 9,  20, 3,  10, 6, 8,  0, 17, 15, 7,  1 },
    .notches       = { 25 },
    .notches_count = 1,
};

/**
 * @brief Kriegsmarine rotor VI
 *
 * Alphabet = "JPGVOUMFYQBENHZRDKASXLICTW"
 * Notches: "ZM"
 */
const EnigmaRotor enigma_rotor_VI = {
    .name          = "VI",
    .fwd_indices   = { 9, 15, 6,  21, 14, 20, 12, 5,  24, 16, 1, 4,  13,
                       7, 25, 17, 3,  10, 0,  18, 23, 11, 8,  2, 19, 22 },
    .rev_indices   = { 18, 10, 23, 16, 11, 7,  2,  13, 22, 0,  17, 21, 6,
                       12, 4,  1,  9,  15, 19, 24, 5,  3,  25, 20, 8,  14 },
    .notches       = { 25, 12 },
    .notches_count = 2,
};

/**
 * @brief Kriegsmarine rotor VII
 *
 * Alphabet: "NZJHGRCXMYSWBOUFAIVLPEKQDT"
 * Notches: "ZM"
 */
const EnigmaRotor enigma_rotor_VII = {
    .name          = "VII",
    .fwd_indices   = { 13, 25, 9, 7, 6, 17, 2,  23, 12, 24, 18, 22, 1,
                       14, 20, 5, 0, 8, 21, 11, 15, 4,  10, 16, 3,  19 },
    .rev_indices   = { 16, 12, 6,  24, 21, 15, 4,  3,  17, 2,  22, 19, 8,
                       0,  13, 20, 23, 5,  10, 25, 14, 18, 11, 7,  9,  1 },
    .notches       = { 25, 12 },
    .notches_count = 2,
};

/**
 * @brief Kriegsmarine rotor VIII
 *
 * Alphabet: "FKQHTLXOCBJSPDZRAMEWNIUYGV"
 * Notches: "ZM"
 */
const EnigmaRotor enigma_rotor_VIII = {
    .name          = "VIII",
    .fwd_indices   = { 5, 10, 16, 7, 19, 11, 23, 14, 2, 1,  9,  18, 15,
                       3, 25, 17, 0, 12, 4,  22, 13, 8, 20, 24, 6,  21 },
    .rev_indices   = { 16, 9, 8,  13, 18, 0,  24, 3,  21, 10, 1, 5,  17,
                       20, 7, 12, 2,  15, 11, 4,  22, 25, 19, 6, 23, 14 },
    .notches       = { 25, 12 },
    .notches_count = 2,
};

/**
 * @brief Kriegsmarine M4 Greek wheel Beta (Zusatzwalze)
 *
 * Alphabet: "LEYJVCNIXWPBQMDRTAKZGFUHOS"
 * Notches: none (it never moves)
 */
const EnigmaRotor enigma_rotor_Beta = {
    .name          = "Beta",
    .fwd_indices   = { 11, 4,  24, 9,  21, 2,  13, 8,  23, 22, 15, 1,  16,
                       12, 3,  17, 19, 0,  10, 25, 6,  5,  20, 7,  14, 18 },
    .rev_indices   = { 17, 11, 5,  14, 1,  21, 20, 23, 7,  3,  18, 0,  13,
                       6,  24, 10, 12, 15, 25, 16, 22, 4,  9,  8,  2,  19 },
    .notches       = { 0 },
    .notches_count = 0,
};

/**
 * @brief Kriegsmarine M4 Greek wheel Gamma (Zusatzwalze)
 *
 * Alphabet: "FSOKANUERHMBTIYCWLQPZXVGJD"
 * Notches: none (it never moves)
 */
const EnigmaRotor enigma_rotor_Gamma = {
    .name          = "Gamma",
    .fwd_indices   = { 5,  18, 14, 10, 0,  13, 20, 4,  17, 7,  12, 1,  19,
                       8,  24, 2,  22, 11, 16, 15, 25, 23, 21, 6,  9,  3 },
    .rev_indices   = { 4,  11, 15, 25, 7,  0,  23, 9,  13, 24, 3,  17, 10,
                       5,  2,  19, 18, 8,  1,  12, 6,  22, 16, 21, 14, 20 },
    .notches       = { 0 },
    .notches_count = 0,
};

// clang-format on

/**
 * @brief The M4's Greek wheels, which only fit the left-most slot of a four-rotor machine.
 */
const EnigmaRotor* const enigma_greek_rotors[ENIGMA_GREEK_ROTOR_COUNT]
    = { &enigma_rotor_Beta, &enigma_rotor_Gamma };

/**
 * @brief Array of all available Enigma rotors.
 */
const EnigmaRotor* const enigma_rotors[ENIGMA_ROTOR_COUNT]
    = { &enigma_rotor_I, &enigma_rotor_II, &enigma_rotor_III, &enigma_rotor_IV,
        &enigma_rotor_V, &enigma_rotor_VI, &enigma_rotor_VII, &enigma_rotor_VIII };

EMSCRIPTEN_KEEPALIVE int enigma_rotor_generate_indices(EnigmaRotor* rotor, const char* alphabet) {
    if (!rotor || !alphabet || strlen(alphabet) != ENIGMA_ALPHA_SIZE) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    int fwd[ENIGMA_ALPHA_SIZE];
    int rev[ENIGMA_ALPHA_SIZE];
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        rev[i] = -1;
    }
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        int c = toupper((unsigned char) alphabet[i]) - 'A';
        if (c < 0 || c >= ENIGMA_ALPHA_SIZE || rev[c] >= 0) {
            return ENIGMA_ERROR("Rotor alphabet must use each letter once: %s", alphabet);
        }
        fwd[i] = c;
        rev[c] = i;
    }

    memcpy(rotor->fwd_indices, fwd, sizeof(fwd));
    memcpy(rotor->rev_indices, rev, sizeof(rev));
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE const char* enigma_rotor_get_name(const EnigmaRotor* rotor) {
    if (!rotor) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return rotor->name;
}

EMSCRIPTEN_KEEPALIVE const int* enigma_rotor_get_fwd_indices(const EnigmaRotor* rotor) {
    if (!rotor) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return rotor->fwd_indices;
}

EMSCRIPTEN_KEEPALIVE const int* enigma_rotor_get_rev_indices(const EnigmaRotor* rotor) {
    if (!rotor) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return rotor->rev_indices;
}

EMSCRIPTEN_KEEPALIVE const int* enigma_rotor_get_notches(const EnigmaRotor* rotor) {
    if (!rotor) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return rotor->notches;
}

EMSCRIPTEN_KEEPALIVE int enigma_rotor_get_notches_count(const EnigmaRotor* rotor) {
    if (!rotor) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    return rotor->notches_count;
}

EMSCRIPTEN_KEEPALIVE int enigma_rotor_set_name(EnigmaRotor* rotor, const char* name) {
    if (!rotor || !name) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    rotor->name = strdup(name);
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_rotor_set_fwd_indices(EnigmaRotor* rotor, const int* indices) {
    if (!rotor || !indices) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    memcpy(rotor->fwd_indices, indices, sizeof(int) * 26);
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_rotor_set_rev_indices(EnigmaRotor* rotor, const int* indices) {
    if (!rotor || !indices) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    memcpy(rotor->rev_indices, indices, sizeof(int) * 26);
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int
enigma_rotor_set_notches(EnigmaRotor* rotor, const int* notches, int count) {
    if (!rotor || !notches || count < 0 || count > 2) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    memcpy(rotor->notches, notches, sizeof(int) * count);
    rotor->notches_count = count;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_rotor_set_notches_count(EnigmaRotor* rotor, int count) {
    if (!rotor || count < 0 || count > 2) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    rotor->notches_count = count;
    return ENIGMA_SUCCESS;
}

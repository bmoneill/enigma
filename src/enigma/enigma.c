/**
 * @file enigma/enigma.c
 *
 * This file implements the core functionality of the Enigma machine,
 * including encoding characters and strings, initializing rotors,
 * and setting up default and random configurations.
 */
#include "enigma.h"

#include "common.h"
#include "io.h"
#include "rotor.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ALPHA2IDX(c) ((c) - 'A')

ENIGMA_STATIC ENIGMA_ALWAYS_INLINE void enigma_rotate(int*);
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE void enigma_rotate_rotors(Enigma*);
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE int  enigma_rotor_pass_forward(const EnigmaRotor*, int, int);
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE int  enigma_rotor_pass_reverse(const EnigmaRotor*, int, int);
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE char enigma_substitute(const char*, char);

EMSCRIPTEN_KEEPALIVE char               enigma_encode(Enigma* enigma, int c) {
    if (!enigma || c < 'A' || c > 'Z') {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    ENIGMA_STATIC const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    c -= 'A';

    enigma_rotate_rotors(enigma);

    // Plugboard
    c = enigma_substitute(enigma->plugboard, c + 'A') - 'A';

    // How far each rotor's wiring is turned: its position less its ring setting
    int offsets[ENIGMA_MAX_ROTOR_COUNT];
    for (int i = 0; i < enigma->rotor_count; i++) {
        offsets[i] = enigma->rotor_indices[i] - enigma->ring_settings[i];
        if (offsets[i] < 0) {
            offsets[i] += ENIGMA_ALPHA_SIZE;
        }
    }

    // Rotors
    for (int i = 0; i < enigma->rotor_count; i++) {
        c = enigma_rotor_pass_forward(enigma->rotors[i], offsets[i], c);
    }

    // Reflector
    c = enigma->reflector->indices[c];

    // Rotors in reverse
    for (int i = enigma->rotor_count - 1; i >= 0; i--) {
        c = enigma_rotor_pass_reverse(enigma->rotors[i], offsets[i], c);
    }

    // Plugboard again
    c = enigma_substitute(enigma->plugboard, alphabet[c]);

    return c;
}

EMSCRIPTEN_KEEPALIVE int
enigma_encode_string(Enigma* enigma, const char* input, char* output, int length) {
    if (!enigma || !input || !output || length < 0) {
        return ENIGMA_FAILURE;
    }

    for (int i = 0; i < length; i++) {
        if (input[i] < 'A' || input[i] > 'Z') {
            return ENIGMA_ERROR("Input must contain only uppercase letters A-Z (position %d)", i);
        }
    }

    for (int i = 0; i < length; i++) {
        output[i] = enigma_encode(enigma, input[i]);
    }
    output[length] = '\0';

    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_init_rotors(Enigma* enigma, const EnigmaRotor* rotors, int count) {
    if (!enigma || !rotors || count < 3 || count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_FAILURE;
    }
    enigma->rotor_flag = 0;
    memset(enigma->ring_settings, 0, sizeof(enigma->ring_settings));
    for (int i = 0; i < count; i++) {
        enigma->rotors[i] = &rotors[i];
    }
    enigma->rotor_count = count;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_init_default_config(Enigma* enigma) {
    if (!enigma) {
        return ENIGMA_FAILURE;
    }

    enigma->reflector        = &enigma_UKW_B;
    enigma->rotor_count      = 3;
    enigma->rotors[3]        = &enigma_rotor_IV;
    enigma->rotors[2]        = &enigma_rotor_I;
    enigma->rotors[1]        = &enigma_rotor_II;
    enigma->rotors[0]        = &enigma_rotor_III;
    enigma->rotor_indices[0] = 0;
    enigma->rotor_indices[1] = 0;
    enigma->rotor_indices[2] = 0;
    enigma->rotor_indices[3] = 0;
    enigma->rotor_flag       = 0;
    memset(enigma->ring_settings, 0, sizeof(enigma->ring_settings));
    memset(enigma->plugboard, 0, 27);
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_init_random_config(Enigma* enigma) {
    if (!enigma) {
        return ENIGMA_FAILURE;
    }
    enigma_init_default_config(enigma);
    srand(time(NULL));
    bool unique = false;
    char c      = '\0';

    if (rand() % 2) {
        enigma->rotor_count = 3;
    } else {
        enigma->rotor_count = 4;
    }

    for (int i = 0; i < enigma->rotor_count; i++) {
        const EnigmaRotor* candidate = NULL;
        while (!unique) {
            unique    = 1;
            candidate = enigma_rotors[rand() % ENIGMA_ROTOR_COUNT];
            for (int j = 0; j < i; j++) {
                if (!strcmp(enigma->rotors[j]->name, candidate->name)) {
                    unique = 0;
                    break;
                }
            }
        }
        enigma->rotors[i]        = candidate;
        enigma->rotor_indices[i] = rand() % ENIGMA_ALPHA_SIZE;
        unique                   = 0;
    }

    enigma->reflector = enigma_reflectors[rand() % ENIGMA_REFLECTOR_COUNT];

    int plugboardSize = rand() % 11;
    for (int i = 0; i < plugboardSize * 2; i++) {
        unique = false;
        while (!unique) {
            unique = true;
            c      = 'A' + (rand() % ENIGMA_ALPHA_SIZE);
            for (int j = 0; j < i; j++) {
                if (enigma->plugboard[j] == c) {
                    unique = false;
                    break;
                }
            }
        }
        enigma->plugboard[i] = c;
    }

    enigma->plugboard[plugboardSize * 2] = '\0';
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE Enigma* enigma_new(void) {
    Enigma* enigma = malloc(sizeof(Enigma));
    if (!enigma) {
        ENIGMA_ERROR("%s", "Out of memory");
        return NULL;
    }
    enigma_init_default_config(enigma);
    return enigma;
}

EMSCRIPTEN_KEEPALIVE void enigma_free(Enigma* enigma) { free(enigma); }

EMSCRIPTEN_KEEPALIVE int  enigma_validate_config(const Enigma* enigma) {
    if (!enigma) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    if (enigma->rotor_count < 3 || enigma->rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("Expected 3 or 4 rotors, not %d", enigma->rotor_count);
    }
    if (!enigma->reflector) {
        return ENIGMA_ERROR("%s", "No reflector is set");
    }

    int greek = 0;
    for (int i = 0; i < enigma->rotor_count; i++) {
        const EnigmaRotor* rotor = enigma->rotors[i];
        if (!rotor) {
            return ENIGMA_ERROR("Rotor slot %d is empty", i);
        }
        if (enigma->rotor_indices[i] < 0 || enigma->rotor_indices[i] >= ENIGMA_ALPHA_SIZE) {
            return ENIGMA_ERROR("Rotor %s is at an invalid position", rotor->name);
        }
        if (enigma->ring_settings[i] < 0 || enigma->ring_settings[i] >= ENIGMA_ALPHA_SIZE) {
            return ENIGMA_ERROR("Rotor %s has an invalid ring setting", rotor->name);
        }
        for (int j = 0; j < i; j++) {
            if (enigma->rotors[j] == rotor) {
                return ENIGMA_ERROR("Rotor %s is used more than once", rotor->name);
            }
        }
        if (enigma_is_greek_rotor(rotor)) {
            if (i != 3) {
                return ENIGMA_ERROR("%s can only be the left-most of four rotors", rotor->name);
            }
            greek = 1;
        }
    }

    int thin = enigma_is_thin_reflector(enigma->reflector);
    if (greek && !thin) {
        return ENIGMA_ERROR("%s needs a thin reflector (B-thin or C-thin)",
                            enigma->rotors[3]->name);
    }
    if (thin && !greek) {
        return ENIGMA_ERROR("Reflector %s needs Beta or Gamma as the left-most of four rotors",
                            enigma->reflector->name);
    }

    if (!memchr(enigma->plugboard, '\0', sizeof(enigma->plugboard))) {
        return ENIGMA_ERROR("%s", "Plugboard is not terminated");
    }
    Enigma copy = *enigma;
    return enigma_load_plugboard_config(&copy, enigma->plugboard);
}

EMSCRIPTEN_KEEPALIVE int enigma_is_greek_rotor(const EnigmaRotor* rotor) {
    for (int i = 0; rotor && i < ENIGMA_GREEK_ROTOR_COUNT; i++) {
        if (rotor->name && !strcmp(rotor->name, enigma_greek_rotors[i]->name)) {
            return 1;
        }
    }
    return 0;
}

EMSCRIPTEN_KEEPALIVE int enigma_is_thin_reflector(const EnigmaReflector* reflector) {
    for (int i = 0; reflector && i < ENIGMA_THIN_REFLECTOR_COUNT; i++) {
        if (reflector->name && !strcmp(reflector->name, enigma_thin_reflectors[i]->name)) {
            return 1;
        }
    }
    return 0;
}

EMSCRIPTEN_KEEPALIVE const char* enigma_version(void) { return ENIGMA_VERSION; }

EMSCRIPTEN_KEEPALIVE const char* enigma_get_plugboard(const Enigma* enigma) {
    if (!enigma) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return enigma->plugboard;
}

EMSCRIPTEN_KEEPALIVE const EnigmaReflector* enigma_get_reflector(const Enigma* enigma) {
    if (!enigma) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return enigma->reflector;
}

EMSCRIPTEN_KEEPALIVE const EnigmaRotor* enigma_get_rotor(const Enigma* enigma, int rotorIndex) {
    if (!enigma || rotorIndex < 0 || rotorIndex >= enigma->rotor_count) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }
    return enigma->rotors[rotorIndex];
}

EMSCRIPTEN_KEEPALIVE int enigma_get_rotor_count(const Enigma* enigma) {
    if (!enigma) {
        return ENIGMA_FAILURE;
    }
    return enigma->rotor_count;
}

EMSCRIPTEN_KEEPALIVE int enigma_get_rotor_flag(const Enigma* enigma) {
    if (!enigma) {
        return ENIGMA_FAILURE;
    }
    return enigma->rotor_flag;
}

EMSCRIPTEN_KEEPALIVE int enigma_get_rotor_index(const Enigma* enigma, int rotor) {
    if (!enigma || rotor < 0 || rotor >= enigma->rotor_count) {
        return ENIGMA_FAILURE;
    }
    return enigma->rotor_indices[rotor];
}

EMSCRIPTEN_KEEPALIVE int enigma_get_ring_setting(const Enigma* enigma, int rotor) {
    if (!enigma || rotor < 0 || rotor >= enigma->rotor_count) {
        return ENIGMA_FAILURE;
    }
    return enigma->ring_settings[rotor];
}

EMSCRIPTEN_KEEPALIVE int enigma_set_ring_setting(Enigma* enigma, int rotor, int ring) {
    if (!enigma || rotor < 0 || rotor >= enigma->rotor_count || ring < 0
        || ring >= ENIGMA_ALPHA_SIZE) {
        return ENIGMA_FAILURE;
    }
    enigma->ring_settings[rotor] = ring;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_set_plugboard(Enigma* enigma, const char* s) {
    return enigma_load_plugboard_config(enigma, s);
}

EMSCRIPTEN_KEEPALIVE int enigma_set_reflector(Enigma* enigma, int reflector) {
    if (!enigma || reflector < 0 || reflector >= ENIGMA_REFLECTOR_COUNT) {
        return ENIGMA_FAILURE;
    }
    enigma->reflector = enigma_reflectors[reflector];
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_set_rotor(Enigma* enigma, int rotor, int index) {
    if (!enigma || rotor < 0 || rotor >= ENIGMA_ROTOR_COUNT || index < 0
        || index >= ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_FAILURE;
    }
    enigma->rotors[index] = enigma_rotors[rotor];
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_set_rotor_count(Enigma* enigma, int count) {
    if (!enigma || count < 3 || count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_FAILURE;
    }
    enigma->rotor_count = count;
    return ENIGMA_SUCCESS;
}

int enigma_set_rotor_flag(Enigma* enigma, int flag) {
    if (!enigma || flag < 0 || flag > 1) {
        return ENIGMA_FAILURE;
    }
    enigma->rotor_flag = flag;
    return ENIGMA_SUCCESS;
}
EMSCRIPTEN_KEEPALIVE int enigma_set_rotor_index(Enigma* enigma, int rotor, int index) {
    if (!enigma || rotor < 0 || rotor >= enigma->rotor_count || index < 0
        || index >= ENIGMA_ALPHA_SIZE) {
        return ENIGMA_FAILURE;
    }
    enigma->rotor_indices[rotor] = index;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Rotate a single rotor by one position.
 *
 * This function increments the rotor's index, wrapping around if it exceeds the
 * alphabet size.
 *
 * @param rotor Pointer to the rotor to be rotated.
 */
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE void enigma_rotate(int* idx) {
    (*idx)++;
    if (*idx == ENIGMA_ALPHA_SIZE) {
        *idx = 0;
    }
}

/**
 * @brief Rotate the rotors of the Enigma machine.
 *
 * The first (right-most) rotor steps on every key press. The second steps when the first leaves
 * a notch position, and also when it is itself on a notch position, in which case it carries the
 * third rotor with it (the "double step"). A fourth rotor never moves.
 *
 * @param enigma Pointer to the Enigma machine structure.
 */
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE void enigma_rotate_rotors(Enigma* enigma) {
    int turned = 0;
    for (int i = 0; i < enigma->rotors[1]->notches_count; i++) {
        if (enigma->rotor_indices[1] == enigma->rotors[1]->notches[i]) {
            enigma_rotate(&enigma->rotor_indices[1]);
            enigma_rotate(&enigma->rotor_indices[2]);
            turned = 1;
            break;
        }
    }

    if (!turned) {
        for (int i = 0; i < enigma->rotors[0]->notches_count; i++) {
            if (enigma->rotor_indices[0] == enigma->rotors[0]->notches[i]) {
                enigma_rotate(&enigma->rotor_indices[1]);
                break;
            }
        }
    }
    enigma_rotate(&enigma->rotor_indices[0]);
}

/**
 * @brief Pass through a rotor in the forward direction.
 *
 * @param rotor Pointer to the rotor struct.
 * @param rotIdx The rotor's current index.
 * @param idx The index of the character in the alphabet.
 *
 * @return The index of the character after passing through the rotor.
 */
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE int
enigma_rotor_pass_forward(const EnigmaRotor* rotor, int rotIdx, int idx) {
    idx = idx + rotIdx;
    if (idx >= ENIGMA_ALPHA_SIZE) {
        idx -= ENIGMA_ALPHA_SIZE;
    }

    idx = rotor->fwd_indices[idx];

    idx = (ENIGMA_ALPHA_SIZE + idx - rotIdx);
    if (idx >= ENIGMA_ALPHA_SIZE) {
        idx -= ENIGMA_ALPHA_SIZE;
    }
    return idx;
}

/**
 * @brief Pass through a rotor in the reverse direction.
 *
 * @param rotor Pointer to the rotor struct.
 * @param rotIdx The rotor's current index.
 * @param idx The index of the character in the alphabet.
 *
 * @return The index of the character after passing through the rotor.
 */
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE int
enigma_rotor_pass_reverse(const EnigmaRotor* rotor, int rotIdx, int idx) {
    idx += rotIdx;
    if (idx >= ENIGMA_ALPHA_SIZE) {
        idx -= ENIGMA_ALPHA_SIZE;
    }

    idx = rotor->rev_indices[idx];

    idx = (ENIGMA_ALPHA_SIZE + idx - rotIdx);
    if (idx >= ENIGMA_ALPHA_SIZE) {
        idx -= ENIGMA_ALPHA_SIZE;
    }
    return idx;
}

/**
 * @brief Substitute characters based on the plugboard configuration.
 *
 * This function takes in the plugboard configuration (an even-length string
 * representing pairs of characters to swap), and the character to be
 * substituted. The character must be uppercase.
 *
 * Assumes an even-length string.
 *
 * @param plugboard The plugboard configuration string.
 * @param c The character to be substituted.
 * @return The substituted character based on the plugboard configuration.
 */
ENIGMA_STATIC ENIGMA_ALWAYS_INLINE char enigma_substitute(const char* plugboard, char c) {
    if (!plugboard)
        return c;

    for (const char* p = plugboard; p[0]; p += 2) {
        if (p[0] == c)
            return p[1];
        if (p[1] == c)
            return p[0];
    }

    return c;
}

/**
 * @file enigma/accessors.c
 *
 * This file implements the getters and setters for the libenigma structs.
 */
#include "accessors.h"

#include "common.h"
#include "io.h"

#include <stdlib.h>
#include <string.h>

/* --- Enigma --- */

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

EMSCRIPTEN_KEEPALIVE int enigma_set_ring_setting(Enigma* enigma, int rotor, int ring) {
    if (!enigma || rotor < 0 || rotor >= enigma->rotor_count || ring < 0
        || ring >= ENIGMA_ALPHA_SIZE) {
        return ENIGMA_FAILURE;
    }
    enigma->ring_settings[rotor] = ring;
    return ENIGMA_SUCCESS;
}

/* --- EnigmaRotor --- */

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

/* --- EnigmaReflector --- */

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

/* --- EnigmaScore and EnigmaScoreList --- */

EMSCRIPTEN_KEEPALIVE Enigma* enigma_score_get_enigma(EnigmaScore* score) {
    if (!score) {
        return NULL;
    }

    return &score->enigma;
}

EMSCRIPTEN_KEEPALIVE float enigma_score_get_score(EnigmaScore* score) {
    if (!score) {
        return (float) ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return score->score;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_get_flags(EnigmaScore* score) {
    if (!score) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return score->flags;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_set_enigma(EnigmaScore* score, Enigma* enigma) {
    if (!score || !enigma) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    score->enigma = *enigma;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_set_score(EnigmaScore* score, float value) {
    if (!score) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    score->score = value;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_set_flags(EnigmaScore* score, int flags) {
    if (!score) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    score->flags = flags;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE EnigmaScore* enigma_score_list_get_scores(EnigmaScoreList* list) {
    if (!list) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return list->scores;
}

EMSCRIPTEN_KEEPALIVE EnigmaScore* enigma_score_list_get_score(EnigmaScoreList* list, int index) {
    if (!list || index < 0 || index >= list->score_count) {
        ENIGMA_ERROR("%s", enigma_invalid_argument_message);
        return NULL;
    }

    return &list->scores[index];
}

EMSCRIPTEN_KEEPALIVE int enigma_score_list_get_score_count(EnigmaScoreList* list) {
    if (!list) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return list->score_count;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_list_get_max_scores(EnigmaScoreList* list) {
    if (!list) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    return list->max_scores;
}

EMSCRIPTEN_KEEPALIVE int
enigma_score_list_set_score(EnigmaScoreList* list, int index, EnigmaScore* score) {
    if (!list || !score || index < 0 || index >= list->score_count) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    list->scores[index] = *score;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_list_set_score_count(EnigmaScoreList* list, int count) {
    if (!list || count < 0) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    list->score_count = count;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_list_set_max_scores(EnigmaScoreList* list, int max) {
    if (!list || max < 0) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    list->max_scores = max;
    return ENIGMA_SUCCESS;
}

/* --- EnigmaCrackParams --- */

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

/**
 * @file enigma/score.c
 *
 * This file contains functions related to plaintext scoring.
 */
#include "score.h"

#include "common.h"
#include "io.h"

#include <stdio.h>
#include <stdlib.h>

ENIGMA_STATIC int        enigma_score_compare(const void* a, const void* b);

EMSCRIPTEN_KEEPALIVE int enigma_score_print(const EnigmaScoreList* list) {
    if (!list) {
        return ENIGMA_FAILURE;
    }
    char buf[64];
    for (int i = 0; i < list->score_count; i++) {
        printf("%.6f\t", list->scores[i].score);
        if (list->scores[i].flags & ENIGMA_FLAG_DICTIONARY_MATCH) {
            printf("D");
        }
        if (list->scores[i].flags & ENIGMA_FLAG_FREQUENCY) {
            printf("F");
        }
        if (list->scores[i].flags & ENIGMA_FLAG_KNOWN_PLAINTEXT) {
            printf("P");
        }
        printf("\t");
        enigma_print_config(&list->scores[i].enigma, buf);
        printf("%s\n", buf);
    }
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_score_list_sort(EnigmaScoreList* list) {
    if (!list) {
        return ENIGMA_FAILURE;
    }

    qsort(list->scores, list->score_count, sizeof(EnigmaScore), enigma_score_compare);
    return ENIGMA_SUCCESS;
}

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

/**
 * @brief Compare function for sorting EnigmaScore by score.
 *
 * This function is used by qsort to sort an array of EnigmaScore structures
 * in descending order based on the score field.
 */
ENIGMA_STATIC int enigma_score_compare(const void* a, const void* b) {
    const EnigmaScore* scoreA = (const EnigmaScore*) a;
    const EnigmaScore* scoreB = (const EnigmaScore*) b;

    if (scoreA->score < scoreB->score) {
        return 1;
    } else if (scoreA->score > scoreB->score) {
        return -1;
    } else {
        return 0;
    }
}

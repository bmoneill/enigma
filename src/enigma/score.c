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

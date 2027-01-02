/**
 * @file enigma/score.h
 *
 * This file contains function definitions related to plaintext scoring.
 */
#ifndef ENIGMA_SCORE_H
#define ENIGMA_SCORE_H

#include "enigma.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Flag indicating that an analyzed configuration should, or does, have at least two dictionary word matches.
 */
#define ENIGMA_FLAG_DICTIONARY_MATCH 1

/**
 * @brief Flag indicating that an analyzed configuration should, or does, fall within a certain letter frequency range.
 */
#define ENIGMA_FLAG_FREQUENCY 2

/**
 * @brief Flag indicating that an analyzed configuration should, or does, contain known plaintext.
 */
#define ENIGMA_FLAG_KNOWN_PLAINTEXT 4

/**
 * @struct EnigmaScore
 * @brief A structure representing a scored Enigma configuration.
 */
typedef struct {
    Enigma enigma; //!< The Enigma configuration.
    float  score; //!< The score of the configuration.
    int    flags; //!< Flags indicating special conditions the configuration met
} EnigmaScore;

/**
 * @struct EnigmaScoreList
 * @brief A structure representing a list of scored Enigma configurations.
 */
typedef struct {
    EnigmaScore* scores; //!< An array of EnigmaScore structs.
    int          score_count; //!< The number of scores in the array.
    int          max_scores; //!< The maximum number of scores that can be stored in the array.
} EnigmaScoreList;

/**
 * @brief Print the scores in an EnigmaScoreList.
 *
 * @param list Pointer to the EnigmaScoreList structure.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE on failure.
 */
int enigma_score_print(const EnigmaScoreList* list);

/**
 * @brief Sort an array of EnigmaScore by score in descending order.
 *
 * @param list The array of EnigmaScore to sort.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_score_list_sort(EnigmaScoreList* list);

#ifdef __cplusplus
}
#endif

#endif

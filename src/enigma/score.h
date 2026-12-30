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

/* --- EnigmaScore getters and setters --- */

/**
  * @brief Get the enigma field in the given EnigmaScore
  *
  * @param score The EnigmaScore instance
  * @return The enigma field, or NULL if score is NULL
  */
Enigma* enigma_score_get_enigma(EnigmaScore* score);

/**
 * @brief Get the score field in the given EnigmaScore
 *
 * @param score The EnigmaScore instance
 * @return The score field, or ENIGMA_FAILURE if score is NULL
 */
float enigma_score_get_score(EnigmaScore* score);

/**
 * @brief Get the flags field in the given EnigmaScore
 *
 * @param score The EnigmaScore instance
 * @return The flags field, or ENIGMA_FAILURE if score is NULL
 */
int enigma_score_get_flags(EnigmaScore* score);

/**
 * @brief Set the enigma field in the given EnigmaScore
 *
 * @param score The EnigmaScore instance
 * @param enigma The Enigma instance to set
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_score_set_enigma(EnigmaScore* score, Enigma* enigma);

/**
 * @brief Set the score field in the given EnigmaScore
 *
 * @param score The EnigmaScore instance
 * @param value The score value to set
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_score_set_score(EnigmaScore* score, float value);

/**
 * @brief Set the flags field in the given EnigmaScore
 *
 * @param score The EnigmaScore instance
 * @param flags The flags value to set
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_score_set_flags(EnigmaScore* score, int flags);

/* --- EnigmaScoreList getters and setters --- */

/**
 * @brief Get the scores array from the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @return EnigmaScore* The scores array
 */
EnigmaScore* enigma_score_list_get_scores(EnigmaScoreList* list);

/**
 * @brief Get the score at the given index from the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @param index The index of the score to get
 * @return EnigmaScore* The score at the given index
 */
EnigmaScore* enigma_score_list_get_score(EnigmaScoreList* list, int index);

/**
 * @brief Get the score count from the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @return int The score count
 */
int enigma_score_list_get_score_count(EnigmaScoreList* list);

/**
 * @brief Get the maximum number of scores from the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @return int The maximum number of scores
 */
int enigma_score_list_get_max_scores(EnigmaScoreList* list);

/**
 * @brief Set the score at the given index in the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @param index The index of the score to set
 * @param score The EnigmaScore instance to set
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_score_list_set_score(EnigmaScoreList* list, int index, EnigmaScore* score);

/**
 * @brief Set the score count in the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @param count The new score count
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_score_list_set_score_count(EnigmaScoreList* list, int count);

/**
 * @brief Set the maximum number of scores in the given EnigmaScoreList
 *
 * @param list The EnigmaScoreList instance
 * @param max The new maximum number of scores
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_score_list_set_max_scores(EnigmaScoreList* list, int max);

#ifdef __cplusplus
}
#endif

#endif

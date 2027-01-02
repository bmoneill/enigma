/**
 * @file enigma/accessors.h
 *
 * Getters and setters for the libenigma structs, mainly for callers that cannot reach struct
 * fields directly, such as JavaScript using the WebAssembly build. The library does not use them
 * itself, and they can be left out of it with the CMake option ENIGMA_ACCESSORS=OFF.
 */
#ifndef ENIGMA_ACCESSORS_H
#define ENIGMA_ACCESSORS_H

#include "crack.h"
#include "enigma.h"
#include "reflector.h"
#include "rotor.h"
#include "score.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- Enigma getters and setters --- */

/**
 * @brief Get the plugboard configuration.
 *
 * This function returns the current plugboard configuration as a string.
 *
 * @param enigma Pointer to the Enigma machine.
 * @return Pointer to the plugboard configuration string.
 */
const char* enigma_get_plugboard(const Enigma* enigma);

/**
 * @brief Get the reflector configuration.
 *
 * This function returns the current reflector.
 *
 * @param enigma Pointer to the Enigma machine.
 * @return Pointer to the reflector configuration.
 */
const EnigmaReflector* enigma_get_reflector(const Enigma* enigma);

/**
 * @brief Get the rotor configuration.
 *
 * This function returns the rotor at the specified index.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param rotorIndex Slot of the rotor to retrieve (0 is the right-most rotor), below the rotor
 * count.
 * @return Pointer to the rotor configuration, or NULL on failure.
 */
const EnigmaRotor* enigma_get_rotor(const Enigma* enigma, int rotorIndex);

/**
 * @brief Get the number of rotors.
 *
 * This function returns the number of rotors in the Enigma machine.
 *
 * @param enigma Pointer to the Enigma machine.
 * @return Number of rotors, or ENIGMA_FAILURE if the Enigma machine is invalid.
 */
int enigma_get_rotor_count(const Enigma* enigma);

/**
 * @brief Get the rotor flag.
 *
 * This function returns the rotor flag of the Enigma machine.
 *
 * @param enigma Pointer to the Enigma machine.
 * @return Rotor flag value, or ENIGMA_FAILURE if the Enigma machine is invalid.
 */
int enigma_get_rotor_flag(const Enigma* enigma);

/**
 * @brief Get the index of a rotor.
 *
 * This function returns the index of the specified rotor.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param rotor Slot of the rotor (0 is the right-most rotor), below the rotor count.
 * @return Position of the rotor (0-25), or ENIGMA_FAILURE if an argument is invalid.
 */
int enigma_get_rotor_index(const Enigma* enigma, int rotor);

/**
 * @brief Get the ring setting of a rotor.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param rotor Slot of the rotor (0 is the right-most rotor), below the rotor count.
 * @return Ring setting (0-25), or ENIGMA_FAILURE if an argument is invalid.
 */
int enigma_get_ring_setting(const Enigma* enigma, int rotor);

/**
 * @brief Set the plugboard configuration.
 *
 * This function sets the plugboard configuration based on the provided string.
 * The string should contain pairs of letters representing the connections
 * between the letters. For example, "ABCDEF" would connect A to B, C to D, and
 * E to F. See enigma_load_plugboard_config() for the exact rules.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param s Pointer to the string containing the plugboard configuration.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_plugboard(Enigma* enigma, const char* s);

/**
 * Set the reflector configuration.
 *
 * This function sets the reflector configuration based on the provided enigma_reflectors index.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param reflector Index of the reflector to be set.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_reflector(Enigma* enigma, int reflector);

/**
 * @brief Set the rotor
 *
 * This function sets the rotor configuration based on the provided enigma_rotors index.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param rotor Index of the rotor in enigma_rotors.
 * @param index Index to place the rotor in enigma
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_rotor(Enigma* enigma, int rotor, int index);

/**
 * @brief Set the number of rotors.
 *
 * This function sets the number of rotors in the Enigma machine.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param count Number of rotors (3 or 4).
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_rotor_count(Enigma* enigma, int count);

/**
 * @brief Set the rotor flag status.
 *
 * This function sets the rotor flag status in the Enigma machine.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param flag Value to set the rotor flag to.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_rotor_flag(Enigma* enigma, int flag);

/**
 * @brief Set the index of a rotor.
 *
 * This function sets the index of a rotor in the Enigma machine.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param rotor Index of the rotor in the Enigma machine.
 * @param index Index to set the rotor to in the Enigma machine.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_rotor_index(Enigma* enigma, int rotor, int index);

/**
 * @brief Set the ring setting of a rotor.
 *
 * @param enigma Pointer to the Enigma machine.
 * @param rotor Slot of the rotor (0 is the right-most rotor), below the rotor count.
 * @param ring Ring setting, 0 (A, 01) to 25 (Z, 26).
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_set_ring_setting(Enigma* enigma, int rotor, int ring);

/* --- EnigmaRotor getters and setters --- */

/**
 * @brief Get the name of the rotor.
 *
 * This function gets the name of the rotor.
 *
 * @param rotor The rotor to get the name of.
 * @return the name of the rotor on success, or NULL on failure.
 */
const char* enigma_rotor_get_name(const EnigmaRotor* rotor);

/**
 * @brief Get the forward indices of the rotor.
 *
 * This function gets the forward indices of the rotor.
 *
 * @param rotor The rotor to get the forward indices of.
 * @return the forward indices of the rotor on success, or NULL on failure.
 */
const int* enigma_rotor_get_fwd_indices(const EnigmaRotor* rotor);

/**
 * @brief Get the reverse indices of the rotor.
 *
 * This function gets the reverse indices of the rotor.
 *
 * @param rotor The rotor to get the reverse indices of.
 * @return the reverse indices of the rotor on success, or NULL on failure.
 */
const int* enigma_rotor_get_rev_indices(const EnigmaRotor* rotor);

/**
 * @brief Get the notches of the rotor.
 *
 * This function gets the notches of the rotor.
 *
 * @param rotor The rotor to get the notches of.
 * @return the notches of the rotor on success, or NULL on failure.
 */
const int* enigma_rotor_get_notches(const EnigmaRotor* rotor);

/**
 * @brief Get the number of notches of the rotor.
 *
 * This function gets the number of notches of the rotor.
 *
 * @param rotor The rotor to get the number of notches of.
 * @return the number of notches of the rotor on success, or ENIGMA_FAILURE on failure.
 */
int enigma_rotor_get_notches_count(const EnigmaRotor* rotor);

/**
 * @brief Set the name of the rotor.
 *
 * This function sets the name of the rotor (uses strdup, make sure to free this memory when done).
 *
 * @param rotor The rotor to set the name of.
 * @param name The name to set.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE on failure.
 */
int enigma_rotor_set_name(EnigmaRotor* rotor, const char* name);

/**
 * @brief Set the forward indices of the rotor.
 *
 * This function sets the forward indices of the rotor.
 *
 * @param rotor The rotor to set the forward indices of.
 * @param indices The forward indices to set.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE on failure.
 */
int enigma_rotor_set_fwd_indices(EnigmaRotor* rotor, const int* indices);

/**
 * @brief Set the reverse indices of the rotor.
 *
 * This function sets the reverse indices of the rotor.
 *
 * @param rotor The rotor to set the reverse indices of.
 * @param indices The reverse indices to set.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE on failure.
 */
int enigma_rotor_set_rev_indices(EnigmaRotor* rotor, const int* indices);

/**
 * @brief Set the notches of the rotor.
 *
 * This function sets the notches of the rotor.
 *
 * @param rotor The rotor to set the notches of.
 * @param notches The notches to set.
 * @param count The number of notches.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE on failure.
 */
int enigma_rotor_set_notches(EnigmaRotor* rotor, const int* notches, int count);

/**
 * @brief Set the notches count of the rotor.
 *
 * This function sets the notches count of the rotor.
 *
 * @param rotor The rotor to set the notches count of.
 * @param count The notches count to set.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE on failure.
 */
int enigma_rotor_set_notches_count(EnigmaRotor* rotor, int count);

/* --- EnigmaReflector getters and setters --- */

/**
 * @brief Get the name of the reflector.
 *
 * @param reflector The reflector to get the name of.
 * @return The name of the reflector.
 */
const char* enigma_reflector_get_name(const EnigmaReflector* reflector);

/**
 * @brief Get the indices of the reflector.
 *
 * @param reflector The reflector to get the indices of.
 * @return The indices of the reflector.
 */
const int* enigma_reflector_get_indices(const EnigmaReflector* reflector);

/**
 * @brief Set the name of the reflector.
 *
 * This function sets the name of the reflector (uses strdup, make sure to free this memory when
 * done).
 *
 * @param reflector The reflector to set the name of.
 * @param name The name to set.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_reflector_set_name(EnigmaReflector* reflector, const char* name);

/**
 * @brief Set the indices of the reflector.
 *
 * @param reflector The reflector to set the indices of.
 * @param indices The indices to set.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_reflector_set_indices(EnigmaReflector* reflector, const int* indices);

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

/* --- EnigmaCrackParams getters and setters --- */

/**
 * @brief Get the enigma field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The enigma field, or NULL if cfg is NULL.
 */
const Enigma* enigma_crack_get_enigma(const EnigmaCrackParams* cfg);

/**
 * @brief Get the score_list field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The scores field, or NULL if cfg is NULL.
 */
const EnigmaScoreList* enigma_crack_get_score_list(const EnigmaCrackParams* cfg);

/**
 * @brief Get the dictionary field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The dictionary field, or NULL if cfg is NULL.
 */
EnigmaTrie* enigma_crack_get_dictionary(const EnigmaCrackParams* cfg);

/**
 * @brief Get the ngrams field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The `ngrams` field, or NULL if cfg is NULL.
 */
const float* enigma_crack_get_ngrams(const EnigmaCrackParams* cfg);

/**
 * @brief Get the n field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The n field, or ENIGMA_FAILURE if cfg is NULL
 */
int enigma_crack_get_n(const EnigmaCrackParams* cfg);

/**
 * @brief Get the ngrams_length field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The ngrams_length field, or ENIGMA_FAILURE if cfg is NULL
 */
size_t enigma_crack_get_ngrams_length(const EnigmaCrackParams* cfg);

/**
 * @brief Get the ciphertext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The ciphertext field, or NULL if cfg is NULL
 */
const char* enigma_crack_get_ciphertext(const EnigmaCrackParams* cfg);

/**
 * @brief Get the ciphertext_length field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The ciphertext_length field, or ENIGMA_FAILURE if cfg is NULL
 */
size_t enigma_crack_get_ciphertext_length(const EnigmaCrackParams* cfg);

/**
 * @brief Get the flags field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The flags field, or ENIGMA_FAILURE if cfg is NULL
 */
int enigma_crack_get_flags(const EnigmaCrackParams* cfg);

/**
 * @brief Get the frequency_targets field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The frequency_targets field, or NULL if cfg is NULL
 */
const float* enigma_crack_get_frequency_targets(const EnigmaCrackParams* cfg);

/**
 * @brief Get the min_score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The min_score field, or ENIGMA_FAILURE if cfg is NULL
 */
float enigma_crack_get_min_score(const EnigmaCrackParams* cfg);

/**
 * @brief Get the max_score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The max_score field, or ENIGMA_FAILURE if cfg is NULL
 */
float enigma_crack_get_max_score(const EnigmaCrackParams* cfg);

/**
 * @brief Get the known_plaintext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The known_plaintext field, or NULL if cfg is NULL
 */
const char* enigma_crack_get_known_plaintext(const EnigmaCrackParams* cfg);

/**
 * @brief Get the known_plaintext_length field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @return The known_plaintext_length field, or ENIGMA_FAILURE if cfg is NULL
 */
size_t enigma_crack_get_known_plaintext_length(const EnigmaCrackParams* cfg);

/**
 * @brief Set the enigma field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param enigma The Enigmainstance
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_enigma(EnigmaCrackParams* cfg, Enigma* enigma);

/**
 * @brief Set the score_list field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param scoreList The EnigmaScoreList instance
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_score_list(EnigmaCrackParams* cfg, EnigmaScoreList* scoreList);

/**
 * @brief Set the dictionary field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param dictionary The dictionary array
 * @return 0 on success, -1 on failure
 */
int enigma_crack_set_dictionary(EnigmaCrackParams* cfg, EnigmaTrie* dictionary);

/**
 * @brief Set the ngrams field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param ngrams The ngrams array
 * @param n The n value
 * @param length The length of the ngrams array
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_ngrams(EnigmaCrackParams* cfg, float* ngrams, int n, size_t length);

/**
 * @brief Set the n field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param n The n value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_n(EnigmaCrackParams* cfg, int n);

/**
 * @brief Set the ciphertext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param ciphertext The ciphertext string
 * @param length The length of the ciphertext string
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_ciphertext(EnigmaCrackParams* cfg, const char* ciphertext, size_t length);

/**
 * @brief Set the flags field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param flags The flags value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_flags(EnigmaCrackParams* cfg, int flags);

/**
 * @brief Set the frequency targets field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param frequencyTargets The frequency targets array
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_frequency_targets(EnigmaCrackParams* cfg, float* frequencyTargets);

/**
 * @brief Set the minimum score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param minScore The minimum score value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_min_score(EnigmaCrackParams* cfg, float minScore);

/**
 * @brief Set the maximum score field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param maxScore The maximum score value
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_max_score(EnigmaCrackParams* cfg, float maxScore);

/**
 * @brief Set the known plaintext field in the given EnigmaCrackParams struct
 *
 * @param cfg The EnigmaCrackParams struct instance
 * @param knownPlaintext The known plaintext string
 * @param length The length of the known plaintext string
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure
 */
int enigma_crack_set_known_plaintext(EnigmaCrackParams* cfg,
                                     const char*        knownPlaintext,
                                     size_t             length);

#ifdef __cplusplus
}
#endif

#endif

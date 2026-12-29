/**
 * @file enigma/crack.h
 *
 * Header file for cracking Enigma machine configurations.
 */
#ifndef ENIGMA_CRACK_H
#define ENIGMA_CRACK_H

#include "common.h"
#include "enigma.h"
#include "score.h"

#include <stddef.h>

#ifndef ENIGMA_FLAG_X_SEPARATED
/**
 * @brief Flag indicating that the plaintext words are separated by X's.
 */
#define ENIGMA_FLAG_X_SEPARATED 16
#endif

#ifndef ENIGMA_DICTIONARY_EXISTS
/**
 * @brief Flag indicating that the dictionary exists, utilized in enigma_crack_params_validate().
 */
#define ENIGMA_DICTIONARY_EXISTS 1
#endif

#ifndef ENIGMA_N_GRAMS_EXIST
/**
 * @brief Flag indicating that the n-grams exist, utilized in enigma_crack_params_validate().
 */
#define ENIGMA_N_GRAMS_EXIST 2
#endif

#ifndef ENIGMA_IOC_FREQS_EXIST
/**
 * @brief Flag indicating that the IOC frequencies exist, utilized in enigma_crack_params_validate().
 */
#define ENIGMA_IOC_FREQS_EXIST 4
#endif

#ifndef ENIGMA_CIPHERTEXT_EXISTS
/**
 * @brief Flag indicating that the ciphertext exists, utilized in enigma_crack_params_validate().
 */
#define ENIGMA_CIPHERTEXT_EXISTS 8
#endif

#ifndef ENIGMA_SCORE_BOUNDS_EXIST
/**
 * @brief Flag indicating that the score bounds exist, utilized in enigma_crack_params_validate().
 */
#define ENIGMA_SCORE_BOUNDS_EXIST 16
#endif

#ifndef ENIGMA_ROTORS_DEFINED
/**
 * @brief Flag indicating that hypothesized rotors are defined, utilized in
 * enigma_crack_params_validate() and enigma_crack_auto().
 */
#define ENIGMA_ROTORS_DEFINED 32
#endif

#ifndef ENIGMA_ROTOR_POSITIONS_DEFINED
/**
 * @brief Flag indicating that hypothesized rotor positions are defined, utilized in
 * enigma_crack_params_validate() and enigma_crack_auto().
 */
#define ENIGMA_ROTOR_POSITIONS_DEFINED 64
#endif

#ifndef ENIGMA_REFLECTOR_DEFINED
/**
 * @brief Flag indicating that a hypothesized reflector is defined, utilized in
 * enigma_crack_params_validate() and enigma_crack_auto().
 */
#define ENIGMA_REFLECTOR_DEFINED 128
#endif

#ifndef ENIGMA_PLUGBOARD_DEFINED
/**
 * @brief Flag indicating that hypothesized plugboard settings are defined, utilized in
 * enigma_crack_params_validate() and enigma_crack_auto().
 */
#define ENIGMA_PLUGBOARD_DEFINED 256
#endif

/**
 * @struct EnigmaTrie
 * @brief A structure representing a trie for storing dictionary words, used in enigma_dict_match() for efficient word matching.
 */
typedef struct EnigmaTrie_s {
    char                 value; //!< 1 if the node represents the end of a valid word, 0 otherwise.
    struct EnigmaTrie_s* children
        [ENIGMA_ALPHA_SIZE]; //!< Pointers to child nodes for each letter of the alphabet (NULL if no child exists for that letter)
} EnigmaTrie;

/**
 * @struct EnigmaCrackParams
 * @brief A structure representing a configuration for cracking an Enigma cipher.
 */
typedef struct {
    Enigma           enigma; //!< The base enigma machine configuration
    EnigmaScoreList* score_list; //!< A list of scored configurations
    EnigmaTrie*      dictionary; //!< A trie containing the dictionary words to be used for scoring
    float*           ngrams; //!< An array of n-gram frequencies
    int              n; //!< The length of each n-gram
    size_t           ngrams_length; //!< The number of n-grams in the array
    const char*      ciphertext; //!< The ciphertext to be cracked
    size_t           ciphertext_length; //!< The length of the ciphertext
    int              flags; //!< Flags indicating special conditions a scored configuration may meet
    float            frequency_targets[26]; //!< An array of frequency targets for each letter
    float            min_score; //!< The minimum score for a configuration to be considered
    float            max_score; //!< The maximum score for a configuration to be considered
    float            target_score; //!< The target score for a configuration to be considered
    float target_frequency; //!< The target frequency for a configuration to be considered
    float
        frequency_offset; //!< The maximum offset from the target frequency that a scored configuration may have to be considered valid.
    const char*
        known_plaintext; //!< Known plaintext that must exist for a configuration to be considered
    int known_plaintext_length; //!< The length of the known plaintext
} EnigmaCrackParams;

EnigmaCrackParams* enigma_crack_params_new(void);
int                enigma_crack_params_validate(const EnigmaCrackParams*);
int   enigma_crack_rotor(EnigmaCrackParams*, int, float (*)(const EnigmaCrackParams*, const char*));
int   enigma_crack_rotors(EnigmaCrackParams*, float (*)(const EnigmaCrackParams*, const char*));
int   enigma_crack_rotor_position(EnigmaCrackParams*,
                                  int,
                                  float (*scoreFunc)(const EnigmaCrackParams*, const char*));
int   enigma_crack_rotor_positions(EnigmaCrackParams*,
                                   float (*)(const EnigmaCrackParams*, const char*));
int   enigma_crack_reflector(EnigmaCrackParams*, float (*)(const EnigmaCrackParams*, const char*));
int   enigma_crack_plugboard(EnigmaCrackParams*, float (*)(const EnigmaCrackParams*, const char*));
int   enigma_crack_all(EnigmaCrackParams*,
                       int,
                       float (*)(const EnigmaCrackParams*, const char*),
                       float (*)(const EnigmaCrackParams*, const char*));
int   enigma_dict_match(const EnigmaCrackParams*, const char*);
int   enigma_find_potential_indices(const char*, const char*, int*);
int   enigma_free_dict(EnigmaCrackParams*);
float enigma_freq(const char*, int);
int   enigma_letter_freq(const EnigmaCrackParams*, const char*);
int   enigma_score_append(EnigmaCrackParams*, Enigma*, const char*, float);
int   enigma_score_flags(const EnigmaCrackParams*, const char*);

/* --- EnigmaCrackParams getters and setters --- */
const Enigma*          enigma_crack_get_enigma(const EnigmaCrackParams*);
const EnigmaScoreList* enigma_crack_get_score_list(const EnigmaCrackParams*);
EnigmaTrie*            enigma_crack_get_dictionary(const EnigmaCrackParams*);
const float*           enigma_crack_get_ngrams(const EnigmaCrackParams*);
int                    enigma_crack_get_n(const EnigmaCrackParams*);
size_t                 enigma_crack_get_ngrams_length(const EnigmaCrackParams*);
const char*            enigma_crack_get_ciphertext(const EnigmaCrackParams*);
size_t                 enigma_crack_get_ciphertext_length(const EnigmaCrackParams*);
int                    enigma_crack_get_flags(const EnigmaCrackParams*);
const float*           enigma_crack_get_frequency_targets(const EnigmaCrackParams*);
float                  enigma_crack_get_min_score(const EnigmaCrackParams*);
float                  enigma_crack_get_max_score(const EnigmaCrackParams*);
float                  enigma_crack_get_target_score(const EnigmaCrackParams*);
const char*            enigma_crack_get_known_plaintext(const EnigmaCrackParams*);
size_t                 enigma_crack_get_known_plaintext_length(const EnigmaCrackParams*);
int                    enigma_crack_set_enigma(EnigmaCrackParams*, Enigma*);
int                    enigma_crack_set_score_list(EnigmaCrackParams*, EnigmaScoreList*);
int                    enigma_crack_set_dictionary(EnigmaCrackParams*, EnigmaTrie*);
int                    enigma_crack_set_ngrams(EnigmaCrackParams*, float*, int, size_t);
int                    enigma_crack_set_n(EnigmaCrackParams*, int);
int                    enigma_crack_set_ciphertext(EnigmaCrackParams*, const char*, size_t);
int                    enigma_crack_set_flags(EnigmaCrackParams*, int);
int                    enigma_crack_set_frequency_targets(EnigmaCrackParams*, float*);
int                    enigma_crack_set_min_score(EnigmaCrackParams*, float);
int                    enigma_crack_set_max_score(EnigmaCrackParams*, float);
int                    enigma_crack_set_target_score(EnigmaCrackParams*, float);
int                    enigma_crack_set_known_plaintext(EnigmaCrackParams*, const char*, size_t);

#endif

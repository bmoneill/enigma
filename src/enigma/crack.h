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

#ifdef __cplusplus
extern "C" {
#endif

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
 * enigma_crack_params_validate().
 */
#define ENIGMA_ROTORS_DEFINED 32
#endif

#ifndef ENIGMA_ROTOR_POSITIONS_DEFINED
/**
 * @brief Flag indicating that hypothesized rotor positions are defined, utilized in
 * enigma_crack_params_validate().
 */
#define ENIGMA_ROTOR_POSITIONS_DEFINED 64
#endif

#ifndef ENIGMA_REFLECTOR_DEFINED
/**
 * @brief Flag indicating that a hypothesized reflector is defined, utilized in
 * enigma_crack_params_validate().
 */
#define ENIGMA_REFLECTOR_DEFINED 128
#endif

#ifndef ENIGMA_PLUGBOARD_DEFINED
/**
 * @brief Flag indicating that hypothesized plugboard settings are defined, utilized in
 * enigma_crack_params_validate().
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
    float
        frequency_offset; //!< The maximum offset from the target frequency that a scored configuration may have to be considered valid.
    const char*
        known_plaintext; //!< Known plaintext that must exist for a configuration to be considered
    int known_plaintext_length; //!< The length of the known plaintext
    int fixed; //!< Settings enigma_crack_all() takes from `enigma` instead of searching: any of ENIGMA_ROTORS_DEFINED (the rotor order, and an M4's Greek wheel) and ENIGMA_REFLECTOR_DEFINED
} EnigmaCrackParams;

/**
 * @brief Create a new EnigmaCrackParams structure.
 *
 * Every field starts at zero or NULL, except that the Enigma has the default configuration
 * (enigma_init_default_config()) and the score list is allocated, empty. Free it with
 * enigma_crack_params_free().
 *
 * @return Pointer to the newly created EnigmaCrackParams structure, or NULL on failure.
 */
EnigmaCrackParams* enigma_crack_params_new(void);

/**
 * @brief Free an EnigmaCrackParams structure and what it owns.
 *
 * Frees the dictionary, the n-gram table, the score list and its scores, and the structure itself.
 * The ciphertext and known plaintext belong to the caller and are not freed.
 *
 * @param cfg Pointer to the structure, from enigma_crack_params_new(), or NULL.
 */
void enigma_crack_params_free(EnigmaCrackParams* cfg);

/**
 * @brief Check what capabilities the EnigmaCrackParams structure has.
 *
 * This function checks if the EnigmaCrackParams structure is able to
 * be used to perform cracking operations.
 * The following flags are checked:
 * - ENIGMA_DICTIONARY_EXISTS: The dictionary exists and is not empty.
 * - ENIGMA_N_GRAMS_EXIST: The n-grams exist and are valid.
 * - ENIGMA_IOC_FREQS_EXIST: The IOC frequencies exist and are valid.
 * - ENIGMA_CIPHERTEXT_EXISTS: The ciphertext exists and is not empty.
 * - ENIGMA_SCORE_BOUNDS_EXIST: The score bounds exist and are valid.
 *
 * @param cfg Pointer to the EnigmaCrackParams structure.
 * @return A bitmask indicating the capabilities of the EnigmaCrackParams structure.
 */
int enigma_crack_params_validate(const EnigmaCrackParams* cfg);

/**
 * @brief Crack the rotor using a scoring function.
 *
 * Tries each rotor in one slot, skipping rotors already used in the other slots. For an M4's
 * left-most slot (slot 3, with a Greek wheel or a thin reflector) the candidates are Beta and
 * Gamma; otherwise they are I-VIII.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param targetRotor The slot of the rotor to crack (0 is the right-most rotor), below the rotor
 *                    count.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_rotor(EnigmaCrackParams* cfg,
                       int                targetRotor,
                       float (*scoreFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Crack the rotor order using a scoring function.
 *
 * Tries every ordering of different rotors from I-VIII. For an M4 (a Greek wheel in slot 3, or a
 * thin reflector) the three moving rotors come from I-VIII and the left-most is Beta or Gamma;
 * otherwise a fourth rotor, if there is one, also comes from I-VIII.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_rotors(EnigmaCrackParams* cfg,
                        float (*scoreFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Crack a rotor's position using a scoring function.
 *
 * This function attempts to determine the starting position of the given rotor
 * by evaluating all possible rotor positions and scoring the
 * resulting plaintext using the provided scoring function.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param rotor The slot of the rotor (0 is the right-most rotor), below the rotor count.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_rotor_position(EnigmaCrackParams* cfg,
                                int                rotor,
                                float (*scoreFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Crack the rotor positions using a scoring function.
 *
 * Tries every combination of start positions for all the rotors (26^3 or 26^4 settings).
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_rotor_positions(EnigmaCrackParams* cfg,
                                 float (*scoreFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Crack the reflector using a scoring function.
 *
 * Tries each reflector that fits the machine: A, B and C, or for an M4 (a Greek wheel in the
 * left-most slot), B-thin and C-thin.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_reflector(EnigmaCrackParams* cfg,
                           float (*scoreFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Crack one more plugboard pair using a scoring function.
 *
 * Keeps the plugs already set in `cfg->enigma` and tries every pair of the letters still free as
 * one extra plug, scoring each. This finds a single pair at a time: call it again with the best
 * result to add another, or use enigma_crack_all() to search the whole plugboard.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param scoreFunc Function pointer to the scoring function to use.
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_plugboard(EnigmaCrackParams* cfg,
                           float (*scoreFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Search rotor order, reflector, rotor positions and plugboard together.
 *
 * Searching every component jointly is infeasible (there are about 10^23 settings), so this
 * uses a two-stage search:
 *
 * 1. Coarse stage: every rotor order, reflector and initial position is scored by the Index of
 *    Coincidence reached after hill-climbing the plugboard for up to `plugMoves` moves. Index of
 *    Coincidence ignores the plugboard on the output side, so only the input side has to be
 *    estimated, and each move is evaluated in constant time from per-letter histograms (see
 *    enigma_all_coarse_score()). The rotor core is tabulated once per rotor order and reflector.
 *    Without the climb (`plugMoves` = 0) the correct setting is lost in noise once about 7 plug
 *    pairs are in use; with it, it ranks at or near the top even with 10. The best `candidates`
 *    are kept, with their plugboard estimates. This stage runs in parallel when built with
 *    OpenMP.
 * 2. Refinement stage: each surviving candidate's plugboard is refined by hill-climbing with
 *    `fineFunc` (an n-gram score), starting from the coarse estimate.
 *
 * The number of rotors searched (3 or 4) is taken from `cfg->enigma.rotor_count`. If
 * `cfg->enigma` is an M4 (a Greek wheel in the left-most slot, or a thin reflector), the search
 * covers real M4 keys: three moving rotors from I-VIII, Beta or Gamma at any position, and
 * B-thin or C-thin. That is 104 times the three-rotor reflector choices, so it takes about 35
 * times as long as a three-rotor search. Otherwise a fourth rotor comes from I-VIII and every
 * one of 26^4 positions is tried, which takes far longer still.
 *
 * Settings named in `cfg->fixed` are taken from `cfg->enigma` instead of searched: with
 * ENIGMA_ROTORS_DEFINED, the rotor order (and an M4's Greek wheel, though not its position);
 * with ENIGMA_REFLECTOR_DEFINED, the reflector. Fixing both leaves only the positions and the
 * plugboard, a few hundred times less work for three rotors.
 *
 * A plugboard already set in `cfg->enigma` is used as the starting point. Results are appended
 * to the score list, best first, up to ENIGMA_ALL_MAX_RESULTS.
 *
 * @param cfg Pointer to the cracking configuration structure. The ciphertext must be uppercase
 * letters only.
 * @param candidates Number of coarse-stage candidates to refine.
 * @param plugMoves Plugboard hill-climbing moves per setting in the coarse stage (0 disables the
 * climb, which is much faster but only copes with a light plugboard; 13 is enough for any
 * plugboard).
 * @param climbShare Share (0 to 1] of each rotor order and reflector's start positions to climb,
 * chosen by plain Index of Coincidence. 1 climbs every setting; smaller values are faster (useful
 * for 4-rotor searches) but may drop the correct setting when the plugboard is heavy.
 * @param fineFunc Scoring function for the refinement stage (higher is better).
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_crack_all(EnigmaCrackParams* cfg,
                     int                candidates,
                     int                plugMoves,
                     float              climbShare,
                     float (*fineFunc)(const EnigmaCrackParams*, const char*));

/**
 * @brief Checks if at least two dictionary words are present in the plaintext.
 *
 * Without ENIGMA_FLAG_X_SEPARATED in `cfg->flags`, words may start anywhere: at each position the
 * longest dictionary word found there counts, and the search goes on after it, so words do not
 * overlap and a word is not counted again through its own prefix. With the flag, the plaintext is
 * split into words at each X (and at anything that is not a letter A-Z), and each word must be in
 * the dictionary as a whole. Lowercase letters are treated as uppercase.
 *
 * @param cfg The EnigmaCrackParams struct containing the dictionary
 * @param plaintext The plaintext to check
 *
 * @return 1 if at least two words are found, 0 if not, `ENIGMA_FAILURE` on error
 */
int enigma_dict_match(const EnigmaCrackParams* cfg, const char* plaintext);

/**
 * @brief Finds potential indices in the ciphertext where the known plaintext
 * may exist.
 *
 * Due to the nature of the Enigma machine, a letter cannot be encoded to
 * itself. This function checks the ciphertext for potential indices where the
 * given string could potentially be in the plaintext.
 *
 * @param ciphertext The ciphertext to analyze
 * @param plaintext The known plaintext string to test against the ciphertext
 * @param indices Pointer to an array (length >= length of ciphertext) to store
 * the indices (-1-terminated)
 *
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_find_potential_indices(const char* ciphertext, const char* plaintext, int* indices);

/**
 * @brief Free the dictionary in cfg.
 *
 * Afterwards `cfg->dictionary` is NULL and dictionary matching (ENIGMA_FLAG_DICTIONARY_MATCH) is
 * turned off, so it is safe to call twice or to load a new dictionary.
 *
 * @param cfg The config to free the dictionary of.
 * @return ENIGMA_SUCCESS, or ENIGMA_FAILURE if cfg is NULL.
 */
int enigma_free_dict(EnigmaCrackParams* cfg);

/**
 * @brief Calculate the frequency of characters in the plaintext.
 *
 * This function calculates the frequency of each character in the plaintext
 * and returns a score based on the frequencies.
 *
 * Only the letters A-Z count. The score is the Index of Coincidence, 0 for fewer than two letters.
 *
 * @param plaintext The plaintext to analyze
 * @param len The length of the plaintext
 * @return The frequency score of the plaintext, or `ENIGMA_FAILURE` if the input is invalid.
 */
float enigma_freq(const char* plaintext, int len);

/**
 * @brief Check if the letter frequencies in the plaintext match target
 * frequencies within an offset.
 *
 * This function checks if the frequency of each letter in the plaintext is
 * within the specified offset of the target frequencies. If more than ten
 * letters deviate from the target frequencies, the function returns 0 (false).
 * Otherwise, it returns 1 (true).
 *
 * Only the letters A-Z among the first `cfg->ciphertext_length` characters count; the plaintext
 * may end sooner.
 *
 * @param cfg       The EnigmaCrackParams struct containing the target frequencies
 * and offset
 * @param plaintext The plaintext to analyze
 *
 * @return 1 if over half of the letter frequencies match within the offset, 0
 * if not, `ENIGMA_FAILURE` if error.
 */
int enigma_letter_freq(const EnigmaCrackParams* cfg, const char* plaintext);

/**
 * @brief Append a score to an EnigmaScoreList.
 *
 * If the scores array is full, it grows (to 16 entries at first, then doubling). On failure the
 * list is unchanged.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param enigma Pointer to the Enigma structure representing the scored
 * configuration.
 * @param plaintext The plaintext corresponding to the score.
 * @param score The score to append.
 * @return `ENIGMA_SUCCESS` on success, `ENIGMA_FAILURE` on failure.
 */
int enigma_score_append(EnigmaCrackParams* cfg, Enigma* enigma, const char* plaintext, float score);

/**
 * @brief Get the flags for a given plaintext based on the crack configuration.
 *
 * This function checks the plaintext against the criteria specified in the
 * EnigmaCrackParams and returns a bitmask of flags indicating which
 * criteria were met.
 *
 * @param cfg The EnigmaCrackParams containing the criteria and flags.
 * @param plaintext The plaintext to evaluate.
 * @return A bitmask of flags indicating which criteria were met, or `ENIGMA_FAILURE` if
 * error.
 */
int enigma_score_flags(const EnigmaCrackParams* cfg, const char* plaintext);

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

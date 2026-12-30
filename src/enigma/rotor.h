/**
 * @file enigma/rotor.h
 *
 * This file defines the standard rotors used in the Enigma machine.
 */
#ifndef ENIGMA_ROTOR_H
#define ENIGMA_ROTOR_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Total number of available rotors.
 */
#define ENIGMA_ROTOR_COUNT 8

/**
 * @brief Number of Greek wheels (Beta and Gamma) for the M4.
 */
#define ENIGMA_GREEK_ROTOR_COUNT 2

/**
 * @struct EnigmaRotor
 * @brief Represents a rotor configuration for the Enigma machine.
 *
 * Indices here are entered manually to avoid extra calculation at runtime. Essentially, they map
 * the rotor's alphabet to the standard alphabet (A-Z).
 */
typedef struct {
    const char* name; //!< Name of the rotor.
    int         fwd_indices
        [ENIGMA_ALPHA_SIZE]; //!< Character code of each standard alphabetic character in the rotor's alphabet.
    int rev_indices
        [ENIGMA_ALPHA_SIZE]; //!< Character code of each rotor's alphabetic character in the standard alphabet.
    int notches[2]; //!< Positions (0-25) from which the next key press turns over the next rotor.
    int notches_count; //!< Number of notches.
} EnigmaRotor;

/* Wiring tables, defined in rotor.c */
extern const EnigmaRotor enigma_rotor_I; //!< Rotor I
extern const EnigmaRotor enigma_rotor_II; //!< Rotor II
extern const EnigmaRotor enigma_rotor_III; //!< Rotor III
extern const EnigmaRotor enigma_rotor_IV; //!< Rotor IV
extern const EnigmaRotor enigma_rotor_V; //!< Rotor V
extern const EnigmaRotor enigma_rotor_VI; //!< Rotor VI
extern const EnigmaRotor enigma_rotor_VII; //!< Rotor VII
extern const EnigmaRotor enigma_rotor_VIII; //!< Rotor VIII
extern const EnigmaRotor enigma_rotor_Beta; //!< M4 Greek wheel Beta
extern const EnigmaRotor enigma_rotor_Gamma; //!< M4 Greek wheel Gamma

/**
 * @brief Rotors I-VIII, in that order.
 */
extern const EnigmaRotor* const enigma_rotors[ENIGMA_ROTOR_COUNT];

/**
 * @brief The M4's Greek wheels Beta and Gamma, in that order.
 *
 * They are kept apart from `enigma_rotors` because they only fit the left-most slot of a
 * four-rotor machine (slot 3), never move, and need a thin reflector.
 */
extern const EnigmaRotor* const enigma_greek_rotors[ENIGMA_GREEK_ROTOR_COUNT];

/**
 * @brief Generate the indices for the rotor.
 *
 * Sets the forward and reverse wiring of a rotor from its alphabet: the letters that the contacts
 * A to Z are wired to. Other fields are not changed.
 *
 * @param rotor The rotor to generate the indices for.
 * @param alphabet The alphabet to generate the indices from: each letter A-Z exactly once, in
 *                 either case.
 * @return ENIGMA_SUCCESS on success, or ENIGMA_FAILURE (leaving the rotor unchanged) if the
 *         alphabet is not a permutation of A-Z.
 */
int enigma_rotor_generate_indices(EnigmaRotor* rotor, const char* alphabet);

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

#ifdef __cplusplus
}
#endif

#endif

/**
 * @file enigma/reflector.h
 *
 * This file defines the standard reflectors used in the Enigma machine.
 */
#ifndef ENIGMA_REFLECTOR_H
#define ENIGMA_REFLECTOR_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Total number of available reflectors.
 */
#define ENIGMA_REFLECTOR_COUNT 3

/**
 * @brief Number of thin reflectors (B and C) for the M4.
 */
#define ENIGMA_THIN_REFLECTOR_COUNT 2

/**
 * @struct EnigmaReflector
 * @brief Represents a reflector configuration for the Enigma machine.
 *
 * Indices represent the character code of each standard alphabetic character in the rotor's alphabet.
 */
typedef struct {
    const char* name; //!< Name of the reflector.
    int indices[ENIGMA_ALPHA_SIZE]; //!< Array of indices representing the reflector's wiring.
} EnigmaReflector;

/* Wiring tables, defined in reflector.c */
extern const EnigmaReflector enigma_UKW_A; //!< Reflector A
extern const EnigmaReflector enigma_UKW_B; //!< Reflector B
extern const EnigmaReflector enigma_UKW_C; //!< Reflector C
extern const EnigmaReflector enigma_UKW_B_thin; //!< M4 thin reflector B
extern const EnigmaReflector enigma_UKW_C_thin; //!< M4 thin reflector C

/**
 * @brief Reflectors A, B and C, in that order.
 */
extern const EnigmaReflector* const enigma_reflectors[ENIGMA_REFLECTOR_COUNT];

/**
 * @brief The M4's thin reflectors B and C, in that order. They need a Greek wheel.
 */
extern const EnigmaReflector* const enigma_thin_reflectors[ENIGMA_THIN_REFLECTOR_COUNT];

/**
 * @brief Generate the indices for the reflector.
 *
 * A reflector connects the letters in 13 pairs, so its alphabet must swap letters pairwise: if A
 * is wired to E, E must be wired to A, and no letter may be wired to itself.
 *
 * @param reflector The reflector to generate the indices for.
 * @param alphabet The alphabet to generate the indices from, in either case.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE (leaving the reflector unchanged) if the
 *         alphabet does not pair up the letters.
 */
int enigma_reflector_generate_indices(EnigmaReflector* reflector, const char* alphabet);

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

#ifdef __cplusplus
}
#endif

#endif

/**
 * @file enigma/enigma.h
 *
 * This file defines the core structures and functions for the Enigma machine,
 * including the main Enigma structure, encoding functions, and initialization
 * routines for default and random configurations.
 */
#ifndef ENIGMA_ENIGMA_H
#define ENIGMA_ENIGMA_H

#include "reflector.h"
#include "rotor.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ENIGMA_VERSION
/**
 * @brief libenigma version string
 */
#define ENIGMA_VERSION "unknown"
#endif

/**
 * @struct Enigma
 * @brief Represents the state and configuration of an Enigma machine.
 *
 * This structure holds the rotors, reflector, and plugboard settings
 * for an Enigma machine. It supports up to 4 rotors and includes fields
 * for the rotor count and a flag for rotor behavior.
 *
 * The plugboard is represented as a string of character pairs, where each
 * pair indicates two letters that are swapped during encoding.
 *
 * The ring settings (Ringstellung) turn each rotor's wiring against its alphabet ring: 0 is A
 * (01), 25 is Z (26). They do not move the notches, which belong to the alphabet ring, so stepping
 * depends only on `rotor_indices`.
 *
 * Slot 0 of `rotors`, `rotor_indices` and `ring_settings` is the right-most (fast) rotor, the first one the
 * signal passes through. This is the reverse of the conventional left-to-right notation used by
 * the configuration strings in io.h.
 *
 * Example plugboard configuration: "ABCD" means A<->B and C<->D are swapped.
 */
typedef struct {
    const EnigmaRotor* rotors[4]; //!< Rotors in use, right-most (fast) rotor first.
    int rotor_indices[4]; //!< Current rotor positions (0-25), right-most rotor first.
    int ring_settings[4]; //!< Ring settings (0-25), right-most rotor first.
    int rotor_flag; //!< Flag indicating rotor behavior.
    int rotor_count; //!< Number of rotors in use.
    const EnigmaReflector* reflector; //!< Pointer to reflector configuration.
    char                   plugboard[27]; //!< String representing plugboard settings.
} Enigma;

/**
 * @brief Encode a character using the Enigma machine.
 *
 * This function takes an input character, processes it through the Enigma
 * machine's rotors and reflector, and returns the encoded character. It handles
 * both uppercase and lowercase characters.
 *
 * Assumes the input character is an uppercase ASCII letter.
 *
 * @param enigma Pointer to the Enigma machine structure.
 * @param c The character to encode.
 * @return The encoded character.
 */
char enigma_encode(Enigma* enigma, int c);

/**
 * @brief Encode a string using the Enigma machine.
 *
 * This function encodes a string of characters using the Enigma machine.
 * It processes each character through the machine and stores the result in the
 * output string, followed by a terminating NUL.
 *
 * Every input character must be an uppercase letter A-Z. If one is not, nothing is written and
 * the rotors do not move.
 *
 * @param enigma Pointer to the Enigma machine structure.
 * @param input The input string to encode.
 * @param output The buffer to store the encoded result in. It must hold at least length + 1
 * bytes, for the terminating NUL.
 * @param length The number of characters to encode (0 or more).
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_encode_string(Enigma* enigma, const char* input, char* output, int length);

/**
 * @brief Initialize the rotors of the Enigma machine.
 *
 * This populates the `rotors` array in the specified `Enigma` by copying the
 * provided array of rotors. It also sets the rotor flag and count.
 *
 * The rotors are not copied, so the array must outlive the `Enigma`. Slot 0 is the right-most
 * rotor.
 *
 * @param enigma Pointer to the `Enigma`.
 * @param rotors Array of `EnigmaRotor`s to use, right-most first.
 * @param count Number of rotors (3 or 4).
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_init_rotors(Enigma* enigma, const EnigmaRotor* rotors, int count);

/**
 * @brief Load the default configuration for the Enigma machine.
 *
 * Default config is as follows:
 * - Reflector: UKW-B
 * - Rotors: I, II, III (left to right)
 * - Rotor positions: A, A, A
 * - Ring settings: A, A, A
 * - Empty plugboard
 *
 * The unused fourth slot is set to rotor IV at position A, so that it is valid if the rotor count
 * is later raised to 4.
 *
 * @param enigma Pointer to the `Enigma` to be initialized.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_init_default_config(Enigma* enigma);

/**
 * @brief Load a random configuration for the Enigma machine.
 *
 * Picks 3 or 4 different rotors from I to VIII, their positions, reflector A, B or C and up to 10
 * plugboard pairs. Every ring is set to A.
 *
 * The choices are drawn from rand(), which the library never seeds. Call srand() first: without it
 * every run of a program gets the same sequence of configurations. The same seed gives the same
 * sequence again with the same C library. rand() is not suitable for cryptography.
 *
 * @param enigma Pointer to the `Enigma` to be initialized.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_init_random_config(Enigma* enigma);

/**
 * @brief Create a new Enigma machine.
 *
 * This function allocates memory for a new Enigma machine and initializes it with default
 * configuration.
 *
 * @return Pointer to the new Enigma machine, to be freed with enigma_free(), or NULL if memory
 * could not be allocated.
 */
Enigma* enigma_new(void);

/**
 * @brief Free an Enigma machine created with enigma_new().
 *
 * @param enigma Pointer to the Enigma machine, or NULL.
 */
void enigma_free(Enigma* enigma);

/**
 * @brief Check that an Enigma machine's settings are complete and consistent.
 *
 * The setters and loaders check one setting at a time; this checks the combination:
 * - 3 or 4 different rotors, each with a position and ring setting from 0 to 25, and a reflector.
 * - A Greek wheel (Beta or Gamma) only as the left-most of four rotors (slot 3), and only with a
 *   thin reflector; a thin reflector only with a Greek wheel. This is how the M4 was built.
 *   Four rotors from I-VIII with reflector A, B or C are also allowed, although no historical
 *   machine had them.
 * - A valid plugboard (see enigma_load_plugboard_config()).
 *
 * Call it after changing settings one at a time, before encoding. enigma_load_config() calls it.
 *
 * @param enigma Pointer to the Enigma machine.
 * @return ENIGMA_SUCCESS if the settings are valid, ENIGMA_FAILURE (with a message on stderr)
 * if not.
 */
int enigma_validate_config(const Enigma* enigma);

/**
 * @brief Check whether a rotor is one of the M4's Greek wheels (Beta or Gamma).
 *
 * Rotors are compared by name, so copies of the built-in wheels count too.
 *
 * @param rotor Pointer to the rotor.
 * @return 1 if it is a Greek wheel, 0 if not.
 */
int enigma_is_greek_rotor(const EnigmaRotor* rotor);

/**
 * @brief Check whether a reflector is one of the M4's thin reflectors.
 *
 * Reflectors are compared by name, so copies of the built-in reflectors count too.
 *
 * @param reflector Pointer to the reflector.
 * @return 1 if it is a thin reflector, 0 if not.
 */
int enigma_is_thin_reflector(const EnigmaReflector* reflector);

/**
 * @brief Get the version of the Enigma library.
 *
 * This function returns the version of the Enigma library as a string.
 *
 * @return Pointer to the version string.
 */
const char* enigma_version(void);

#ifdef __cplusplus
}
#endif

#endif

/**
 * @file enigma/io.h
 *
 * This file declares input/output functions.
 */
#ifndef ENIGMA_IO_H
#define ENIGMA_IO_H

#include "crack.h"
#include "enigma.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Prints an error message to stderr with function name.
 */
#define ENIGMA_ERROR(fmt, ...) enigma_error_message(__func__, fmt, __VA_ARGS__)

/**
 * @brief Generic invalid argument error message.
 */
extern const char* const enigma_invalid_argument_message;

/**
 * @brief Print an error message to stderr.
 *
 * @param func   Function name.
 * @param format Format string.
 * @param ...    Arguments for the format string.
 * @return       ENIGMA_FAILURE.
 */
int enigma_error_message(const char* func, const char* format, ...);

/**
 * @brief Load an Enigma machine configuration from a string.
 *
 * The configuration string should be in the format:
 * "ROTORS|POSITIONS|REFLECTOR|PLUGBOARD" or "ROTORS|POSITIONS|REFLECTOR|PLUGBOARD|RINGS",
 * as produced by enigma_print_config(). Without RINGS, every ring is set to A (01). See
 * enigma_load_rotor_config(), enigma_load_rotor_positions(),
 * enigma_load_reflector_config(), enigma_load_plugboard_config() and
 * enigma_load_ring_settings() for the format of each field. Rotors and positions are given left to right. The
 * combination must also pass enigma_validate_config(), so for example a Greek
 * wheel needs a thin reflector.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      String representing the Enigma configuration.
 * @return       ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_config(Enigma* enigma, const char* s);

/**
 * @brief Print the current Enigma machine configuration to out.
 *
 * The format is "ROTORS|POSITIONS|REFLECTOR|PLUGBOARD", with rotors and positions listed left to
 * right. If any ring is not at A, "|RINGS" follows, one letter per rotor. It can be read back with
 * enigma_load_config().
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param out    Buffer to store the configuration string (64 bytes is enough for the built-in
 *               rotors and reflectors).
 */
void enigma_print_config(const Enigma* enigma, char* out);

/**
 * @brief Load a custom reflector alphabet from the given alphabet and name.
 *
 * @param reflector Pointer to the reflector structure to be populated.
 * @param alphabet The custom reflector alphabet (see enigma_reflector_generate_indices()).
 * @param name The name of the custom reflector. It is not copied, so it must outlive the
 *             reflector.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE (leaving the reflector unchanged) on failure.
 */
int enigma_load_custom_reflector(EnigmaReflector* reflector,
                                 const char*      alphabet,
                                 const char*      name);

/**
 * @brief Load a custom rotor alphabet from the given alphabet, name, and notches.
 *
 * @param rotor Pointer to the rotor structure to be populated.
 * @param alphabet The custom rotor alphabet (see enigma_rotor_generate_indices()).
 * @param name The name of the custom rotor. It is not copied, so it must outlive the rotor.
 * @param notches Array of notch positions, each 0-25: the positions from which the next key
 *                press turns over the next rotor. May be NULL if numNotches is 0.
 * @param numNotches Number of notches (0-2).
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE (leaving the rotor unchanged) on failure.
 */
int enigma_load_custom_rotor(
    EnigmaRotor* rotor, const char* alphabet, const char* name, const int* notches, int numNotches);

/**
 * @brief Load a dictionary from a file, one word per line, into the cracking configuration.
 *
 * Words are matched by enigma_dict_match(). See enigma_load_dict_s() for the format.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param path Path to the dictionary file.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_dict_f(EnigmaCrackParams* cfg, const char* path);

/**
 * @brief Load newline-separated words from a string into the cracking configuration.
 * @param cfg Pointer to the cracking configuration structure.
 * @param s String containing newline-separated words.
 * @param length Length of the string.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_dict_s(EnigmaCrackParams* cfg, const char* s, size_t length);

/**
 * @brief Load ngrams from a file.
 *
 * The file should have the following format:
 * First line: n charCount
 * Subsequent lines: count ngram
 *
 * N-grams are case-insensitive. Each is stored as log10(count / charCount), and
 * n-grams absent from the file get a low floor value, so a higher total score
 * means more language-like text.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param path Path to the ngram file.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_ngrams(EnigmaCrackParams* cfg, const char* path);

/**
 * @brief Load plugboard configuration from a string.
 *
 * The string should contain non-separated pairs of letters representing the plugboard
 * connections, e.g., "ABCDEF" means A<->B, C<->D, E<->F. Letters may be in either case, and no
 * letter may be used twice. An empty string or "None" means no connections.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      String representing plugboard configuration.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_plugboard_config(Enigma* enigma, const char* s);

/**
 * @brief Load reflector configuration from a string.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      Name of the reflector, in either case: A, B, C, or for an M4, B-thin or C-thin.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_reflector_config(Enigma* enigma, const char* s);

/**
 * @brief Load ring settings (Ringstellung) from a string.
 *
 * The string holds one setting per rotor, listed left to right like the rotors, either as letters
 * with nothing between them (e.g. "BUL") or as numbers from 1 to 26 separated by spaces, as on
 * key sheets (e.g. "02 21 12"). Load the rotors first, so that their number is known.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      String representing the ring settings.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_ring_settings(Enigma* enigma, const char* s);

/**
 * @brief Load rotor configuration from a string.
 *
 * The string should contain 3 or 4 different rotor names separated by spaces, in either case:
 * I to VIII, or for an M4, Beta or Gamma followed by three of those.
 * They are listed left to right, as in historical key sheets, so the last one is the fast rotor
 * and goes in slot 0 of the Enigma. For example, "I II III" puts rotor III in slot 0.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      String representing rotor configuration.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_rotor_config(Enigma* enigma, const char* s);

/**
 * @brief Load rotor starting positions from a string.
 *
 * The string should contain exactly one letter per rotor, in either case. Like the rotors, they
 * are listed left to right, so the last letter is the position of the fast rotor (slot 0).
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      String representing rotor starting positions.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
int enigma_load_rotor_positions(Enigma* enigma, const char* s);

#ifdef __cplusplus
}
#endif

#endif

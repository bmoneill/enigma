/**
 * @file enigma/brute.h
 *
 * This file declares scoring functions for brute force dictionary cracking
 * of Enigma machines that were hopefully already partially cracked.
 */
#ifndef ENIGMA_BRUTE_H
#define ENIGMA_BRUTE_H

#include "crack.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Calculate the score of a given text using the brute force dictionary cracking method.
 *
 * @param cfg The configuration parameters for the Enigma machine.
 * @param text The text to be scored.
 * @return The score of the text. It will be 1.0 if two dictionary words exist in the plaintext,
 *         and 0.0 otherwise.
 */
float enigma_brute_score(const EnigmaCrackParams* cfg, const char* text);

#ifdef __cplusplus
}
#endif

#endif

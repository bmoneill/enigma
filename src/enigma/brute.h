/**
 * @file enigma/brute.c
 *
 * This file defines definitions for scoring functions for brute force dictionary cracking
 * of Enigma machines that were hopefully already partially cracked.
 */
#ifndef ENIGMA_BRUTE_H
#define ENIGMA_BRUTE_H

#include "crack.h"

#ifdef __cplusplus
extern "C" {
#endif

float enigma_brute_score(const EnigmaCrackParams*, const char*);

#ifdef __cplusplus
}
#endif

#endif

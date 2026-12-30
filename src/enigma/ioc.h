/**
 * @file enigma/ioc.h
 *
 * This file declares functions for cracking Enigma configurations
 * using the Index of Coincidence method.
 */
#ifndef ENIGMA_IOC_H
#define ENIGMA_IOC_H

#include "crack.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief English language Index of Coincidence.
 */
#define ENIGMA_IOC_ENGLISH (1.73 / 26)

/**
 * @brief English language IoC default variance threshold.
 */
#define ENIGMA_IOC_ENGLISH_MIN (ENIGMA_IOC_ENGLISH - 0.25)

/**
 * @brief English language IoC default variance threshold.
 */
#define ENIGMA_IOC_ENGLISH_MAX (ENIGMA_IOC_ENGLISH + 0.25)

/**
 * @brief German language Index of Coincidence.
 */
#define ENIGMA_IOC_GERMAN (2.05 / 26)

/**
 * @brief German language IoC default variance threshold.
 */
#define ENIGMA_IOC_GERMAN_MIN (ENIGMA_IOC_GERMAN - 0.25)

/**
 * @brief German language IoC default variance threshold.
 */
#define ENIGMA_IOC_GERMAN_MAX (ENIGMA_IOC_GERMAN + 0.25)

/**
 * @brief Score text using Index of Coincidence.
 *
 * This function calculates the Index of Coincidence of the first `cfg->ciphertext_length`
 * characters of the text. Only the letters A-Z count, and fewer than two letters score 0.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param text The text to score.
 * @return The Index of Coincidence.
 */
float enigma_ioc_score(const EnigmaCrackParams* cfg, const char* text);

#ifdef __cplusplus
}
#endif

#endif

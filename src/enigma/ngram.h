/**
 * @file enigma/ngram.h
 *
 * This file declares functions for cracking Enigma configurations
 * using n-gram scoring.
 */
#ifndef ENIGMA_NGRAM_H
#define ENIGMA_NGRAM_H

#include "crack.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Generate a bigram index from two characters (for array lookup)
 */
#define ENIGMA_BIIDX(a, b) (((a) << 5) | (b))

/**
 * @brief Generate a trigram index from three characters (for array lookup)
 */
#define ENIGMA_TRIIDX(a, b, c) (((a) << 10) | ((b) << 5) | (c))

/**
 * @brief Generate a quadgram index from four characters (for array lookup)
 */
#define ENIGMA_QUADIDX(a, b, c, d) (((a) << 15) | ((b) << 10) | ((c) << 5) | (d))

/**
 * @brief Score text using bigram frequencies.
 *
 * The text must be at least `cfg->ciphertext_length` characters long. N-grams with a character
 * outside A-Z are skipped. Text shorter than one n-gram scores 0.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param text The text to score.
 *
 * @return The total bigram score.
 */
float enigma_bigram_score(const EnigmaCrackParams* cfg, const char* text);

/**
 * @brief Score text using trigram frequencies.
 *
 * The text must be at least `cfg->ciphertext_length` characters long. N-grams with a character
 * outside A-Z are skipped. Text shorter than one n-gram scores 0.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param text The text to score.
 *
 * @return The total trigram score.
 */
float enigma_trigram_score(const EnigmaCrackParams* cfg, const char* text);

/**
 * @brief Score text using quadgram frequencies.
 *
 * The text must be at least `cfg->ciphertext_length` characters long. N-grams with a character
 * outside A-Z are skipped. Text shorter than one n-gram scores 0.
 *
 * @param cfg Pointer to the cracking configuration structure.
 * @param text The text to score.
 *
 * @return The total quadgram score.
 */
float enigma_quadgram_score(const EnigmaCrackParams* cfg, const char* text);

#ifdef __cplusplus
}
#endif

#endif

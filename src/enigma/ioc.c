/**
 * @file enigma/ioc.c
 *
 * This file implements cracking functions using the Index of Coincidence method.
 */
#include "ioc.h"

#include "common.h"

EMSCRIPTEN_KEEPALIVE float enigma_ioc_score(const EnigmaCrackParams* cfg, const char* text) {
    int    freq[26] = { 0 };
    float  total    = 0.0f;
    size_t letters  = 0;

    for (size_t i = 0; i < cfg->ciphertext_length; i++) {
        if (text[i] < 'A' || text[i] > 'Z') {
            continue;
        }
        freq[text[i] - 'A']++;
        letters++;
    }
    if (letters < 2) {
        return 0.0f;
    }

    for (int i = 0; i < 26; i++) {
        total += (float) freq[i] * (freq[i] - 1);
    }

    return total / ((float) letters * (float) (letters - 1));
}

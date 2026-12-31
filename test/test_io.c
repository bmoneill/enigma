#include "enigma/common.h"
#include "enigma/io.h"
#include "enigma/ngram.h"
#include "unity.h"

#include "util.c"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char*       success = "Expected success";
const char*       failure = "Expected failure";
Enigma            enigma;
EnigmaCrackParams cfg;

void              setUp(void) { memset(&cfg, 0, sizeof(EnigmaCrackParams)); }

void              test_enigma_load_config(void) {
    const char* configStr = "I II III|XYZ|B|ABCDEF";
    int         result    = enigma_load_config(&enigma, configStr);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3,
                                  enigma.rotor_count,
                                  "Expected rotor count to match config string");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("I",
                                     enigma.rotors[2]->name,
                                     "Expected rotor name to match config string");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("II",
                                     enigma.rotors[1]->name,
                                     "Expected rotor name to match config string");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("III",
                                     enigma.rotors[0]->name,
                                     "Expected rotor name to match config string");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('X',
                                   enigma.rotor_indices[2] + 'A',
                                   "Expected rotor index to match config string");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('Y',
                                   enigma.rotor_indices[1] + 'A',
                                   "Expected rotor index to match config string");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('Z',
                                   enigma.rotor_indices[0] + 'A',
                                   "Expected rotor index to match config string");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("B",
                                     enigma.reflector->name,
                                     "Expected reflector name to match config string");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ABCDEF",
                                     enigma.plugboard,
                                     "Expected plugboard to match config string");
}

void test_enigma_load_config_WithLengthyString(void) {
    char* configStr = malloc(100);
    for (int i = 0; i < 99; i++) {
        configStr[i] = 'A';
    }
    configStr[99] = '\0';

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(&enigma, configStr));
    free(configStr);
}

void test_enigma_load_config_WithInvalidRotors(void) {
    const char* configStr = "A AB ABC|XYZ|B|ABCDEF";

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(&enigma, configStr));
}

void test_enigma_load_config_WithInvalidRotorPositions(void) {
    const char* configStr = "I II III|?!?|B|ABCDEF";

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(&enigma, configStr));
}

void test_enigma_load_config_WithInvalidReflector(void) {
    const char* configStr = "I II III|XYZ|Z|ABCDEF";

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(&enigma, configStr));
}

void test_enigma_load_config_WithInvalidFields_ChangesNothing(void) {
    const char* configs[] = {
        "",
        "I II III",
        "I II III|XYZ",
        "I II III|XYZ|B",
        "I II III||B|ABCDEF",
        "|XYZ|B|ABCDEF",
        "I II III|XYZ|B|ABCDEF|",
        "I II III|XY|B|ABCDEF",
        "I II III|WXYZ|B|ABCDEF",
        "I II III IV|XYZ|B|ABCDEF",
        "I II III|XYZ|C|ABCDE",
        "I II III|XYZ|C|ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEF",
    };
    const char* original = "VI VII VIII|QRS|A|GH";
    char        buf[64];

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, original));
    for (size_t i = 0; i < sizeof(configs) / sizeof(configs[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                      enigma_load_config(&enigma, configs[i]),
                                      configs[i]);
        enigma_print_config(&enigma, buf);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(original, buf, configs[i]);
    }

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(&enigma, NULL));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(NULL, original));
}

void test_enigma_load_config_RoundTripsWithPrintConfig(void) {
    const char* configs[] = {
        "I II III|AAA|B|None",
        "II IV V|BLA|C|AVBSCGDLFUHZINKMOWRX",
        "VIII VII VI III|QWER|A|ABCDEFGHIJKLMNOPQRSTUVWXYZ",
    };
    char buf[64];

    for (size_t i = 0; i < sizeof(configs) / sizeof(configs[0]); i++) {
        TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, configs[i]));
        enigma_print_config(&enigma, buf);
        TEST_ASSERT_EQUAL_STRING(configs[i], buf);
    }

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, "I II III|AAA|B|None"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", enigma.plugboard, "Expected None to mean no pairs");
}

void test_enigma_load_custom_reflector(void) {
    const char*     alphabet        = "ZYXWVUTSRQPONMLKJIHGFEDCBA";
    const char*     invalidAlphabet = "ZYXWVUT";
    const char*     reflectorName   = "Custom Reflector";
    EnigmaReflector reflector;

    int             result = enigma_load_custom_reflector(&reflector, alphabet, reflectorName);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(25 - i,
                                      reflector.indices[i],
                                      "Expected reflector index to match config string");
    }
    TEST_ASSERT_EQUAL_STRING_MESSAGE(reflectorName,
                                     reflector.name,
                                     "Expected reflector name to match config string");

    result = enigma_load_custom_reflector(&reflector, invalidAlphabet, reflectorName);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_custom_rotor(void) {
    const char* rotorAlphabet        = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char* invalidRotorAlphabet = "ABCDEFG";
    const char* rotorName            = "Custom Rotor";
    int         rotorNotches[2]      = { 16, 4 };
    EnigmaRotor rotor;

    int result = enigma_load_custom_rotor(&rotor, rotorAlphabet, rotorName, rotorNotches, 2);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(rotorAlphabet[i] - 'A',
                                      rotor.fwd_indices[i],
                                      "Expected forward index to be correct");
        TEST_ASSERT_EQUAL_INT_MESSAGE(i,
                                      rotor.rev_indices[rotor.fwd_indices[i]],
                                      "Expected reverse index to be correct");
    }
    TEST_ASSERT_EQUAL_STRING_MESSAGE(rotorName,
                                     rotor.name,
                                     "Expected reflector name to match config string");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, rotor.notches_count, "Expected notches count to match config");
    TEST_ASSERT_EQUAL_INT_MESSAGE(rotorNotches[0],
                                  rotor.notches[0],
                                  "Expected notches to match config");
    TEST_ASSERT_EQUAL_INT_MESSAGE(rotorNotches[1],
                                  rotor.notches[1],
                                  "Expected notches to match config");

    result = enigma_load_custom_rotor(&rotor, invalidRotorAlphabet, rotorName, rotorNotches, 2);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_custom_rotor_WithInvalidArguments_ChangesNothing(void) {
    const char* alphabet    = "EKMFLGDQVZNTOWYHXUSPAIBRCJ";
    int         notches[3]  = { 16, 4, 1 };
    int         badNotch[1] = { 26 };
    EnigmaRotor rotor;

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS,
                          enigma_load_custom_rotor(&rotor, alphabet, "Mine", notches, 1));
    EnigmaRotor before = rotor;

    TEST_ASSERT_EQUAL_INT(
        ENIGMA_FAILURE,
        enigma_load_custom_rotor(&rotor, "EKMFLGDQVZNTOWYHXUSPAIBRC!", "X", notches, 1));
    TEST_ASSERT_EQUAL_INT(
        ENIGMA_FAILURE,
        enigma_load_custom_rotor(&rotor, "EEMFLGDQVZNTOWYHXUSPAIBRCJ", "X", notches, 1));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_load_custom_rotor(&rotor, alphabet, "X", notches, 3));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_load_custom_rotor(&rotor, alphabet, "X", notches, -1));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_load_custom_rotor(&rotor, alphabet, "X", badNotch, 1));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_custom_rotor(&rotor, alphabet, "X", NULL, 1));
    TEST_ASSERT_EQUAL_MEMORY_MESSAGE(&before, &rotor, sizeof(rotor), "Expected no change");

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_custom_rotor(&rotor, alphabet, "X", NULL, 0));
    TEST_ASSERT_EQUAL_INT(0, rotor.notches_count);
}

void test_enigma_load_custom_reflector_WithoutPairs_ChangesNothing(void) {
    EnigmaReflector reflector;
    TEST_ASSERT_EQUAL_INT(
        ENIGMA_SUCCESS,
        enigma_load_custom_reflector(&reflector, "YRUHQSLDPXNGOKMIEBFZCWVJAT", "Mine"));
    TEST_ASSERT_EQUAL_INT(
        ENIGMA_FAILURE,
        enigma_load_custom_reflector(&reflector, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "X"));
    TEST_ASSERT_EQUAL_STRING("Mine", reflector.name);
    TEST_ASSERT_EQUAL_INT_ARRAY(enigma_UKW_B.indices, reflector.indices, 26);
}

void test_enigma_load_ngrams(void) {
    // Assumes test/data/bigrams.txt contains:
    // 2 500
    // 10 TH
    // 5 CH
    // 1 EA
    // 50 HE
    // 20 AR
    int  charCount = 500;
    char cwd[1024];

    int  result = enigma_load_ngrams(&cfg, get_path("bigrams.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, cfg.n, "Expected n to be 2");
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg.ngrams, "Expected ngrams to be not null");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(10.0f / charCount),
        cfg.ngrams[ENIGMA_BIIDX('T' - 'A', 'H' - 'A')],
        "Expected TH bigram to equal value set in test/data/bigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(5.0f / charCount),
        cfg.ngrams[ENIGMA_BIIDX('C' - 'A', 'H' - 'A')],
        "Expected CH bigram to equal value set in test/data/bigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(1.0f / charCount),
        cfg.ngrams[ENIGMA_BIIDX('E' - 'A', 'A' - 'A')],
        "Expected EA bigram to equal value set in test/data/bigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(50.0f / charCount),
        cfg.ngrams[ENIGMA_BIIDX('H' - 'A', 'E' - 'A')],
        "Expected HE bigram to equal value set in test/data/bigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(20.0f / charCount),
        cfg.ngrams[ENIGMA_BIIDX('A' - 'A', 'R' - 'A')],
        "Expected AR bigram to equal value set in test/data/bigrams.txt");

    free(cfg.ngrams);
}

void test_enigma_load_ngrams_WithTrigrams(void) {
    // Assumes test/data/trigrams.txt contains:
    // 3 500
    // 10 THE
    // 5 CHA
    // 1 EAC
    // 50 HER
    // 20 ART
    int  charCount = 500;
    char cwd[1024];

    int  result = enigma_load_ngrams(&cfg, get_path("trigrams.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cfg.n, "Expected n to be 3");
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg.ngrams, "Expected ngrams to be not null");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(10.0f / charCount),
        cfg.ngrams[ENIGMA_TRIIDX('T' - 'A', 'H' - 'A', 'E' - 'A')],
        "Expected THE trigram to equal value set in test/data/trigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(5.0f / charCount),
        cfg.ngrams[ENIGMA_TRIIDX('C' - 'A', 'H' - 'A', 'A' - 'A')],
        "Expected CHA trigram to equal value set in test/data/trigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(1.0f / charCount),
        cfg.ngrams[ENIGMA_TRIIDX('E' - 'A', 'A' - 'A', 'C' - 'A')],
        "Expected EAC trigram to equal value set in test/data/trigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(50.0f / charCount),
        cfg.ngrams[ENIGMA_TRIIDX('H' - 'A', 'E' - 'A', 'R' - 'A')],
        "Expected HER trigram to equal value set in test/data/trigrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(20.0f / charCount),
        cfg.ngrams[ENIGMA_TRIIDX('A' - 'A', 'R' - 'A', 'T' - 'A')],
        "Expected ART trigram to equal value set in test/data/trigrams.txt");

    free(cfg.ngrams);
}

void test_enigma_load_ngrams_WithQuadgrams(void) {
    // Assumes test/data/quadgrams.txt contains:
    // 4 500
    // 10 THER
    // 5 CHAN
    // 1 EACH
    // 50 HERA
    // 20 ARTI
    int  charCount = 500;
    char cwd[1024];

    int  result = enigma_load_ngrams(&cfg, get_path("quadgrams.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, cfg.n, "Expected n to be 4");
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg.ngrams, "Expected ngrams to be not null");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(10.0f / charCount),
        cfg.ngrams[ENIGMA_QUADIDX('T' - 'A', 'H' - 'A', 'E' - 'A', 'R' - 'A')],
        "Expected THER trigram to equal value set in test/data/quadgrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(5.0f / charCount),
        cfg.ngrams[ENIGMA_QUADIDX('C' - 'A', 'H' - 'A', 'A' - 'A', 'N' - 'A')],
        "Expected CHAN trigram to equal value set in test/data/quadgrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(1.0f / charCount),
        cfg.ngrams[ENIGMA_QUADIDX('E' - 'A', 'A' - 'A', 'C' - 'A', 'H' - 'A')],
        "Expected EACH trigram to equal value set in test/data/quadgrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(50.0f / charCount),
        cfg.ngrams[ENIGMA_QUADIDX('H' - 'A', 'E' - 'A', 'R' - 'A', 'A' - 'A')],
        "Expected HERA trigram to equal value set in test/data/quadgrams.txt");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
        log10f(20.0f / charCount),
        cfg.ngrams[ENIGMA_QUADIDX('A' - 'A', 'R' - 'A', 'T' - 'A', 'I' - 'A')],
        "Expected ARTI trigram to equal value set in test/data/quadgrams.txt");

    free(cfg.ngrams);
}

void test_enigma_load_ngrams_UnseenNgramsScoreBelowSeenOnes(void) {
    memset(&cfg, 0, sizeof(cfg));

    int result = enigma_load_ngrams(&cfg, get_path("trigrams.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(1u << 15, cfg.ngrams_length, "Expected a 32^3 entry table");
    TEST_ASSERT_TRUE_MESSAGE(cfg.ngrams[ENIGMA_TRIIDX('Z' - 'A', 'Z' - 'A', 'Z' - 'A')]
                                 < cfg.ngrams[ENIGMA_TRIIDX('E' - 'A', 'A' - 'A', 'C' - 'A')],
                             "Expected unseen trigram to score below the rarest seen trigram");

    free(cfg.ngrams);
}

void test_enigma_load_ngrams_ReloadReplacesTable(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_ngrams(&cfg, get_path("bigrams.txt")));
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_ngrams(&cfg, get_path("trigrams.txt")));
    TEST_ASSERT_EQUAL_INT(3, cfg.n);
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_ngrams(&cfg, get_path("missing.txt")));
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cfg.n, "Expected a failed load to keep the table");
    free(cfg.ngrams);
}

void test_enigma_load_ngrams_SkipsInvalidLines(void) {
    // test/data/trigrams_with_bad_lines.txt holds THE, CHA and ART, with a zero count, a
    // bigram, a non-ASCII trigram and an over-long line between them.
    memset(&cfg, 0, sizeof(cfg));

    int result = enigma_load_ngrams(&cfg, get_path("trigrams_with_bad_lines.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);

    float unseen = log10f(0.01f / 500.0f);
    TEST_ASSERT_EQUAL_FLOAT(log10f(10.0f / 500.0f),
                            cfg.ngrams[ENIGMA_TRIIDX('T' - 'A', 'H' - 'A', 'E' - 'A')]);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(log10f(5.0f / 500.0f),
                                    cfg.ngrams[ENIGMA_TRIIDX('C' - 'A', 'H' - 'A', 'A' - 'A')],
                                    "Expected loading to continue past the invalid lines");
    TEST_ASSERT_EQUAL_FLOAT(log10f(20.0f / 500.0f),
                            cfg.ngrams[ENIGMA_TRIIDX('A' - 'A', 'R' - 'A', 'T' - 'A')]);
    TEST_ASSERT_EQUAL_FLOAT(unseen, cfg.ngrams[ENIGMA_TRIIDX('Q' - 'A', 'Q' - 'A', 'Q' - 'A')]);
    TEST_ASSERT_EQUAL_FLOAT(unseen, cfg.ngrams[ENIGMA_TRIIDX('X' - 'A', 'Y' - 'A', 'Z' - 'A')]);

    free(cfg.ngrams);
}

void test_enigma_load_ngrams_WherePathIsInvalid(void) {
    int result = enigma_load_ngrams(&cfg, "foo.txt");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_ngrams_WhereFirstLineIsInvalid(void) {
    int result = enigma_load_ngrams(&cfg, get_path("ngrams_invalid_first_line.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_ngrams_WhereNIsInvalid(void) {
    int result = enigma_load_ngrams(&cfg, get_path("ngrams_invalid_n.txt"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_plugboard_config(void) {
    const char* plugboardConfig       = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char* longPlugboardConfig   = "ABCDEFGHIJKLMNOPQRSTUVWXYZA"; // 27 characters
    const char* unevenPlugboardConfig = "ABCDE"; // Odd number of characters

    int         result                = enigma_load_plugboard_config(&enigma, plugboardConfig);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);

    result = enigma_load_plugboard_config(&enigma, longPlugboardConfig);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);

    result = enigma_load_plugboard_config(&enigma, unevenPlugboardConfig);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_plugboard_config_ReplacesLongerPlugboard(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_plugboard_config(&enigma, "ABCDEF"));
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_plugboard_config(&enigma, "gh"));
    TEST_ASSERT_EQUAL_STRING("GH", enigma.plugboard);
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_plugboard_config(&enigma, ""));
    TEST_ASSERT_EQUAL_STRING("", enigma.plugboard);
}

void test_enigma_load_plugboard_config_WithInvalidPairs_ChangesNothing(void) {
    const char* invalid[] = { "ABC", "AA", "ABAC", "ABca", "A1", "AB CD", "AB\xC3\x84" };

    enigma_load_plugboard_config(&enigma, "XY");
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                      enigma_load_plugboard_config(&enigma, invalid[i]),
                                      invalid[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("XY", enigma.plugboard, invalid[i]);
    }
}

void test_enigma_load_reflector_config(void) {
    int result = enigma_load_reflector_config(&enigma, "B");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("B",
                                     enigma.reflector->name,
                                     "Expected reflector to be set to UKW-B");

    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(enigma_reflectors[1]->indices[i],
                                      enigma.reflector->indices[i],
                                      "Expected reflector indices to match");
    }

    result = enigma_load_reflector_config(&enigma, "NonExistentReflector");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_rotor_config(void) {
    int result = enigma_load_rotor_config(&enigma, "I II III");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("I",
                                     enigma.rotors[2]->name,
                                     "Expected rotor to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("II",
                                     enigma.rotors[1]->name,
                                     "Expected rotor to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("III",
                                     enigma.rotors[0]->name,
                                     "Expected rotor to be set properly");

    result = enigma_load_rotor_config(&enigma, "NonExistentRotor");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_rotor_config_WithInvalidRotors_ChangesNothing(void) {
    const char* invalid[]
        = { "",        " ",       "I",           "I II", "I II III IV V", "I I I I I I I I I I I I",
            "I II II", "I II IX", "I II III bad" };

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_rotor_config(&enigma, " v vi  Viii "));
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                      enigma_load_rotor_config(&enigma, invalid[i]),
                                      invalid[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(3, enigma.rotor_count, invalid[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("V", enigma.rotors[2]->name, invalid[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("VI", enigma.rotors[1]->name, invalid[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("VIII", enigma.rotors[0]->name, invalid[i]);
    }
}

void test_enigma_load_ring_settings(void) {
    char buf[64];

    // Letters or numbers, left to right
    const char* inputs[] = { "BUL", "bul", "2 21 12", " 02  21 12 " };
    for (int i = 0; i < 4; i++) {
        enigma_load_config(&enigma, "I II III|AAA|B|None");
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS,
                                      enigma_load_ring_settings(&enigma, inputs[i]),
                                      inputs[i]);
        enigma_print_config(&enigma, buf);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("I II III|AAA|B|None|BUL", buf, inputs[i]);
    }

    const char* invalid[] = { "",          "BU",    "BULL",   "B1L",    "B U L",          "2 21",
                              "2 21 12 1", "0 1 1", "1 1 27", "1 1 2x", "1 1 99999999999" };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                      enigma_load_ring_settings(&enigma, invalid[i]),
                                      invalid[i]);
    }
    enigma_print_config(&enigma, buf);
    TEST_ASSERT_EQUAL_STRING("I II III|AAA|B|None|BUL", buf);

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_ring_settings(NULL, "AAA"));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_ring_settings(&enigma, NULL));
    enigma.rotor_count = 0;
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_ring_settings(&enigma, "AAA"));
}

/* A configuration without ring settings means every ring is at A */
void test_enigma_load_config_RingSettings(void) {
    char        buf[64];
    const char* longest = "Gamma VIII VII VI|ZZZZ|C-thin|ABCDEFGHIJKLMNOPQRSTUVWXYZ|ZZZZ";

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, longest));
    enigma_print_config(&enigma, buf);
    TEST_ASSERT_EQUAL_STRING(longest, buf);

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, "I II III|AAA|B|None"));
    enigma_print_config(&enigma, buf);
    TEST_ASSERT_EQUAL_STRING("I II III|AAA|B|None", buf);

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_load_config(&enigma, "I II III|AAA|B|None|AA"));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_load_config(&enigma, "I II III|AAA|B|None|AAA|AAA"));
}

void test_enigma_load_rotor_positions(void) {
    enigma.rotor_count = 3;

    int result         = enigma_load_rotor_positions(&enigma, "XYZ");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, result, success);
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('X',
                                   enigma.rotor_indices[2] + 'A',
                                   "Expected rotor position to be set properly");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('Y',
                                   enigma.rotor_indices[1] + 'A',
                                   "Expected rotor position to be set properly");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('Z',
                                   enigma.rotor_indices[0] + 'A',
                                   "Expected rotor position to be set properly");

    result = enigma_load_rotor_positions(&enigma, "X1Z");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_load_rotor_positions_WhereEnigmaHasNoRotors(void) {
    enigma.rotor_count = 0;
    int result         = enigma_load_rotor_positions(&enigma, "XYZ");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, result, failure);
}

void test_enigma_print_config(void) {
    char buf[128];

    enigma.rotor_count      = 3;
    enigma.rotors[0]        = enigma_rotors[0];
    enigma.rotor_indices[0] = 0;
    enigma.rotors[1]        = enigma_rotors[1];
    enigma.rotor_indices[1] = 1;
    enigma.rotors[2]        = enigma_rotors[2];
    enigma.rotor_indices[2] = 2;
    enigma.reflector        = enigma_reflectors[1];
    strcpy(enigma.plugboard, "ABCDEF");

    enigma_print_config(&enigma, buf);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("III II I|CBA|B|ABCDEF",
                                     buf,
                                     "Expected configuration string to be printed properly");
}

void test_enigma_print_config_WithFourRotors(void) {
    char buf[128];

    enigma.rotor_count      = 4;
    enigma.rotors[0]        = enigma_rotors[0];
    enigma.rotor_indices[0] = 0;
    enigma.rotors[1]        = enigma_rotors[1];
    enigma.rotor_indices[1] = 1;
    enigma.rotors[2]        = enigma_rotors[2];
    enigma.rotor_indices[2] = 2;
    enigma.rotors[3]        = enigma_rotors[7];
    enigma.rotor_indices[3] = 25;
    enigma.reflector        = enigma_reflectors[1];
    enigma.plugboard[0]     = '\0';

    enigma_print_config(&enigma, buf);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("VIII III II I|ZCBA|B|None",
                                     buf,
                                     "Expected the fourth rotor and position to be printed");
}

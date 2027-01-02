#include "enigma/accessors.h"
#include "enigma/common.h"
#include "enigma/crack.h"
#include "enigma/enigma.h"
#include "enigma/io.h"
#include "enigma/ngram.h"
#include "enigma/reflector.h"
#include "enigma/rotor.h"
#include "enigma/score.h"
#include "unity.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Internal helpers, only visible (non-static) in TEST builds. */
typedef struct {
    float         score;
    int           rotors[ENIGMA_MAX_ROTOR_COUNT];
    int           positions[ENIGMA_MAX_ROTOR_COUNT];
    int           reflector;
    int           greek;
    int           greek_position;
    unsigned char plugs[ENIGMA_ALPHA_SIZE];
} EnigmaCandidate;
typedef struct {
    unsigned char* perm;
    int*           next;
    int*           states;
    int16_t*       hist;
} EnigmaCoarseScratch;
void enigma_all_tables(const EnigmaCrackParams*, const EnigmaCandidate*, int, unsigned char*, int*);
int  enigma_all_state(const int*, int);
float enigma_all_select(float*, int, int);
int   enigma_all_parse_plugs(const char*, unsigned char*);
float enigma_all_coarse_score(
    const EnigmaCrackParams*, EnigmaCoarseScratch*, int, int, unsigned char*);
int   enigma_all_rotor_tuples(int, int (*)[ENIGMA_MAX_ROTOR_COUNT]);
float enigma_all_refine(const EnigmaCrackParams*,
                        float (*)(const EnigmaCrackParams*, const char*),
                        const EnigmaCandidate*,
                        Enigma*,
                        unsigned char*,
                        char*,
                        char*);

#define MAX_STORED_SCORES 10
#define MAX_SCORES        100

EnigmaCrackParams cfg;
EnigmaScoreList   scores;

float             mockScore = 0.0f;
float             storedScores[MAX_STORED_SCORES];
int               scoreIdx        = 0;
const char*       helloWorld      = "HELLOXWORLD";
const char*       alphaText       = "THEXQUICKXBROWNXFOXXJUMPSXOVERXTHEXLAZYXDOG";
const char*       ciphertext      = "DMRFRXHAZUQZNLRUOM";
const char*       shortCiphertext = "DM";

const char*       success         = "Expected success";
const char*       failure         = "Expected failure";

void              setUp(void) {
    srand(time(NULL));
    memset(&cfg, 0, sizeof(EnigmaCrackParams));
    enigma_init_default_config(&cfg.enigma);
    scoreIdx                    = 0;
    cfg.ciphertext              = shortCiphertext;
    cfg.ciphertext_length       = strlen(shortCiphertext);
    cfg.score_list              = &scores;
    cfg.score_list->max_scores  = 100;
    cfg.score_list->score_count = 0;
    cfg.score_list->scores      = calloc(100, sizeof(EnigmaScore));
    memset(storedScores, 0, MAX_STORED_SCORES * sizeof(float));
}

void  tearDown(void) { free(cfg.score_list->scores); }

float mock_score_function(const EnigmaCrackParams* config, const char* plaintext) {
    float score = ((float) rand()) / rand();
    if (scoreIdx < MAX_STORED_SCORES) {
        storedScores[scoreIdx] = score;
        scoreIdx++;
    }

    return score;
}

void test_enigma_crack_params_new(void) {
    EnigmaCrackParams* params = enigma_crack_params_new();
    TEST_ASSERT_NOT_NULL(params);
    enigma_crack_params_free(params);
}

void test_enigma_crack_params_validate_WhereDictionaryExists(void) {
    cfg.dictionary = (EnigmaTrie*) calloc(1, sizeof(EnigmaTrie));
    int ret        = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_DICTIONARY_EXISTS);
    enigma_free_dict(&cfg);
}

void test_enigma_crack_params_validate_WhereDictionaryDoesNotExist(void) {
    cfg.dictionary = NULL;
    int ret        = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_DICTIONARY_EXISTS);
}

void test_enigma_crack_params_validate_WhereNGramsExist(void) {
    cfg.ngrams        = (float*) malloc(sizeof(float));
    cfg.ngrams_length = 1;
    cfg.n             = 2;
    int ret           = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_N_GRAMS_EXIST);
    free(cfg.ngrams);
}

void test_enigma_crack_params_validate_WhereNGramsDoNotExist(void) {
    cfg.ngrams        = NULL;
    cfg.ngrams_length = 1;
    cfg.n             = 1;
    int ret           = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_N_GRAMS_EXIST);

    cfg.ngrams        = (float*) malloc(sizeof(float));
    cfg.ngrams_length = 0;
    cfg.n             = 1;
    ret               = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_N_GRAMS_EXIST);

    cfg.ngrams_length = 1;
    cfg.n             = 1;
    ret               = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_N_GRAMS_EXIST);

    free(cfg.ngrams);
    cfg.ngrams        = NULL;
    cfg.ngrams_length = 1;
    cfg.n             = 3;
    ret               = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_N_GRAMS_EXIST);
}

void test_enigma_crack_params_validate_WhereIOCFrequenciesExist(void) {
    cfg.frequency_offset = 0.1;
    for (int i = 0; i < 26; i++) {
        cfg.frequency_targets[i] = 0.3;
    }
    int ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_IOC_FREQS_EXIST);
}

void test_enigma_crack_params_validate_WhereIOCFrequenciesDoNotExist(void) {
    cfg.frequency_offset = 2.0;
    int ret              = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_IOC_FREQS_EXIST);

    cfg.frequency_offset = 0.5;
    for (int i = 0; i < 26; i++) {
        cfg.frequency_targets[i] = 2.0;
    }
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_IOC_FREQS_EXIST);
}

void test_enigma_crack_params_validate_WhereCiphertextExists(void) {
    cfg.ciphertext        = "HELLO";
    cfg.ciphertext_length = strlen("HELLO");
    int ret               = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_CIPHERTEXT_EXISTS);
}

void test_enigma_crack_params_validate_WhereCiphertextDoesNotExist(void) {
    cfg.ciphertext        = NULL;
    cfg.ciphertext_length = 0;
    int ret               = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_CIPHERTEXT_EXISTS);

    cfg.ciphertext        = "HELLO";
    cfg.ciphertext_length = 0;
    ret                   = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_CIPHERTEXT_EXISTS);

    cfg.ciphertext        = NULL;
    cfg.ciphertext_length = 5;
    ret                   = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_CIPHERTEXT_EXISTS);
}

void test_enigma_crack_params_validate_WhereScoreBoundsExist(void) {
    cfg.min_score = 0.4;
    cfg.max_score = 0.9;
    int ret       = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_SCORE_BOUNDS_EXIST);
}

void test_enigma_crack_params_validate_WhereScoreBoundsDoNotExist(void) {
    cfg.min_score = -1.0;
    cfg.max_score = 1.0;
    int ret       = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_SCORE_BOUNDS_EXIST);

    cfg.min_score = 0.0;
    cfg.max_score = 2.0;
    ret           = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_SCORE_BOUNDS_EXIST);

    cfg.min_score = 0.5;
    cfg.max_score = 0.3;
    ret           = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_SCORE_BOUNDS_EXIST);
}

void test_enigma_crack_params_validate_WhereRotorsAreDefined(void) {
    cfg.enigma.rotor_count = 4;
    for (int i = 0; i < 4; i++) {
        cfg.enigma.rotors[i] = &enigma_rotor_I;
    }
    int ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_ROTORS_DEFINED);
}

void test_enigma_crack_params_validate_WhereRotorsAreNotDefined(void) {
    cfg.enigma.rotor_count = 3;
    for (int i = 0; i < 3; i++) {
        cfg.enigma.rotors[i] = NULL;
    }
    int ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_ROTORS_DEFINED);

    cfg.enigma.rotor_count = 4;
    for (int i = 0; i < 3; i++) {
        cfg.enigma.rotors[i] = &enigma_rotor_I;
    }
    cfg.enigma.rotors[3] = NULL;
    ret                  = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_ROTORS_DEFINED);
}

void test_enigma_crack_params_validate_WhereRotorPositionsAreDefined(void) {
    cfg.enigma.rotor_count = 4;
    for (int i = 0; i < 4; i++) {
        cfg.enigma.rotor_indices[i] = i;
    }
    int ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_ROTOR_POSITIONS_DEFINED);
}

void test_enigma_crack_params_validate_WhereRotorPositionsAreNotDefined(void) {
    cfg.enigma.rotor_count = 3;
    for (int i = 0; i < 3; i++) {
        cfg.enigma.rotor_indices[i] = 26;
    }
    int ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_ROTOR_POSITIONS_DEFINED);

    cfg.enigma.rotor_count = 3;
    for (int i = 0; i < 3; i++) {
        cfg.enigma.rotor_indices[i] = -1;
    }
    ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_ROTOR_POSITIONS_DEFINED);
}

void test_enigma_crack_params_validate_WhereReflectorIsDefined(void) {
    cfg.enigma.reflector = &enigma_UKW_A;
    int ret              = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_REFLECTOR_DEFINED);
}

void test_enigma_crack_params_validate_WhereReflectorIsNotDefined(void) {
    cfg.enigma.reflector = NULL;
    int ret              = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_REFLECTOR_DEFINED);
}

void test_enigma_crack_params_validate_WherePlugboardIsDefined(void) {
    cfg.enigma.plugboard[0] = 1;
    int ret                 = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_NOT_EQUAL(0, ret & ENIGMA_PLUGBOARD_DEFINED);
}

void test_enigma_crack_params_validate_WherePlugboardIsNotDefined(void) {
    for (int i = 0; i < 26; i++) {
        cfg.enigma.plugboard[i] = 0;
    }
    int ret = enigma_crack_params_validate(&cfg);
    TEST_ASSERT_EQUAL(0, ret & ENIGMA_PLUGBOARD_DEFINED);
}

void test_enigma_crack_plugboard_WithValidArguments_WithEmptyPlugboard(void) {
    int ret = enigma_crack_plugboard(&cfg, mock_score_function);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_INT_MESSAGE(2,
                                      strlen(cfg.score_list->scores[i].enigma.plugboard),
                                      "Expected plugboard length to be 2");
        if (i > 0) {
            int cmp = strcmp(cfg.score_list->scores[i].enigma.plugboard,
                             cfg.score_list->scores[i - 1].enigma.plugboard);
            TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(0,
                                              cmp,
                                              "Expected new plugboard setting to be unique");
        }
    }
}

void test_enigma_crack_plugboard_WithValidArguments_WithPopulatedPlugboard(void) {
    const char* plugboard       = "ABCD";
    int         plugboardLength = strlen(plugboard);
    memset(cfg.enigma.plugboard, 0, 26);
    strcpy(cfg.enigma.plugboard, plugboard);

    int ret = enigma_crack_plugboard(&cfg, mock_score_function);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_INT_MESSAGE(plugboardLength + 2,
                                      strlen(cfg.score_list->scores[i].enigma.plugboard),
                                      "Expected plugboard length to be increased by 2");

        for (int j = plugboardLength; j < plugboardLength + 2; j++) {
            char stecker = cfg.score_list->scores[i].enigma.plugboard[j];
            for (char expected = 'A'; expected < 'E'; expected++) {
                TEST_ASSERT_NOT_EQUAL_CHAR_MESSAGE(expected,
                                                   stecker,
                                                   "New plugboard setting should not contain the "
                                                   "same letters as the existing ones");
            }
        }

        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");

        if (i > 0) {
            int cmp = strcmp(cfg.score_list->scores[i].enigma.plugboard,
                             cfg.score_list->scores[i - 1].enigma.plugboard);
            TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(0,
                                              cmp,
                                              "Expected new plugboard setting to be unique");
        }
    }
}
void test_enigma_crack_plugboard_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_plugboard(NULL, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_plugboard(&cfg, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_plugboard(NULL, mock_score_function),
                                  failure);
}

void test_enigma_crack_reflector_WithValidArguments(void) {
    int ret = enigma_crack_reflector(&cfg, mock_score_function);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_INT(scoreIdx, scores.score_count);
    for (int i = 0; i < scores.score_count; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_INT_ARRAY_MESSAGE(cfg.enigma.rotor_indices,
                                            cfg.score_list->scores[i].enigma.rotor_indices,
                                            4,
                                            "Expected rotor indices to remain unchanged");
        if (i < scores.score_count - 1) {
            TEST_ASSERT_NOT_EQUAL_CHAR_MESSAGE(
                cfg.score_list->scores[i].enigma.reflector->name[0],
                cfg.score_list->scores[i + 1].enigma.reflector->name[0],
                "Expected reflector names to be different");
        }
    }
}

void test_enigma_crack_reflector_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_reflector(NULL, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_plugboard(&cfg, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_plugboard(NULL, mock_score_function),
                                  failure);
}

void test_enigma_crack_rotor_WithValidArguments(void) {
    int rot = 2;
    int ret = enigma_crack_rotor(&cfg, rot, mock_score_function);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(scoreIdx,
                                  scores.score_count,
                                  "Expected score count to match stored score count");
    for (int i = 0; i < scores.score_count; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_INT_ARRAY_MESSAGE(cfg.enigma.rotor_indices,
                                            cfg.score_list->scores[i].enigma.rotor_indices,
                                            4,
                                            "Expected rotor indices to match stored rotor indices");

        if (i < scores.score_count - 1) {
            int res = strcmp(cfg.score_list->scores[i].enigma.rotors[rot]->name,
                             cfg.score_list->scores[i + 1].enigma.rotors[rot]->name);
            TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(0, res, "Expected rotor names to be different");
        }
    }
}

void test_enigma_crack_rotor_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_rotor(NULL, 0, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_rotor(&cfg, 0, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor(NULL, 0, mock_score_function),
                                  failure);
}

void test_enigma_crack_rotors_WithValidArguments_WithThreeRotors(void) {
    int ret = enigma_crack_rotors(&cfg, mock_score_function);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_INT_ARRAY_MESSAGE(cfg.enigma.rotor_indices,
                                            cfg.score_list->scores[i].enigma.rotor_indices,
                                            4,
                                            "Expected rotor indices to remain the same");

        int     cmp = 0;
        Enigma* e1  = &cfg.score_list->scores[i].enigma;
        Enigma* e2  = &cfg.score_list->scores[i + 1].enigma;
        for (int i = 0; i < 3; i++) {
            if (e1->rotors[i] == e2->rotors[i]) {
                cmp++;
            }
        }
        TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(3, cmp, "Expected at least one rotor to be different");
    }
}

void test_enigma_crack_rotors_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_rotors(NULL, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_crack_rotors(&cfg, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotors(NULL, mock_score_function),
                                  failure);
}

void test_enigma_crack_rotors_WithValidArguments_WithFourRotors(void) {
    cfg.enigma.rotor_count = 4;
    int ret                = enigma_crack_rotors(&cfg, mock_score_function);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected scores to match stored scores");
        TEST_ASSERT_EQUAL_INT_ARRAY_MESSAGE(cfg.enigma.rotor_indices,
                                            cfg.score_list->scores[i].enigma.rotor_indices,
                                            4,
                                            "Expected rotor indices to remain the same");

        if (i == MAX_STORED_SCORES - 1) {
            continue;
        }
        int     cmp = 0;
        Enigma* e1  = &cfg.score_list->scores[i].enigma;
        Enigma* e2  = &cfg.score_list->scores[i + 1].enigma;
        for (int i = 0; i < 4; i++) {
            if (e1->rotors[i] == e2->rotors[i]) {
                cmp++;
            }
        }
        TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(4, cmp, "Expected at least one rotor to change");
    }
}

void test_enigma_crack_rotor_position_WithValidArguments(void) {
    int rotor = 1;
    int ret   = enigma_crack_rotor_position(&cfg, 1, mock_score_function);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_CHAR_ARRAY_MESSAGE(cfg.enigma.plugboard,
                                             cfg.score_list->scores[i].enigma.plugboard,
                                             27,
                                             "Expected plugboard to match stored plugboard");

        int     cmp = 0;
        Enigma* e1  = &cfg.score_list->scores[i].enigma;
        Enigma* e2  = &cfg.score_list->scores[i + 1].enigma;
        for (int i = 0; i < 3; i++) {
            if (e1->rotor_indices[i] == e2->rotor_indices[i]) {
                cmp++;
            }
        }
        TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(3, cmp, "Expected at least one rotor position to change");
    }
}

void test_enigma_crack_rotor_position_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor_position(NULL, 1, NULL),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor_position(&cfg, 1, NULL),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor_position(NULL, 1, mock_score_function),
                                  failure);
}

void test_enigma_crack_rotor_positions_WithValidArguments_WithThreeRotors(void) {
    int ret = enigma_crack_rotor_positions(&cfg, mock_score_function);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match stored score");
        TEST_ASSERT_EQUAL_CHAR_ARRAY_MESSAGE(cfg.enigma.plugboard,
                                             cfg.score_list->scores[i].enigma.plugboard,
                                             27,
                                             "Expected plugboard to match stored plugboard");

        int     cmp = 0;
        Enigma* e1  = &cfg.score_list->scores[i].enigma;
        Enigma* e2  = &cfg.score_list->scores[i + 1].enigma;
        for (int i = 0; i < 3; i++) {
            if (e1->rotor_indices[i] == e2->rotor_indices[i]) {
                cmp++;
            }
        }
        TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(3, cmp, "Expected at least one rotor position to change");
    }
}

void test_enigma_crack_rotor_positions_WithValidArguments_WithFourRotors(void) {
    cfg.enigma.rotor_count = 4;
    cfg.enigma.rotors[3]   = &enigma_rotor_VI;
    int ret                = enigma_crack_rotor_positions(&cfg, mock_score_function);
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, ret);

    for (int i = 0; i < MAX_STORED_SCORES; i++) {
        TEST_ASSERT_EQUAL_FLOAT_MESSAGE(storedScores[i],
                                        cfg.score_list->scores[i].score,
                                        "Expected score to match");
        TEST_ASSERT_EQUAL_CHAR_ARRAY_MESSAGE(cfg.enigma.plugboard,
                                             cfg.score_list->scores[i].enigma.plugboard,
                                             27,
                                             "Expected plugboard to match");

        if (i == MAX_STORED_SCORES - 1) {
            continue;
        }

        int     cmp = 0;
        Enigma* e1  = &cfg.score_list->scores[i].enigma;
        Enigma* e2  = &cfg.score_list->scores[i + 1].enigma;
        for (int i = 0; i < 4; i++) {
            if (e1->rotor_indices[i] == e2->rotor_indices[i]) {
                cmp++;
            }
        }
        TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(4, cmp, "Expected at least one rotor position to change");
    }
}
void test_enigma_crack_rotor_positions_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor_positions(NULL, NULL),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor_positions(&cfg, NULL),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_crack_rotor_positions(NULL, mock_score_function),
                                  failure);
}

void test_enigma_dict_match_WithMatchingPlaintext_Not_X_Separated(void) {
    const char* plaintext = "HELLOXWORLDXFOOXBAR";
    cfg.ciphertext_length = strlen(plaintext);
    int ret               = enigma_load_dict_s(&cfg,
                                 "BAR\nBAZ\nFOO\nGOODBYE\nHELLO\nTEST\nWORLD",
                                 strlen("BAR\nBAZ\nFOO\nGOODBYE\nHELLO\nTEST\nWORLD"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, "Expected enigma_load_dict_s to succeed");

    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  enigma_dict_match(&cfg, plaintext),
                                  "Expected dictionary to match");

    enigma_free_dict(&cfg);
}

void test_enigma_dict_match_WithMatchingPlaintext_X_Separated(void) {
    const char* plaintext  = "HELLOXWORLDXFOOXBAR";
    cfg.ciphertext_length  = strlen(plaintext);

    const char* dictString = "BAR\nBAZ\nFOO\nGOODBYE\nHELLO\nTEST\nWORLD";

    cfg.flags |= ENIGMA_FLAG_X_SEPARATED;
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS,
                                  enigma_load_dict_s(&cfg, dictString, strlen(dictString)),
                                  "Expected enigma_load_dict_s to succeed");

    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  enigma_dict_match(&cfg, plaintext),
                                  "Expected dictionary to match");

    enigma_free_dict(&cfg);
}

void test_enigma_dict_match_WithNonMatchingPlaintext_X_Separated(void) {
    const char* dictString = "BAR\nBAZ\nEARTH\nFOO\nMARS\nSATURN\nTEST";
    cfg.ciphertext_length  = strlen(helloWorld);
    cfg.flags |= ENIGMA_FLAG_X_SEPARATED;

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS,
                                  enigma_load_dict_s(&cfg, dictString, strlen(dictString)),
                                  "Expected enigma_load_dict_s to succeed");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                  enigma_dict_match(&cfg, helloWorld),
                                  "Expected dictionary not to match");

    enigma_free_dict(&cfg);
}

void test_enigma_dict_match_WithNonMatchingPlaintext_Not_X_Separated(void) {
    const char* dictString = "EARTH\nFOO\nMARS\nSATURN";
    cfg.ciphertext_length  = strlen(helloWorld);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS,
                                  enigma_load_dict_s(&cfg, dictString, strlen(dictString)),
                                  "Expected enigma_load_dict_s to succeed");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                  enigma_dict_match(&cfg, helloWorld),
                                  "Expected dictionary not to match");

    enigma_free_dict(&cfg);
}

void test_enigma_dict_match_WithNullArguments(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_dict_match(NULL, NULL), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_dict_match(&cfg, "HELLO"), failure);
}

void test_enigma_find_potential_indices_WithMatchingPlaintext(void) {
    const char* plaintext  = "HELLO";
    const char* ciphertext = "HLEOASFD";
    int*        indices    = malloc(sizeof(int) * strlen(ciphertext));

    int         ret        = enigma_find_potential_indices(ciphertext, plaintext, indices);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, indices[0], "Expected 2 to be a potential plaintext index");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, indices[1], "Expected 3 to be a potential plaintext index");
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, indices[2], "Expected only 2 potential plaintext indices");
    free(indices);
}

void test_enigma_find_potential_indices_WithNonMatchingPlaintext(void) {
    const char* ciphertext = "GOODBYE";

    int*        indices    = malloc(sizeof(int) * strlen(ciphertext));

    int         ret        = enigma_find_potential_indices(ciphertext, helloWorld, indices);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, indices[0], "Expected no potential plaintext indices");
    free(indices);
}

void test_enigma_freq(void) {
    const char* plaintext = "HELLO";
    float       actual    = enigma_freq(plaintext, strlen(plaintext));
    float       expected  = (2.0) / (5.0 * 4.0);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual, "Expected frequency to match");
}

void test_enigma_freq_WithNullArguments(void) {
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(ENIGMA_FAILURE, enigma_freq(NULL, 0), failure);
}

void test_enigma_letter_freq_WithSufficientPlaintext(void) {
    cfg.ciphertext_length = strlen(alphaText);

    for (int i = 0; i < 26; i++) {
        cfg.frequency_targets[i] = 0.05;
    }
    cfg.frequency_offset = 0.03;

    int actual           = enigma_letter_freq(&cfg, alphaText);

    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(1, actual, "Expected ciphertext frequency to be sufficient");
}

void test_enigma_letter_freq_WithInsufficientPlaintext(void) {
    cfg.ciphertext_length = strlen(alphaText);
    for (int i = 0; i < 26; i++) {
        cfg.frequency_targets[i] = 1.0;
    }
    cfg.frequency_offset = 0.01;

    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0,
                                    enigma_letter_freq(&cfg, alphaText),
                                    "Expected ciphertext frequency to be insufficient");
}

void test_enigma_letter_freq_WithNullArguments(void) {
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(ENIGMA_FAILURE, enigma_letter_freq(&cfg, NULL), failure);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(ENIGMA_FAILURE, enigma_letter_freq(NULL, "HELLO"), failure);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(ENIGMA_FAILURE, enigma_letter_freq(NULL, NULL), failure);
}

void test_enigma_score_append_WithEmptyScoreList(void) {
    Enigma enigma;
    float  score = 0.05;

    enigma_init_default_config(&enigma);
    int ret = enigma_score_append(&cfg, &enigma, helloWorld, score);

    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_INT(1, cfg.score_list->score_count);
    TEST_ASSERT_EQUAL_INT(MAX_SCORES, cfg.score_list->max_scores);
    TEST_ASSERT_EQUAL_FLOAT(score, cfg.score_list->scores[0].score);
    TEST_ASSERT_EQUAL_INT_ARRAY(enigma.rotor_indices,
                                cfg.score_list->scores[0].enigma.rotor_indices,
                                4);
}

void test_enigma_score_append_WithFullScoreList(void) {
    Enigma enigma;
    float  score       = 0.05;
    int    scoreCount  = MAX_SCORES;

    scores.score_count = scoreCount;
    int ret            = enigma_score_append(&cfg, &enigma, helloWorld, score);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(scoreCount + 1,
                                  cfg.score_list->score_count,
                                  "Expected score count to be incremented");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MAX_SCORES * 2,
                                  cfg.score_list->max_scores,
                                  "Expected max scores to be doubled");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(score,
                                    cfg.score_list->scores[scoreCount].score,
                                    "Expected score to be stored");
    TEST_ASSERT_EQUAL_INT_ARRAY_MESSAGE(enigma.rotor_indices,
                                        cfg.score_list->scores[scoreCount].enigma.rotor_indices,
                                        4,
                                        "Expected correct rotor indices to be stored");
}

void test_enigma_score_append_WithPartialScoreList(void) {
    Enigma enigma;
    float  score       = 0.05;
    int    scoreCount  = 5;

    scores.score_count = scoreCount;
    int ret            = enigma_score_append(&cfg, &enigma, helloWorld, score);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_INT_MESSAGE(scoreCount + 1,
                                  cfg.score_list->score_count,
                                  "Expected score count to be incremented");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MAX_SCORES,
                                  cfg.score_list->max_scores,
                                  "Expected max scores to be unchanged");
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(score,
                                    cfg.score_list->scores[scoreCount].score,
                                    "Expected score to be stored");
    TEST_ASSERT_EQUAL_INT_ARRAY_MESSAGE(enigma.rotor_indices,
                                        cfg.score_list->scores[scoreCount].enigma.rotor_indices,
                                        4,
                                        "Expected correct rotor indices to be stored");
}

void test_enigma_score_append_WithNullArguments(void) {
    Enigma enigma;
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_score_append(NULL, NULL, NULL, 0),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_score_append(&cfg, NULL, NULL, 0),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_score_append(&cfg, &enigma, NULL, 0),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_score_append(&cfg, NULL, alphaText, 0),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_score_append(NULL, &enigma, alphaText, 0),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_score_append(NULL, &enigma, NULL, 0),
                                  failure);
}

void test_enigma_score_flags_WithDictionaryMatchFlag_WithMatchingPlaintext(void) {
    cfg.flags = ENIGMA_FLAG_DICTIONARY_MATCH;
    int ret   = enigma_load_dict_s(&cfg, "WORLD\nHELLO", strlen("WORLD\nHELLO"));

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, "Expected enigma_load_dict_s to succeed");

    ret = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FLAG_DICTIONARY_MATCH,
                                  ret & ENIGMA_FLAG_DICTIONARY_MATCH,
                                  "Expected dictionary match flag to be set");
    enigma_free_dict(&cfg);
}

void test_enigma_score_flags_WithDictionaryMatchFlag_WithNonMatchingPlaintext(void) {
    cfg.flags = ENIGMA_FLAG_DICTIONARY_MATCH;
    TEST_ASSERT_EQUAL_INT_MESSAGE(
        ENIGMA_SUCCESS,
        enigma_load_dict_s(&cfg, "WORLD\nGOODBYE", strlen("WORLD\nGOODBYE")),
        "Expected enigma_load_dict_s to succeed");

    int ret = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                  ret & ENIGMA_FLAG_DICTIONARY_MATCH,
                                  "Expected dictionary match flag to not be set");
    enigma_free_dict(&cfg);
}

void test_enigma_score_flags_WithFrequencyFlag_WithMatchingPlaintext(void) {
    cfg.flags            = ENIGMA_FLAG_FREQUENCY;
    cfg.frequency_offset = 0.1;
    for (size_t i = 0; i < strlen(helloWorld); i++) {
        cfg.frequency_targets[helloWorld[i] - 'A'] += 1.0f / strlen(helloWorld);
    }

    int ret = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FLAG_FREQUENCY,
                                  ret & ENIGMA_FLAG_FREQUENCY,
                                  "Expected frequency flag to be set");
}

void test_enigma_score_flags_WithFrequencyFlag_WithNonMatchingPlaintext(void) {
    cfg.flags            = ENIGMA_FLAG_FREQUENCY;
    cfg.frequency_offset = 0.05;

    for (int i = 0; i < 26; i++) {
        cfg.frequency_targets[i] = 1.0;
    }

    int ret = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                  ret & ENIGMA_FLAG_FREQUENCY,
                                  "Expected frequency flag to not be set");
}

void test_enigma_score_flags_WithKnownPlaintextFlag_WithMatchingPlaintext(void) {
    cfg.flags           = ENIGMA_FLAG_KNOWN_PLAINTEXT;
    cfg.known_plaintext = "WORLD";
    int ret             = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FLAG_KNOWN_PLAINTEXT,
                                  ret,
                                  "Expected known plaintext flag to be set");
}

void test_enigma_score_flags_WithKnownPlaintextFlag_WithNonMatchingPlaintext(void) {
    cfg.flags           = ENIGMA_FLAG_KNOWN_PLAINTEXT;
    cfg.known_plaintext = "WORLDS";
    int ret             = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ret, "Expected known plaintext flag to not be set");
}

void test_enigma_score_flags_WithKnownPlaintextFlag_WithNullPlaintext(void) {
    cfg.flags           = ENIGMA_FLAG_KNOWN_PLAINTEXT;
    cfg.known_plaintext = NULL;
    int ret             = enigma_score_flags(&cfg, helloWorld);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, ret, failure);
}

// --- EnigmaCrackParams getter/setter tests ---

void test_enigma_crack_get_enigma(void) {
    Enigma* ptr = &cfg.enigma;
    TEST_ASSERT_EQUAL_PTR(ptr, enigma_crack_get_enigma(&cfg));
}

void test_enigma_crack_get_enigma_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_enigma(NULL));
}

void test_enigma_crack_get_score_list(void) {
    TEST_ASSERT_EQUAL_PTR(&scores, enigma_crack_get_score_list(&cfg));
}

void test_enigma_crack_get_score_list_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_score_list(NULL));
}

void test_enigma_crack_get_dictionary(void) {
    EnigmaTrie* dict = malloc(sizeof(EnigmaTrie));
    cfg.dictionary   = dict;
    TEST_ASSERT_EQUAL_PTR(dict, enigma_crack_get_dictionary(&cfg));
    free(dict);
}

void test_enigma_crack_get_dictionary_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_dictionary(NULL));
}

void test_enigma_crack_get_ngrams(void) {
    float ngrams[3] = { 1, 2, 3 };
    cfg.ngrams      = ngrams;
    TEST_ASSERT_EQUAL_PTR(ngrams, enigma_crack_get_ngrams(&cfg));
}

void test_enigma_crack_get_ngrams_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_ngrams(NULL));
}

void test_enigma_crack_get_n(void) {
    int n = 5;
    cfg.n = n;
    TEST_ASSERT_EQUAL_INT(n, enigma_crack_get_n(&cfg));
}

void test_enigma_crack_get_n_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_get_n(NULL));
}

void test_enigma_crack_get_ngrams_length(void) {
    int len           = 7;
    cfg.ngrams_length = len;
    TEST_ASSERT_EQUAL_INT(len, enigma_crack_get_ngrams_length(&cfg));
}

void test_enigma_crack_get_ngrams_length_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_get_ngrams_length(NULL));
}

void test_enigma_crack_get_ciphertext(void) {
    const char* ciphertext = "ABC";
    cfg.ciphertext         = ciphertext;
    TEST_ASSERT_EQUAL_PTR(ciphertext, enigma_crack_get_ciphertext(&cfg));
}

void test_enigma_crack_get_ciphertext_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_ciphertext(NULL));
}

void test_enigma_crack_get_ciphertext_length(void) {
    int len               = 11;
    cfg.ciphertext_length = len;
    TEST_ASSERT_EQUAL_INT(len, enigma_crack_get_ciphertext_length(&cfg));
}

void test_enigma_crack_get_ciphertext_length_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_get_ciphertext_length(NULL));
}

void test_enigma_crack_get_flags(void) {
    cfg.flags = 123;
    TEST_ASSERT_EQUAL_INT(123, enigma_crack_get_flags(&cfg));
}

void test_enigma_crack_get_flags_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_get_flags(NULL));
}

void test_enigma_crack_get_frequency_targets(void) {
    for (int i = 0; i < 26; i++)
        cfg.frequency_targets[i] = (float) i;
    const float* ptr = enigma_crack_get_frequency_targets(&cfg);
    for (int i = 0; i < 26; i++) {
        TEST_ASSERT_EQUAL_FLOAT((float) i, ptr[i]);
    }
}

void test_enigma_crack_get_frequency_targets_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_frequency_targets(NULL));
}

void test_enigma_crack_get_min_score(void) {
    cfg.min_score = 1.23f;
    TEST_ASSERT_EQUAL_FLOAT(1.23f, enigma_crack_get_min_score(&cfg));
}

void test_enigma_crack_get_min_score_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_FLOAT(-1.0f, enigma_crack_get_min_score(NULL));
}

void test_enigma_crack_get_max_score(void) {
    cfg.max_score = 4.56f;
    TEST_ASSERT_EQUAL_FLOAT(4.56f, enigma_crack_get_max_score(&cfg));
}

void test_enigma_crack_get_max_score_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_FLOAT(-1.0f, enigma_crack_get_max_score(NULL));
}

void test_enigma_crack_get_known_plaintext(void) {
    const char* plaintext = "FOO";
    cfg.known_plaintext   = plaintext;
    TEST_ASSERT_EQUAL_PTR(plaintext, enigma_crack_get_known_plaintext(&cfg));
}

void test_enigma_crack_get_known_plaintext_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_crack_get_known_plaintext(NULL));
}

void test_enigma_crack_get_known_plaintext_length(void) {
    cfg.known_plaintext_length = 8;
    TEST_ASSERT_EQUAL_INT(8, enigma_crack_get_known_plaintext_length(&cfg));
}

void test_enigma_crack_get_known_plaintext_length_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_get_known_plaintext_length(NULL));
}

void test_enigma_crack_set_enigma(void) {
    Enigma enigma;
    int    ret = enigma_crack_set_enigma(&cfg, &enigma);
    TEST_ASSERT_EQUAL_INT(0, ret);
}

void test_enigma_crack_set_enigma_WithInvalidArguments(void) {
    Enigma enigma;
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_enigma(NULL, &enigma));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_enigma(&cfg, NULL));
}

void test_enigma_crack_set_score_list(void) {
    EnigmaCrackParams params; // Need to use a different var here to avoid illegal free()
    EnigmaScoreList   scores;
    int               ret = enigma_crack_set_score_list(&params, &scores);
    TEST_ASSERT_EQUAL_INT(0, ret);
}

void test_enigma_crack_set_score_list_WithInvalidArguments(void) {
    EnigmaScoreList scores;
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_score_list(NULL, &scores));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_score_list(&cfg, NULL));
}

void test_enigma_crack_set_ngrams(void) {
    float ngrams[10] = { 0 };
    int   ret        = enigma_crack_set_ngrams(&cfg, ngrams, 3, 10);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_PTR(ngrams, cfg.ngrams);
    TEST_ASSERT_EQUAL_INT(3, cfg.n);
    TEST_ASSERT_EQUAL_INT(10, cfg.ngrams_length);
}

void test_enigma_crack_set_ngrams_WithInvalidArguments(void) {
    float ngrams[10] = { 0 };
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_ngrams(NULL, ngrams, 3, 10));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_ngrams(&cfg, NULL, 3, 10));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_ngrams(&cfg, ngrams, 1, 10));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_ngrams(&cfg, ngrams, 5, 10));
}

void test_enigma_crack_set_n(void) {
    int ret = enigma_crack_set_n(&cfg, 3);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_INT(3, cfg.n);
}

void test_enigma_crack_set_n_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_n(NULL, 3));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_n(&cfg, 1));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_n(&cfg, 5));
}

void test_enigma_crack_set_dictionary(void) {
    EnigmaTrie* dict = malloc(sizeof(EnigmaTrie));
    int         ret  = enigma_crack_set_dictionary(&cfg, dict);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_PTR(dict, cfg.dictionary);
    free(dict);
}

void test_enigma_crack_set_dictionary_WithInvalidArguments(void) {
    EnigmaTrie* dict = malloc(sizeof(EnigmaTrie));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_set_dictionary(NULL, dict));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_set_dictionary(&cfg, NULL));
    free(dict);
}

void test_enigma_crack_set_ciphertext(void) {
    const char* ciphertext = "ABCDEF";
    int         ret        = enigma_crack_set_ciphertext(&cfg, ciphertext, 6);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_PTR(ciphertext, cfg.ciphertext);
    TEST_ASSERT_EQUAL_INT(6, cfg.ciphertext_length);
}

void test_enigma_crack_set_ciphertext_WithInvalidArguments(void) {
    const char* ciphertext = "ABCDEF";
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_ciphertext(NULL, ciphertext, 6));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_ciphertext(&cfg, NULL, 6));
}

void test_enigma_crack_set_flags(void) {
    int ret = enigma_crack_set_flags(&cfg, 42);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_INT(42, cfg.flags);
}

void test_enigma_crack_set_flags_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_flags(NULL, 42));
}

void test_enigma_crack_set_frequency_targets(void) {
    float targets[26] = { 0 };
    for (int i = 0; i < 26; i++)
        targets[i] = (float) i;
    int ret = enigma_crack_set_frequency_targets(&cfg, targets);
    TEST_ASSERT_EQUAL_INT(0, ret);
    for (int i = 0; i < 26; i++) {
        TEST_ASSERT_EQUAL_FLOAT((float) i, cfg.frequency_targets[i]);
    }
}

void test_enigma_crack_set_frequency_targets_WithInvalidArguments(void) {
    float targets[26] = { 0 };
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_frequency_targets(NULL, targets));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_frequency_targets(&cfg, NULL));
}

void test_enigma_crack_set_min_score(void) {
    int ret = enigma_crack_set_min_score(&cfg, 1.23f);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_FLOAT(1.23f, cfg.min_score);
}

void test_enigma_crack_set_min_score_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_min_score(NULL, 1.23f));
}

void test_enigma_crack_set_max_score(void) {
    float expected = 4.56f;
    int   ret      = enigma_crack_set_max_score(&cfg, expected);
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, ret);
    TEST_ASSERT_EQUAL_FLOAT(expected, cfg.max_score);
}

void test_enigma_crack_set_max_score_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_max_score(NULL, 4.56f));
}

void test_enigma_crack_set_known_plaintext(void) {
    const char* known = "HELLO";
    int         ret   = enigma_crack_set_known_plaintext(&cfg, known, 5);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_PTR(known, cfg.known_plaintext);
    TEST_ASSERT_EQUAL_INT(5, cfg.known_plaintext_length);
}

void test_enigma_crack_set_known_plaintext_WithInvalidArguments(void) {
    const char* known = "HELLO";
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_known_plaintext(NULL, known, 5));
    TEST_ASSERT_EQUAL_INT(-1, enigma_crack_set_known_plaintext(&cfg, NULL, 5));
}

void test_enigma_crack_all_WithInvalidArguments(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(NULL, 10, 13, 1.0f, mock_score_function));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_all(&cfg, 10, 13, 1.0f, NULL));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_all(&cfg, 0, 13, 1.0f, mock_score_function));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(&cfg, 10, -1, 1.0f, mock_score_function));

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(&cfg, 10, 13, 0.0f, mock_score_function));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(&cfg, 10, 13, 1.5f, mock_score_function));

    /* The default ciphertext is only 2 characters long */
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(&cfg, 10, 13, 1.0f, mock_score_function));

    /* Non-letters are rejected */
    cfg.ciphertext        = "HELLO WORLD";
    cfg.ciphertext_length = strlen(cfg.ciphertext);
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(&cfg, 10, 13, 1.0f, mock_score_function));

    /* A starting plugboard that uses a letter twice is rejected */
    cfg.ciphertext        = "HELLOWORLD";
    cfg.ciphertext_length = strlen(cfg.ciphertext);
    strcpy(cfg.enigma.plugboard, "ABAC");
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_all(&cfg, 10, 13, 1.0f, mock_score_function));
}

void test_enigma_all_parse_plugs(void) {
    unsigned char s[ENIGMA_ALPHA_SIZE];

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_all_parse_plugs("", s));
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT(i, s[i]);
    }

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_all_parse_plugs("AZbY", s));
    TEST_ASSERT_EQUAL_INT('Z' - 'A', s[0]);
    TEST_ASSERT_EQUAL_INT(0, s['Z' - 'A']);
    TEST_ASSERT_EQUAL_INT('Y' - 'A', s[1]);
    TEST_ASSERT_EQUAL_INT(1, s['Y' - 'A']);
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT(i, s[s[i]]);
    }

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_all_parse_plugs("ABAC", s));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_all_parse_plugs("ABCB", s));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_all_parse_plugs("AA", s));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_all_parse_plugs("ABC", s));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_all_parse_plugs("A1", s));
}

void test_enigma_all_rotor_tuples(void) {
    int(*tuples)[ENIGMA_MAX_ROTOR_COUNT] = malloc(1680 * sizeof(*tuples));
    TEST_ASSERT_EQUAL_INT(8 * 7 * 6, enigma_all_rotor_tuples(3, tuples));
    TEST_ASSERT_EQUAL_INT(8 * 7 * 6 * 5, enigma_all_rotor_tuples(4, tuples));

    /* Every ordering must use distinct rotors */
    for (int i = 0; i < 1680; i++) {
        for (int a = 0; a < 4; a++) {
            for (int b = a + 1; b < 4; b++) {
                TEST_ASSERT_NOT_EQUAL(tuples[i][a], tuples[i][b]);
            }
        }
    }
    free(tuples);
}

void test_enigma_all_refine_RecoversPlugboard(void) {
    const char* plaintext
        = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOGWHILETHEENEMYADVANCESTOWARDTHEBRIDGEATDAWN"
          "WEHOLDTHENORTHERNPOSITIONANDREQUESTMOREFUELANDAMMUNITIONBEFORENIGHTFALLTHEWEATHER"
          "ISCLEARANDTHEROADSAREOPENREPORTBACKASSOONASTHEPATROLRETURNSFROMTHEVILLAGE";
    const size_t length = strlen(plaintext);

    /* Truth: rotors/reflector/positions of the default machine, with a 6-pair plugboard */
    Enigma truth;
    enigma_init_default_config(&truth);
    truth.rotor_indices[0] = 3;
    truth.rotor_indices[1] = 17;
    truth.rotor_indices[2] = 9;
    strcpy(truth.plugboard, "ESCIDPOUMGVH");

    char   ciphertext[512];
    Enigma encoder = truth;
    enigma_encode_string(&encoder, plaintext, ciphertext, (int) length);

    /* Trigram table built from the plaintext itself, with a low floor for unseen trigrams */
    float* table = malloc((1u << 15) * sizeof(float));
    for (int i = 0; i < (1 << 15); i++) {
        table[i] = -8.0f;
    }
    for (size_t i = 0; i + 2 < length; i++) {
        table[ENIGMA_TRIIDX(plaintext[i] - 'A', plaintext[i + 1] - 'A', plaintext[i + 2] - 'A')]
            = -1.0f;
    }

    cfg.ciphertext          = ciphertext;
    cfg.ciphertext_length   = length;
    cfg.ngrams              = table;
    cfg.ngrams_length       = 1u << 15;
    cfg.n                   = 3;
    cfg.enigma.plugboard[0] = '\0';

    EnigmaCandidate cand;
    memset(&cand, 0, sizeof(cand));
    cand.greek = -1;
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        cand.plugs[i] = (unsigned char) i;
    }
    for (int i = 0; i < truth.rotor_count; i++) {
        for (int r = 0; r < ENIGMA_ROTOR_COUNT; r++) {
            if (!strcmp(enigma_rotors[r]->name, truth.rotors[i]->name)) {
                cand.rotors[i] = r;
            }
        }
        cand.positions[i] = truth.rotor_indices[i];
    }
    for (int r = 0; r < ENIGMA_REFLECTOR_COUNT; r++) {
        if (!strcmp(enigma_reflectors[r]->name, truth.reflector->name)) {
            cand.reflector = r;
        }
    }

    unsigned char* core = malloc(length * ENIGMA_ALPHA_SIZE);
    char*          buf  = malloc(length + 1);
    char*          in   = malloc(length + 1);
    Enigma         recovered;
    float score = enigma_all_refine(&cfg, enigma_trigram_score, &cand, &recovered, core, buf, in);

    char  decrypted[512];
    enigma_encode_string(&recovered, ciphertext, decrypted, (int) length);
    decrypted[length] = '\0';
    TEST_ASSERT_EQUAL_STRING(plaintext, decrypted);
    TEST_ASSERT_EQUAL_INT(strlen(truth.plugboard), strlen(recovered.plugboard));
    TEST_ASSERT_TRUE(score < 0.0f);

    free(core);
    free(buf);
    free(in);
    free(table);
    cfg.ngrams = NULL;
}

/* Encrypt `plaintext` with the default machine at the given positions and plugboard. */
static void
encrypt_default(const char* plaintext, const int* positions, const char* plugboard, char* out) {
    Enigma e;
    enigma_init_default_config(&e);
    for (int i = 0; i < 3; i++) {
        e.rotor_indices[i] = positions[i];
    }
    strcpy(e.plugboard, plugboard);
    enigma_encode_string(&e, plaintext, out, (int) strlen(plaintext));
}

void test_enigma_all_coarse_score_ClimbFindsHeavilyPluggedSetting(void) {
    const char* plaintext
        = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOGWHILETHEENEMYADVANCESTOWARDTHEBRIDGEATDAWN"
          "WEHOLDTHENORTHERNPOSITIONANDREQUESTMOREFUELANDAMMUNITIONBEFORENIGHTFALLTHEWEATHER"
          "ISCLEARANDTHEROADSAREOPENREPORTBACKASSOONASTHEPATROLRETURNSFROMTHEVILLAGE";
    const int    truth[3] = { 3, 17, 9 };
    const size_t length   = strlen(plaintext);
    char         ciphertext[512];
    encrypt_default(plaintext, truth, "ABCDEFGHIJKLMNOPQRST", ciphertext);

    cfg.ciphertext        = ciphertext;
    cfg.ciphertext_length = length;

    EnigmaCandidate cand;
    memset(&cand, 0, sizeof(cand));
    cand.greek = -1;
    for (int i = 0; i < 3; i++) {
        for (int r = 0; r < ENIGMA_ROTOR_COUNT; r++) {
            if (!strcmp(enigma_rotors[r]->name, cfg.enigma.rotors[i]->name)) {
                cand.rotors[i] = r;
            }
        }
    }
    for (int r = 0; r < ENIGMA_REFLECTOR_COUNT; r++) {
        if (!strcmp(enigma_reflectors[r]->name, cfg.enigma.reflector->name)) {
            cand.reflector = r;
        }
    }

    EnigmaCoarseScratch sc;
    sc.perm   = malloc(17576 * ENIGMA_ALPHA_SIZE);
    sc.next   = malloc(17576 * sizeof(int));
    sc.states = malloc(length * sizeof(int));
    sc.hist   = malloc(ENIGMA_ALPHA_SIZE * ENIGMA_ALPHA_SIZE * 32 * sizeof(int16_t));
    enigma_all_tables(&cfg, &cand, 17576, sc.perm, sc.next);

    /* The incremental IOC with no climb must match a direct computation */
    unsigned char plugs[ENIGMA_ALPHA_SIZE];
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        plugs[i] = (unsigned char) i;
    }
    int    start = enigma_all_state(truth, 3);
    float  plain = enigma_all_coarse_score(&cfg, &sc, start, 0, plugs);
    Enigma direct;
    enigma_init_default_config(&direct);
    for (int i = 0; i < 3; i++) {
        direct.rotor_indices[i] = truth[i];
    }
    direct.plugboard[0] = '\0';
    char decrypted[512];
    enigma_encode_string(&direct, ciphertext, decrypted, (int) length);
    int counts[26] = { 0 };
    for (size_t i = 0; i < length; i++) {
        counts[decrypted[i] - 'A']++;
    }
    long total = 0;
    for (int i = 0; i < 26; i++) {
        total += (long) counts[i] * (counts[i] - 1);
    }
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, (float) total / (float) (length * (length - 1)), plain);

    /* 10 plug pairs: compare the truth's rank among every 7th start, with and without the climb */
    float truthScore = enigma_all_coarse_score(&cfg, &sc, start, 13, plugs);
    int   better     = 0;
    for (int s = 0; s < 17576; s += 7) {
        unsigned char p[ENIGMA_ALPHA_SIZE];
        for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
            p[i] = (unsigned char) i;
        }
        if (s != start && enigma_all_coarse_score(&cfg, &sc, s, 13, p) >= truthScore) {
            better++;
        }
    }
    int baseBetter = 0;
    for (int s = 0; s < 17576; s += 7) {
        unsigned char p[ENIGMA_ALPHA_SIZE];
        for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
            p[i] = (unsigned char) i;
        }
        if (s != start && enigma_all_coarse_score(&cfg, &sc, s, 0, p) >= plain) {
            baseBetter++;
        }
    }
    /* Without the climb the truth is lost in noise; with it, it is at the very top */
    TEST_ASSERT_GREATER_THAN_INT(500, baseBetter);
    TEST_ASSERT_LESS_OR_EQUAL_INT(3, better);

    free(sc.perm);
    free(sc.next);
    free(sc.states);
    free(sc.hist);
}

void test_enigma_all_select(void) {
    float v[] = { 0.3f, 0.9f, 0.1f, 0.7f, 0.5f, 0.2f, 0.8f };
    TEST_ASSERT_EQUAL_FLOAT(0.9f, enigma_all_select(v, 7, 0));
    float w[] = { 0.3f, 0.9f, 0.1f, 0.7f, 0.5f, 0.2f, 0.8f };
    TEST_ASSERT_EQUAL_FLOAT(0.5f, enigma_all_select(w, 7, 3));
    float x[] = { 0.3f, 0.9f, 0.1f, 0.7f, 0.5f, 0.2f, 0.8f };
    TEST_ASSERT_EQUAL_FLOAT(0.1f, enigma_all_select(x, 7, 6));
    float y[] = { 0.4f, 0.4f, 0.4f, 0.4f };
    TEST_ASSERT_EQUAL_FLOAT(0.4f, enigma_all_select(y, 4, 2));
}

/* --- Audit regressions --- */

static const char* longPlaintext
    = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOGWHILETHEENEMYADVANCESTOWARDTHEBRIDGEATDAWN"
      "WEHOLDTHENORTHERNPOSITIONANDREQUESTMOREFUELANDAMMUNITIONBEFORENIGHTFALLTHEWEATHER"
      "ISCLEARANDTHEROADSAREOPENREPORTBACKASSOONASTHEPATROLRETURNSFROMTHEVILLAGE";

/* A trigram table built from the plaintext itself, with a low floor for unseen trigrams */
static float* plaintext_trigrams(const char* plaintext) {
    float* table = malloc((1u << 15) * sizeof(float));
    for (int i = 0; i < (1 << 15); i++) {
        table[i] = -8.0f;
    }
    for (size_t i = 0; i + 2 < strlen(plaintext); i++) {
        table[ENIGMA_TRIIDX(plaintext[i] - 'A', plaintext[i + 1] - 'A', plaintext[i + 2] - 'A')]
            = -1.0f;
    }
    return table;
}

/* Run a joint search with the rotor order and reflector fixed, and check the best result */
static void check_joint_search(const char* key, int plugMoves, float climbShare, int candidates) {
    const size_t length = strlen(longPlaintext);
    Enigma       truth;
    char         ciphertext[512];
    char         expected[64];
    char         found[64];

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&truth, key));
    Enigma encoder = truth;
    enigma_encode_string(&encoder, longPlaintext, ciphertext, (int) length);
    enigma_print_config(&truth, expected);

    cfg.ciphertext          = ciphertext;
    cfg.ciphertext_length   = length;
    cfg.ngrams              = plaintext_trigrams(longPlaintext);
    cfg.ngrams_length       = 1u << 15;
    cfg.n                   = 3;
    cfg.enigma              = truth;
    cfg.enigma.plugboard[0] = '\0';
    for (int i = 0; i < truth.rotor_count; i++) {
        cfg.enigma.rotor_indices[i] = 0; // the positions are what is searched
    }
    cfg.fixed = ENIGMA_ROTORS_DEFINED | ENIGMA_REFLECTOR_DEFINED;

    TEST_ASSERT_EQUAL_INT(
        ENIGMA_SUCCESS,
        enigma_crack_all(&cfg, candidates, plugMoves, climbShare, enigma_trigram_score));
    TEST_ASSERT_TRUE(cfg.score_list->score_count > 0);
    enigma_print_config(&cfg.score_list->scores[0].enigma, found);
    TEST_ASSERT_EQUAL_STRING(expected, found);
    for (int i = 0; i < cfg.score_list->score_count; i++) {
        const Enigma* e = &cfg.score_list->scores[i].enigma;
        TEST_ASSERT_TRUE_MESSAGE(e->reflector == truth.reflector, "Expected the fixed reflector");
        for (int r = 0; r < truth.rotor_count; r++) {
            TEST_ASSERT_TRUE_MESSAGE(e->rotors[r] == truth.rotors[r], "Expected the fixed rotors");
        }
    }

    free(cfg.ngrams);
    cfg.ngrams = NULL;
}

void test_enigma_crack_all_FindsThreeRotorKey(void) {
    check_joint_search("II V III|KDQ|C|AFBUCIDPGM", 13, 0.05f, 20);
}

void test_enigma_crack_all_FindsM4Key(void) {
    // The Greek wheel's position is searched along with the three moving rotors'
    check_joint_search("Beta II IV I|XKDQ|B-thin|AFBU", 0, 1.0f, 30);
}

void test_enigma_crack_all_WithUnusableFixedSettings(void) {
    cfg.ciphertext        = ciphertext;
    cfg.ciphertext_length = strlen(ciphertext);
    cfg.fixed             = ENIGMA_ROTORS_DEFINED;
    cfg.enigma.rotors[1]  = cfg.enigma.rotors[0];
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_all(&cfg, 5, 0, 1.0f, enigma_trigram_score));
}

void test_enigma_all_tables_MatchesM4(void) {
    Enigma m4;
    enigma_load_config(&m4, "Gamma VI VII VIII|QABC|C-thin|None");
    cfg.enigma = m4;

    EnigmaCandidate c;
    memset(&c, 0, sizeof(c));
    c.rotors[0]               = 7; // VIII is the right-most rotor
    c.rotors[1]               = 6;
    c.rotors[2]               = 5;
    c.greek                   = 1; // Gamma
    c.greek_position          = 'Q' - 'A';
    c.reflector               = 1; // C-thin

    int            stateCount = 26 * 26 * 26;
    unsigned char* perm       = malloc((size_t) stateCount * 26);
    int*           next       = malloc((size_t) stateCount * sizeof(int));
    enigma_all_tables(&cfg, &c, stateCount, perm, next);

    // Follow the table from ABC and compare with the real machine for 200 key presses
    int    pos[3] = { 'C' - 'A', 'B' - 'A', 'A' - 'A' };
    int    state  = enigma_all_state(pos, 3);
    Enigma e      = m4;
    for (int i = 0; i < 200; i++) {
        int    x   = (i * 7) % 26;
        Enigma key = e;
        char   out = enigma_encode(&e, 'A' + x);
        (void) key;
        TEST_ASSERT_EQUAL_INT(out - 'A', perm[state * 26 + x]);
        state = next[state];
    }
    free(perm);
    free(next);
}

void test_enigma_crack_rotor_WithM4_TriesGreekWheels(void) {
    enigma_load_config(&cfg.enigma, "Beta I II III|AAAA|B-thin|None");
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_crack_rotor(&cfg, 3, mock_score_function));
    TEST_ASSERT_EQUAL_INT(2, cfg.score_list->score_count);
    TEST_ASSERT_EQUAL_STRING("Beta", cfg.score_list->scores[0].enigma.rotors[3]->name);
    TEST_ASSERT_EQUAL_STRING("Gamma", cfg.score_list->scores[1].enigma.rotors[3]->name);
}

void test_enigma_crack_rotor_SkipsRotorsInUse(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_crack_rotor(&cfg, 0, mock_score_function));
    TEST_ASSERT_EQUAL_INT(ENIGMA_ROTOR_COUNT - 2, cfg.score_list->score_count);
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_rotor(&cfg, 3, mock_score_function));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_rotor(&cfg, -1, mock_score_function));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE,
                          enigma_crack_rotor_position(&cfg, 3, mock_score_function));
}

void test_enigma_crack_reflector_WithM4_TriesThinReflectors(void) {
    enigma_load_config(&cfg.enigma, "Gamma I II III|AAAA|C-thin|None");
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_crack_reflector(&cfg, mock_score_function));
    TEST_ASSERT_EQUAL_INT(2, cfg.score_list->score_count);
    TEST_ASSERT_EQUAL_STRING("B-thin", cfg.score_list->scores[0].enigma.reflector->name);
}

void test_enigma_crack_rotors_WithM4(void) {
    enigma_load_config(&cfg.enigma, "Gamma I II III|AAAA|C-thin|None");
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_crack_rotors(&cfg, mock_score_function));
    TEST_ASSERT_EQUAL_INT(8 * 7 * 6 * 2, cfg.score_list->score_count);
    for (int i = 0; i < cfg.score_list->score_count; i++) {
        TEST_ASSERT_TRUE(enigma_is_greek_rotor(cfg.score_list->scores[i].enigma.rotors[3]));
    }
}

void test_enigma_crack_plugboard_TriesEachPairOnce(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_crack_plugboard(&cfg, mock_score_function));
    TEST_ASSERT_EQUAL_INT(26 * 25 / 2, cfg.score_list->score_count);
    for (int i = 0; i < cfg.score_list->score_count; i++) {
        const char* p = cfg.score_list->scores[i].enigma.plugboard;
        TEST_ASSERT_TRUE(p[0] < p[1]);
    }
}

void test_enigma_crack_plugboard_WithLowercasePlugs(void) {
    strcpy(cfg.enigma.plugboard, "ab");
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_crack_plugboard(&cfg, mock_score_function));
    TEST_ASSERT_EQUAL_INT(24 * 23 / 2, cfg.score_list->score_count);
    TEST_ASSERT_EQUAL_STRING_LEN("AB", cfg.score_list->scores[0].enigma.plugboard, 2);
}

void test_enigma_crackers_RejectInvalidCiphertext(void) {
    cfg.ciphertext        = "AB CD";
    cfg.ciphertext_length = 5;
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_reflector(&cfg, mock_score_function));
    cfg.score_list = NULL;
    cfg.ciphertext = "ABCDE";
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_crack_reflector(&cfg, mock_score_function));
    cfg.score_list = &scores;
}

void test_enigma_free_dict_Twice(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_dict_s(&cfg, "HELLO\nWORLD", 11));
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_free_dict(&cfg));
    TEST_ASSERT_NULL(cfg.dictionary);
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_free_dict(&cfg));
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_dict_s(&cfg, "FOO", 3));
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_free_dict(&cfg));
    TEST_ASSERT_EQUAL_INT(0, cfg.flags & ENIGMA_FLAG_DICTIONARY_MATCH);
}

void test_enigma_dict_match_EdgeCases(void) {
    const char* dict = "AB\nBC\nCD\nHELLO\nHELL\n123\n";
    enigma_load_dict_s(&cfg, dict, strlen(dict));
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cfg.dictionary->value, "A line with no letters is no word");
    TEST_ASSERT_EQUAL_INT(0, enigma_dict_match(&cfg, "ABC")); // AB and BC overlap
    TEST_ASSERT_EQUAL_INT(1, enigma_dict_match(&cfg, "AB CD"));
    TEST_ASSERT_EQUAL_INT(0, enigma_dict_match(&cfg, "HELLO")); // not HELL and HELLO
    TEST_ASSERT_EQUAL_INT(1, enigma_dict_match(&cfg, "HELLOHELL"));
    cfg.flags |= ENIGMA_FLAG_X_SEPARATED;
    TEST_ASSERT_EQUAL_INT(0, enigma_dict_match(&cfg, "QQXXXXZZ")); // "123" is not a word
    TEST_ASSERT_EQUAL_INT(1, enigma_dict_match(&cfg, "AB.CDXQ"));
    TEST_ASSERT_EQUAL_INT(0, enigma_dict_match(&cfg, "ABCD"));
    enigma_free_dict(&cfg);
}

void test_scoring_WithShortOrNonLetterInput(void) {
    float* table          = calloc(1u << 20, sizeof(float));
    cfg.ngrams            = table;
    cfg.ciphertext_length = 1;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, enigma_quadgram_score(&cfg, "A"));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, enigma_trigram_score(&cfg, "A"));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, enigma_bigram_score(&cfg, "A"));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, enigma_freq("A", 1));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, enigma_freq("  ", 2));
    free(table);
    cfg.ngrams            = NULL;

    cfg.ciphertext_length = 4;
    TEST_ASSERT_EQUAL_INT(0, enigma_letter_freq(&cfg, "    "));
    TEST_ASSERT_TRUE(enigma_letter_freq(&cfg, "AB C") >= 0);
}

void test_enigma_score_append_GrowsFromEmptyList(void) {
    Enigma          e = cfg.enigma;
    EnigmaScoreList empty;
    memset(&empty, 0, sizeof(empty));
    cfg.score_list = &empty;
    for (int i = 0; i < 40; i++) {
        TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_score_append(&cfg, &e, "ABC", (float) i));
    }
    TEST_ASSERT_EQUAL_INT(40, empty.score_count);
    TEST_ASSERT_EQUAL_FLOAT(39.0f, empty.scores[39].score);
    free(empty.scores);

    cfg.score_list = NULL;
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_score_append(&cfg, &e, "ABC", 1.0f));
    cfg.score_list = &scores;
}

void test_enigma_crack_params_new_and_free(void) {
    EnigmaCrackParams* params = enigma_crack_params_new();
    TEST_ASSERT_NOT_NULL(params);
    TEST_ASSERT_NOT_NULL(params->score_list);
    TEST_ASSERT_NULL(params->dictionary);
    TEST_ASSERT_EQUAL_INT(0, enigma_crack_params_validate(params) & ENIGMA_DICTIONARY_EXISTS);
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_validate_config(&params->enigma));
    enigma_load_dict_s(params, "WORD", 4);
    Enigma e = params->enigma;
    enigma_score_append(params, &e, "WORD", 1.0f);
    enigma_crack_params_free(params);
    enigma_crack_params_free(NULL);
}

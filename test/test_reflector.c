#include "enigma/accessors.h"
#include "enigma/reflector.h"
#include "unity.h"

#include <stdlib.h>

#include "enigma/reflector.h"
#include "unity.h"
#include <stdlib.h>
#include <string.h>

const char* success = "Expected success";
const char* failure = "Expected failure";

void        setUp(void) {}
void        tearDown(void) {}

void        test_enigma_reflector_generate_indices_WithValidArguments(void) {
    EnigmaReflector reflector;
    const char*     alphabet = "EJMZALYXVBWFCRQUONTSPIKHGD";
    int             ret      = enigma_reflector_generate_indices(&reflector, alphabet);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    for (int i = 0; i < 26; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(alphabet[i] - 'A',
                                      reflector.indices[i],
                                      "Expected index to match alphabet");
    }
}

void test_enigma_reflector_generate_indices_MatchesBuiltInReflectors(void) {
    const char*            alphabets[] = { "EJMZALYXVBWFCRQUONTSPIKHGD",
                                "YRUHQSLDPXNGOKMIEBFZCWVJAT",
                                "FVPJIAOYEDRZXWGCTKUQSBNMHL",
                                "ENKQAUYWJICOPBLMDXZVFTHRGS",
                                "RDOBJNTKVEHMLFCWZAXGYIPSUQ" };
    const EnigmaReflector* builtIn[]
        = { &enigma_UKW_A, &enigma_UKW_B, &enigma_UKW_C, &enigma_UKW_B_thin, &enigma_UKW_C_thin };
    EnigmaReflector reflector;
    for (int i = 0; i < 5; i++) {
        TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS,
                              enigma_reflector_generate_indices(&reflector, alphabets[i]));
        TEST_ASSERT_EQUAL_INT_ARRAY(builtIn[i]->indices, reflector.indices, 26);
    }
}

void test_enigma_reflector_generate_indices_WithoutPairs_ChangesNothing(void) {
    const char* invalid[] = {
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ", // every letter to itself
        "BCDEFGHIJKLMNOPQRSTUVWXYZA", // a permutation, but not pairs
        "EJMZALYXVBWFCRQUONTSPIKHGE", // E twice
        "EJMZALYXVBWFCRQUONTSPIKHG?",
    };
    EnigmaReflector reflector;
    enigma_reflector_generate_indices(&reflector, "YRUHQSLDPXNGOKMIEBFZCWVJAT");
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                      enigma_reflector_generate_indices(&reflector, invalid[i]),
                                      invalid[i]);
        TEST_ASSERT_EQUAL_INT_ARRAY(enigma_UKW_B.indices, reflector.indices, 26);
    }
}

void test_enigma_reflector_generate_indices_WithInvalidArguments(void) {
    EnigmaReflector reflector;
    const char*     alphabet = "EJMZALYXVBWFCRQUONTSPIKHGD";
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_reflector_generate_indices(NULL, alphabet),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_reflector_generate_indices(&reflector, NULL),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_reflector_generate_indices(&reflector, "SHORT"),
                                  failure);
}

// --- enigma_reflector_t getter/setter tests ---

void test_enigma_reflector_get_name(void) {
    EnigmaReflector reflector;
    reflector.name   = "TestReflector";
    const char* name = enigma_reflector_get_name(&reflector);
    TEST_ASSERT_EQUAL_STRING("TestReflector", name);
}

void test_enigma_reflector_get_name_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_reflector_get_name(NULL));
}

void test_enigma_reflector_get_indices(void) {
    EnigmaReflector reflector;
    for (int i = 0; i < 26; i++)
        reflector.indices[i] = i;
    const int* indices = enigma_reflector_get_indices(&reflector);
    for (int i = 0; i < 26; i++) {
        TEST_ASSERT_EQUAL_INT(i, indices[i]);
    }
}

void test_enigma_reflector_get_indices_WithInvalidArguments(void) {
    TEST_ASSERT_NULL(enigma_reflector_get_indices(NULL));
}

void test_enigma_reflector_set_name(void) {
    EnigmaReflector reflector;
    reflector.name = NULL;
    int ret        = enigma_reflector_set_name(&reflector, "MyReflector");
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_NOT_NULL(reflector.name);
    TEST_ASSERT_EQUAL_STRING("MyReflector", reflector.name);
    free((void*) reflector.name);
}

void test_enigma_reflector_set_name_WithInvalidArguments(void) {
    EnigmaReflector reflector;
    TEST_ASSERT_EQUAL_INT(-1, enigma_reflector_set_name(NULL, "MyReflector"));
    TEST_ASSERT_EQUAL_INT(-1, enigma_reflector_set_name(&reflector, NULL));
}

void test_enigma_reflector_set_indices(void) {
    EnigmaReflector reflector;
    int             indices[26];
    for (int i = 0; i < 26; i++)
        indices[i] = 25 - i;
    int ret = enigma_reflector_set_indices(&reflector, indices);
    TEST_ASSERT_EQUAL_INT(0, ret);
    for (int i = 0; i < 26; i++) {
        TEST_ASSERT_EQUAL_INT(25 - i, reflector.indices[i]);
    }
}

void test_enigma_reflector_set_indices_WithInvalidArguments(void) {
    EnigmaReflector reflector;
    int             indices[26] = { 0 };
    TEST_ASSERT_EQUAL_INT(-1, enigma_reflector_set_indices(NULL, indices));
    TEST_ASSERT_EQUAL_INT(-1, enigma_reflector_set_indices(&reflector, NULL));
}

void test_enigma_reflectors_AreFixedPointFreeInvolutions(void) {
    /* Encryption is only reversible if every reflector swaps letters in pairs */
    for (int r = 0; r < ENIGMA_REFLECTOR_COUNT; r++) {
        const int* idx = enigma_reflectors[r]->indices;
        for (int i = 0; i < 26; i++) {
            TEST_ASSERT_TRUE_MESSAGE(idx[i] >= 0 && idx[i] < 26, enigma_reflectors[r]->name);
            TEST_ASSERT_NOT_EQUAL_MESSAGE(i, idx[i], enigma_reflectors[r]->name);
            TEST_ASSERT_EQUAL_INT_MESSAGE(i, idx[idx[i]], enigma_reflectors[r]->name);
        }
    }
}

void test_enigma_reflectors_MatchDocumentedWiring(void) {
    const char* wiring[] = { "EJMZALYXVBWFCRQUONTSPIKHGD",
                             "YRUHQSLDPXNGOKMIEBFZCWVJAT",
                             "FVPJIAOYEDRZXWGCTKUQSBNMHL" };
    for (int r = 0; r < ENIGMA_REFLECTOR_COUNT; r++) {
        for (int i = 0; i < 26; i++) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(wiring[r][i] - 'A',
                                          enigma_reflectors[r]->indices[i],
                                          enigma_reflectors[r]->name);
        }
    }
}

#include "enigma/accessors.h"
#include "enigma/common.h"
#include "enigma/enigma.h"
#include "enigma/io.h"
#include "enigma/reflector.h"
#include "enigma/rotor.h"
#include "unity.h"

#include <stdlib.h>
#include <string.h>

extern void enigma_rotate(int*);
extern void enigma_rotate_rotors(Enigma*);
extern int  enigma_rotor_pass_forward(const EnigmaRotor*, int, int);
extern int  enigma_rotor_pass_reverse(const EnigmaRotor*, int, int);
extern char enigma_substitute(const char*, char);

Enigma      enigma;
const char* success = "Expected success";
const char* failure = "Expected failure";

void        setUp(void) {
    memset(&enigma, 0, sizeof(enigma));
    srand(1);
    enigma_init_random_config(&enigma);
}

void test_enigma_encode(void) {
    int  idx     = enigma.rotor_indices[0];

    char encoded = enigma_encode(&enigma, 'A');
    TEST_ASSERT_TRUE_MESSAGE(encoded >= 'A' && encoded <= 'Z',
                             "Expected encoded character to be an uppercase letter");
    TEST_ASSERT_NOT_EQUAL_MESSAGE('A',
                                  encoded,
                                  "Expected encoded character to not match the input character");
    TEST_ASSERT_EQUAL_INT_MESSAGE(idx + 1 >= ENIGMA_ALPHA_SIZE ? 0 : idx + 1,
                                  enigma.rotor_indices[0],
                                  "Expected rotor index to be incremented");
}

void test_enigma_encode_WithNullEnigma(void) {
    char encoded = enigma_encode(NULL, 'A');
    TEST_ASSERT_EQUAL_CHAR(ENIGMA_FAILURE, encoded);
}

void test_enigma_encode_WithInvalidCharacter(void) {
    char encoded = enigma_encode(NULL, '!');
    TEST_ASSERT_EQUAL_CHAR(ENIGMA_FAILURE, encoded);
}

void test_enigma_encode_string(void) {
    const char* input     = "HELLO";
    char        output[6] = { 0 };

    enigma_init_default_config(&enigma);
    int ret = enigma_encode_string(&enigma, input, output, strlen(input));

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ILBDA", output, "Expected encoded string to match");
}

/* Expected text comes from an independent model, not from this library. */
void test_enigma_encode_string_MatchesReferenceVectors(void) {
    // clang-format off
    static const struct {
        const char* config;
        const char* ciphertext;
    } vectors[] = {
        // Each rotor as the fast rotor, then as the middle rotor starting just before a double step
        { "II III I|AAA|B|None",
          "SRRBLVXYNKFYLCESPVKWFJHNQQVCUJCTLTOEVGERGJXGVFPFRDESQJXITGJIHFNTXEGFMM" },
        { "II I III|APU|C|AVBSCG",
          "EITGOPFICESVWPDMBZNNVMJDSKYHFGUPKXHEIXOBSIAQBTLBBIEWHZOLUZZNWDNUXHMOXT" },
        { "I III II|AAA|B|None",
          "ATQPCKTTIILTZOHIIQLUABKRBBNHNKKKUPWPVMNYNFVYCCACNPUQXWBDCIASUFQDDJJLDL" },
        { "I II III|ADU|C|AVBSCG",
          "WXZEFWYOUZACVKFCEGXZKRQJMPWUKLNFSDVSFMDXVIIABLZIIKDAFOXCMLSJDXAGMORNYX" },
        { "I II III|AAA|B|None",
          "OPCILLAZFXLQTDNLGGLEKDIZOKQKGXIEZKDKPQJODPQZHCSBCADYLKAGAABTJKPRZMEZAJ" },
        { "I III II|AUD|C|AVBSCG",
          "VNJXVOULAONFMYADQESYTPEGOJLCAUNPOQIZYQALXGZDKZUIDDTCKXXCXKDJCZYTXTAIQJ" },
        { "I II IV|AAA|B|None",
          "ZKGBVBNDXSIIWQSCBWHWXPMUMPYWRQFEZWPBLONIAUPEWULDUEWSKJVAJNYAMTJDMDTHBQ" },
        { "I IV II|AID|C|AVBSCG",
          "QKVWSAIDXITXEQWWQYFJAWPMJZVZAVVROGIZRSIKBKDRSJDWNROHRKONTAYWFNBPLBVZGI" },
        { "I II V|AAA|B|None",
          "IZQOCVZRJXCVOURJPPUWQERPUVOUKZKFFXBNAONNMDJIOJROZHATPBHNALQBQPDAXJFOKM" },
        { "I V II|AYD|C|AVBSCG",
          "YDBJWBEBMKDKAJEUDBBCGRIRUYQTKJGLHEVNKMCXQZEZCLIBWPOEAPIOVLYAGNBPSMRHGL" },
        { "I II VI|AAA|B|None",
          "RNKWJPKAFGKTPLDICECSDHHZOKTHPPAOZXJMUTOEKHCXKYYVEFQBVLTNJFZIVTQZDLEQJC" },
        { "I VI II|AYD|C|AVBSCG",
          "BKJLTXPEFOLNWKRQHNKUCXOSUVQWWDTHZHPODIZQQHCOQXNTWBHDIILJVBGZUFRMWMUEPY" },
        { "I II VII|AAA|B|None",
          "WKLRJMFHZZWVJZIQFMWMKYFXGJALQPCEIMVUQZZGLJIKGELZGAPYNIWNXWRJFPYYXOUHRJ" },
        { "I VII II|AYD|C|AVBSCG",
          "SSTOBYDMLXQOLOHCDHBENFPVQZWJWRUMPQPVSQAKOMZDQNUTBDUCVGGAPRKEDRFJPYFFKO" },
        { "I II VIII|AAA|B|None",
          "JVKZBZQVNPGGUXNVZTDNTBSQQGDTNQHUANHOYHWHOLEFTZMSKRCGEBXPNLWAVVBKQUDSML" },
        { "I VIII II|AYD|C|AVBSCG",
          "ONYSRXZPQFAJKULQLWWXWGANZJBQITPFAVBYICSNTTIEZSHKUFQPTQHQFDAKEXWZEOPGFZ" },
        { "V I II III|QADU|B|AVBSCG",
          "FAMDXELFTSNGKIKKCMDVXDRXLAERSOQBQALPJZPANDGTNANAQLIIILYXIUFSVMCQODZFRE" },
    };
    // clang-format on
    const char* plaintext = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG"
                            "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG";
    char        output[71];

    for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); i++) {
        TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, vectors[i].config));
        enigma_encode_string(&enigma, plaintext, output, 70);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(vectors[i].ciphertext, output, vectors[i].config);
    }
}

/* M4 vectors from the independent model, using Crypto Museum's wiring for the M4 parts */
void test_enigma_encode_string_MatchesM4ReferenceVectors(void) {
    // clang-format off
    static const struct {
        const char* config;
        const char* ciphertext;
    } vectors[] = {
        { "Beta I II III|AAAA|B-thin|AVBSCG",
          "OPGILLZZKXLQTDNLCCLENDQZOKQKCFIEZKUKPQJODYQQHGBSGVDYLKVOVASTJKPRLMEZVR" },
        { "Gamma VI VII VIII|QRST|C-thin|AVBSCG",
          "XGLZSDYUQAENSZJOXZGTJAOUGXCTCHKUULEUBGNTZALLSFUQOAVICXKFSRRDWVDOLCNLCW" },
        { "Beta V IV II|ZDEQ|C-thin|None",
          "IRSVSVAEZXPIFBGPQRPXDLYLTBRMOWBGEWUALJFRAGALJAUXIDRXOYOPBTIUJMBCTUOUBJ" },
        { "Gamma III II I|MADU|B-thin|PQRSTU",
          "JMWVRLFPSYCJSRWTWHJZQJKIUGURAXIVCWQKRIWZKHSVHHTMVXGFMSUUAQLGNQGOZLOOQA" },
    };
    // clang-format on
    const char* plaintext = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG"
                            "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG";
    char        output[71];

    for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); i++) {
        TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, vectors[i].config));
        enigma_encode_string(&enigma, plaintext, output, 70);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(vectors[i].ciphertext, output, vectors[i].config);
    }
}

/* With its Greek wheel at A, an M4 is equivalent to a three-rotor machine with the thick
 * reflector of the same letter, which is how it could talk to three-rotor machines. */
void test_enigma_encode_string_M4WithGreekWheelAtAMatchesThreeRotorMachine(void) {
    const char* pairs[][2] = {
        { "Beta I II III|AQEV|B-thin|AVBSCGDLFU", "I II III|QEV|B|AVBSCGDLFU" },
        { "Gamma VIII VI IV|AXYZ|C-thin|None", "VIII VI IV|XYZ|C|None" },
    };
    const char* plaintext = "WEATHERREPORTFORTHENORTHERNSECTORSTRONGWINDS";
    char        m4[128];
    char        m3[128];

    for (int i = 0; i < 2; i++) {
        Enigma e;
        enigma_load_config(&enigma, pairs[i][0]);
        enigma_load_config(&e, pairs[i][1]);
        enigma_encode_string(&enigma, plaintext, m4, (int) strlen(plaintext));
        enigma_encode_string(&e, plaintext, m3, (int) strlen(plaintext));
        TEST_ASSERT_EQUAL_STRING_MESSAGE(m3, m4, pairs[i][0]);
    }
}

/* Ring settings, with expected text from an independent model */
void test_enigma_encode_string_MatchesRingSettingReferenceVectors(void) {
    // clang-format off
    static const struct {
        const char* config;
        const char* ciphertext;
    } vectors[] = {
        { "I II III|ADU|B|None|FMZ",
          "CFWFCZXNUGUFTDQVDBZVZVZZWCSGOTQTFXCZFAJXDRHVFKLHYYFGNOVTRQQQNICGGSTONL" },
        { "VI VIII III|YLZ|C|AVBSCG|QZC",
          "KMVRNZGHPJJRGMKWSNYYLYIGCOLUNNBKGBJDOMZVYDIXVMESSLITGFNYIAMSYWISELWWLY" },
        { "Beta II IV I|VJNA|B-thin|ATBLDF|CDEF",
          "RUKRFYOOHESMCQUBBWRCMFHPXKIYGQAQHMHPIUBFWFBDDKYYKLGYQYHJVFPYSSTUFJSGEN" },
    };
    // clang-format on
    const char* plaintext = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG"
                            "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG";
    char        output[71];

    for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); i++) {
        TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_load_config(&enigma, vectors[i].config));
        enigma_encode_string(&enigma, plaintext, output, 70);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(vectors[i].ciphertext, output, vectors[i].config);
    }
}

/* The start of a message sent in July 1941, during Operation Barbarossa */
void test_enigma_encode_string_DecryptsHistoricalMessageWithRingSettings(void) {
    const char* ciphertext = "EDPUDNRGYSZRCXNUYTPOMRMBOFKTBZREZKMLXLVEFGUEY";
    char        output[46];

    enigma_load_config(&enigma, "II IV V|BLA|B|AVBSCGDLFUHZINKMOWRX|BUL");
    enigma_encode_string(&enigma, ciphertext, output, 45);
    TEST_ASSERT_EQUAL_STRING("AUFKLXABTEILUNGXVONXKURTINOWAXKURTINOWAXNORDW", output);
}

void test_enigma_ring_settings(void) {
    enigma_init_default_config(&enigma);
    TEST_ASSERT_EQUAL_INT(0, enigma_get_ring_setting(&enigma, 0));
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_set_ring_setting(&enigma, 2, 25));
    TEST_ASSERT_EQUAL_INT(25, enigma_get_ring_setting(&enigma, 2));

    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_ring_setting(NULL, 0, 0));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_ring_setting(&enigma, 3, 0));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_ring_setting(&enigma, -1, 0));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_ring_setting(&enigma, 0, 26));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_ring_setting(&enigma, 0, -1));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_ring_setting(NULL, 0));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_ring_setting(&enigma, 3));

    enigma.ring_settings[0] = 26;
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_validate_config(&enigma));
}

void test_enigma_encode_string_RejectsInvalidInputWithoutSteppingOrWriting(void) {
    const char* invalid[] = { "HELLO WORLD", "hello", "HELLO!" };
    char        output[16];

    for (int i = 0; i < 3; i++) {
        enigma_load_config(&enigma, "I II III|AAA|B|None");
        memset(output, '#', sizeof(output));
        TEST_ASSERT_EQUAL_INT_MESSAGE(
            ENIGMA_FAILURE,
            enigma_encode_string(&enigma, invalid[i], output, (int) strlen(invalid[i])),
            invalid[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, enigma.rotor_indices[0], "Expected no rotor to move");
        TEST_ASSERT_EQUAL_CHAR_MESSAGE('#', output[0], "Expected nothing to be written");
    }
}

void test_enigma_encode_string_WithEmptyInput(void) {
    char output[1] = { '#' };
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_encode_string(&enigma, "", output, 0));
    TEST_ASSERT_EQUAL_CHAR('\0', output[0]);
}

/* The standard vector for I II III at AAA, continued far enough to double step (at key 101) */
void test_enigma_encode_string_MatchesStandardVector(void) {
    const char* expected = "BDZGOWCXLTKSBTMCDLPBMUQOFXYHCXTGYJFLINHNXSHIUNTHEORXPQPKOVHCBUBTZ"
                           "SZSOOSTGOTFSODBBZZLXLCYZXIFGWFDZEEQIBMGFJBWZFCKPFMGBXQCIVIBBRNCOC";
    char        input[131];
    char        output[131];

    memset(input, 'A', 130);
    input[130] = '\0';
    enigma_load_config(&enigma, "I II III|AAA|B|None");
    enigma_encode_string(&enigma, input, output, 130);
    TEST_ASSERT_EQUAL_STRING(expected, output);
}

void test_enigma_encode_string_WithInvalidArguments(void) {
    char s[2];
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_encode_string(NULL, NULL, NULL, 1),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_encode_string(NULL, NULL, s, 1), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_encode_string(NULL, s, NULL, 1), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_encode_string(NULL, s, s, 1), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_encode_string(&enigma, NULL, NULL, 1),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_encode_string(&enigma, NULL, s, 1),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_encode_string(&enigma, s, NULL, 1),
                                  failure);
}

void test_enigma_init_rotors(void) {
    const EnigmaRotor rotor_array[3] = { enigma_rotor_III, enigma_rotor_II, enigma_rotor_I };

    int               ret            = enigma_init_rotors(&enigma, rotor_array, 3);

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, ret, success);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("III",
                                     enigma.rotors[0]->name,
                                     "Expected rotors to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("II",
                                     enigma.rotors[1]->name,
                                     "Expected rotors to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("I",
                                     enigma.rotors[2]->name,
                                     "Expected rotors to be set properly");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, enigma.rotor_count, "Expected rotor count to be set properly");
}

void test_enigma_init_rotors_WithInvalidArguments(void) {
    const EnigmaRotor rotor_array[3] = { enigma_rotor_III, enigma_rotor_II, enigma_rotor_I };

    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_init_rotors(NULL, NULL, 2), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_init_rotors(NULL, rotor_array, 2),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_init_rotors(&enigma, NULL, 2), failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_init_rotors(&enigma, rotor_array, 0),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_init_rotors(&enigma, rotor_array, 2),
                                  failure);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                  enigma_init_rotors(&enigma, rotor_array, 5),
                                  failure);
}

void test_enigma_init_default_config(void) {
    enigma_init_default_config(&enigma);

    TEST_ASSERT_EQUAL_INT_MESSAGE(3, enigma.rotor_count, "Expected rotor count to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("III",
                                     enigma.rotors[0]->name,
                                     "Expected rotor to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("II",
                                     enigma.rotors[1]->name,
                                     "Expected rotor to be set properly");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("I",
                                     enigma.rotors[2]->name,
                                     "Expected rotor to be set properly");

    for (int i = 0; i < ENIGMA_MAX_ROTOR_COUNT; i++) {
        TEST_ASSERT_NOT_NULL_MESSAGE(enigma.rotors[i], "Expected every slot to be initialized");
        TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                      enigma.rotor_indices[i],
                                      "Expected every position to be initialized");
    }
}

void test_enigma_new_and_free(void) {
    Enigma* e = enigma_new();
    TEST_ASSERT_NOT_NULL(e);
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_validate_config(e));
    enigma_free(e);
    enigma_free(NULL);
}

void test_enigma_validate_config(void) {
    const char* valid[] = {
        "I II III|AAA|B|None",
        "I II III IV|AAAA|B|None",
        "Beta I II III|AAAA|B-thin|AB",
        "gamma viii vii vi|zzzz|c-thin|None",
        "Gamma I II III|AAAA|B-thin|None",
    };
    const char* invalid[] = {
        "Beta I II|AAA|B-thin|None",        "I Beta II III|AAAA|B-thin|None",
        "I II III Beta|AAAA|B-thin|None",   "Beta I II III|AAAA|B|None",
        "I II III IV|AAAA|B-thin|None",     "I II III|AAA|C-thin|None",
        "Beta Gamma I II|AAAA|B-thin|None",
    };

    for (size_t i = 0; i < sizeof(valid) / sizeof(valid[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS,
                                      enigma_load_config(&enigma, valid[i]),
                                      valid[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, enigma_validate_config(&enigma), valid[i]);
    }
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE,
                                      enigma_load_config(&enigma, invalid[i]),
                                      invalid[i]);
    }

    // Settings changed one at a time can still be inconsistent
    enigma_load_config(&enigma, "I II III|AAA|B|None");
    enigma_set_rotor_count(&enigma, 4);
    enigma.rotors[3] = &enigma_rotor_I;
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_validate_config(&enigma), "duplicate");
    enigma.rotors[3] = &enigma_rotor_Beta;
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_validate_config(&enigma), "thick UKW");
    enigma.reflector = &enigma_UKW_B_thin;
    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_validate_config(&enigma));
    enigma.rotor_indices[3] = 26;
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_validate_config(&enigma), "position");
    enigma.rotor_indices[3] = 0;
    strcpy(enigma.plugboard, "AA");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, enigma_validate_config(&enigma), "plugboard");
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_validate_config(NULL));
}

void test_enigma_init_default_config_WithInvalidArguments(void) {
    int ret = enigma_init_default_config(NULL);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, ret, failure);
    ;
}

void test_enigma_init_random_config(void) {
    int    rotor_counts[ENIGMA_MAX_ROTOR_COUNT + 1] = { 0 };
    size_t shortest                                 = sizeof(enigma.plugboard);
    size_t longest                                  = 0;

    // Enough draws from one seed to reach both rotor counts, an empty plugboard and a full one.
    // Filling the plugboard almost always means drawing a letter that is already used.
    srand(1);
    for (int i = 0; i < 1000; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, enigma_init_random_config(&enigma), success);
        TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_SUCCESS, enigma_validate_config(&enigma), success);

        size_t length = strlen(enigma.plugboard);
        shortest      = length < shortest ? length : shortest;
        longest       = length > longest ? length : longest;
        rotor_counts[enigma.rotor_count]++;
    }

    TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, rotor_counts[3], "Expected a 3 rotor configuration");
    TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, rotor_counts[4], "Expected a 4 rotor configuration");
    TEST_ASSERT_EQUAL_size_t_MESSAGE(0, shortest, "Expected an empty plugboard");
    TEST_ASSERT_EQUAL_size_t_MESSAGE(2 * ENIGMA_MAX_PLUGBOARD_SETTINGS,
                                     longest,
                                     "Expected a full plugboard");
}

void test_enigma_init_random_config_FollowsTheProgramsSeed(void) {
    char first[128], again[128], other[128];

    srand(1);
    enigma_init_random_config(&enigma);
    enigma_print_config(&enigma, first);
    srand(1);
    enigma_init_random_config(&enigma);
    enigma_print_config(&enigma, again);
    srand(2);
    enigma_init_random_config(&enigma);
    enigma_print_config(&enigma, other);

    TEST_ASSERT_EQUAL_STRING_MESSAGE(first, again, "Expected the same seed to repeat");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(first, other), "Expected another seed to differ");
}

void test_enigma_init_random_config_WithInvalidArguments(void) {
    int ret = enigma_init_random_config(NULL);
    TEST_ASSERT_EQUAL_INT_MESSAGE(ENIGMA_FAILURE, ret, failure);
}

void test_rotate(void) {
    int idx = 0;
    enigma_rotate(&idx);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, idx, "Expected index to be incremented");

    idx = ENIGMA_ALPHA_SIZE - 1;
    enigma_rotate(&idx);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, idx, "Expected index to wrap back to zero");
}

static void assert_positions(const char* expected, const char* message) {
    char actual[4] = { (char) ('A' + enigma.rotor_indices[2]),
                       (char) ('A' + enigma.rotor_indices[1]),
                       (char) ('A' + enigma.rotor_indices[0]),
                       '\0' };
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, actual, message);
}

void test_rotate_rotors(void) {
    enigma_load_config(&enigma, "I II III|AAA|B|None");
    enigma_rotate_rotors(&enigma);
    assert_positions("AAB", "Expected only the right-most rotor to rotate off a notch");

    // Rotor III turns over the next rotor as it leaves V
    enigma_load_config(&enigma, "I II III|AAU|B|None");
    enigma_rotate_rotors(&enigma);
    assert_positions("AAV", "Expected no turnover before the notch");
    enigma_rotate_rotors(&enigma);
    assert_positions("ABW", "Expected the middle rotor to rotate as rotor III leaves V");
    enigma_rotate_rotors(&enigma);
    assert_positions("ABX", "Expected a single turnover");
}

void test_rotate_rotors_DoubleSteps(void) {
    const char* expected[] = { "ADV", "AEW", "BFX", "BFY" };

    enigma_load_config(&enigma, "I II III|ADU|B|None");
    for (int i = 0; i < 4; i++) {
        enigma_rotate_rotors(&enigma);
        assert_positions(expected[i], "Expected the middle rotor to double step");
    }
}

void test_rotate_rotors_TurnsOverAtEachHistoricalNotch(void) {
    const char* notches[ENIGMA_ROTOR_COUNT] = { "Q", "E", "V", "J", "Z", "ZM", "ZM", "ZM" };

    for (int r = 0; r < ENIGMA_ROTOR_COUNT; r++) {
        for (int position = 0; position < ENIGMA_ALPHA_SIZE; position++) {
            enigma_init_default_config(&enigma);
            enigma.rotors[0]        = enigma_rotors[r];
            enigma.rotor_indices[0] = position;
            enigma_rotate_rotors(&enigma);
            TEST_ASSERT_EQUAL_INT_MESSAGE(strchr(notches[r], 'A' + position) != NULL,
                                          enigma.rotor_indices[1],
                                          enigma_rotors[r]->name);
        }
    }
}

void test_rotate_rotors_NeverMovesFourthRotor(void) {
    enigma_load_config(&enigma, "V I II III|QADU|B|None");
    for (int i = 0; i < 26 * 26; i++) {
        enigma_rotate_rotors(&enigma);
        TEST_ASSERT_EQUAL_INT('Q' - 'A', enigma.rotor_indices[3]);
    }
}

void test_rotor_pass_forward(void) {
    int         idx   = 0;
    EnigmaRotor rotor = {
        .fwd_indices = { 4,  10, 12, 5,  11, 6,  3,  16, 21, 25, 13, 19, 14,
                         22, 24, 7,  23, 20, 18, 15, 0,  8,  1,  17, 2,  9 },
    };

    TEST_ASSERT_EQUAL_INT_MESSAGE(4,
                                  enigma_rotor_pass_forward(&rotor, idx, 0),
                                  "Expected rotor to pass forward properly"); // A -> E
    TEST_ASSERT_EQUAL_INT_MESSAGE(10,
                                  enigma_rotor_pass_forward(&rotor, idx, 1),
                                  "Expected rotor to pass forward properly"); // B -> K
}

void test_rotor_pass_reverse(void) {
    int         idx   = 0;
    EnigmaRotor rotor = {
        .rev_indices = { 20, 22, 24, 6, 0,  3,  5,  15, 21, 25, 1,  4,  2,
                         10, 12, 19, 7, 23, 18, 11, 17, 8,  16, 14, 13, 9 },
    };

    TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                  enigma_rotor_pass_reverse(&rotor, idx, 4),
                                  "Expected rotor to pass properly in reverse"); // E -> A
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  enigma_rotor_pass_reverse(&rotor, idx, 10),
                                  "Expected rotor to pass properly in reverse"); // K -> B
}

void test_substitute(void) {
    strcpy(enigma.plugboard, "ABCD");

    TEST_ASSERT_EQUAL_CHAR_MESSAGE('B',
                                   enigma_substitute(enigma.plugboard, 'A'),
                                   "Expected substitution to work properly");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('A',
                                   enigma_substitute(enigma.plugboard, 'B'),
                                   "Expected substitution to work properly");

    TEST_ASSERT_EQUAL_CHAR_MESSAGE('D',
                                   enigma_substitute(enigma.plugboard, 'C'),
                                   "Expected substitution to work properly");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('C',
                                   enigma_substitute(enigma.plugboard, 'D'),
                                   "Expected substitution to work properly");

    TEST_ASSERT_EQUAL_CHAR_MESSAGE('E',
                                   enigma_substitute(enigma.plugboard, 'E'),
                                   "Expected substitution to work properly");
}

void test_enigma_version(void) { TEST_ASSERT_EQUAL_STRING(ENIGMA_VERSION, enigma_version()); }

// --- enigma_t getter/setter tests ---

void test_enigma_get_plugboard(void) {
    const char* plugboard = "ABCD";
    strcpy(enigma.plugboard, plugboard);

    TEST_ASSERT_EQUAL_STRING(plugboard, enigma_get_plugboard(&enigma));
}

void test_enigma_get_plugboard_WithInvalidArgument(void) {
    TEST_ASSERT_NULL(enigma_get_plugboard(NULL));
}

void test_enigma_get_reflector(void) {
    enigma.reflector = enigma_reflectors[0];

    TEST_ASSERT_EQUAL_PTR(enigma_reflectors[0], enigma_get_reflector(&enigma));
}

void test_enigma_get_reflector_WithInvalidArgument(void) {
    TEST_ASSERT_NULL(enigma_get_reflector(NULL));
}

void test_enigma_get_rotor(void) {
    const EnigmaRotor* rotor = enigma_rotors[0];
    enigma.rotors[0]         = rotor;
    TEST_ASSERT_EQUAL_PTR(rotor, enigma_get_rotor(&enigma, 0));
}

void test_enigma_get_rotor_WithInvalidArgument(void) {
    TEST_ASSERT_NULL(enigma_get_rotor(NULL, 0));
    TEST_ASSERT_NULL(enigma_get_rotor(&enigma, -1));
    TEST_ASSERT_NULL(enigma_get_rotor(&enigma, 100));
    enigma.rotor_count = 3;
    TEST_ASSERT_NULL(enigma_get_rotor(&enigma, 3));
}

void test_enigma_get_rotor_count(void) {
    enigma.rotor_count = 0;
    TEST_ASSERT_EQUAL_INT(0, enigma_get_rotor_count(&enigma));
}

void test_enigma_get_rotor_count_WithInvalidArgument(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_rotor_count(NULL));
}

void test_enigma_get_rotor_flag(void) {
    enigma.rotor_flag = 42;
    TEST_ASSERT_EQUAL_INT(42, enigma_get_rotor_flag(&enigma));
}

void test_enigma_get_rotor_flag_WithInvalidArgument(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_rotor_flag(NULL));
}

void test_enigma_get_rotor_index(void) {
    enigma.rotor_indices[2] = 7;
    TEST_ASSERT_EQUAL_INT(7, enigma_get_rotor_index(&enigma, 2));
}

void test_enigma_get_rotor_index_WithInvalidArgument(void) {
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_rotor_index(NULL, 0));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_rotor_index(&enigma, -1));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_get_rotor_index(&enigma, 100));
}
void test_enigma_set_plugboard(void) {
    const char* plugboard = "QWERTY";
    int         ret       = enigma_set_plugboard(&enigma, plugboard);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_STRING(plugboard, enigma.plugboard);

    TEST_ASSERT_EQUAL_INT(ENIGMA_SUCCESS, enigma_set_plugboard(&enigma, "oV"));
    TEST_ASSERT_EQUAL_STRING("OV", enigma.plugboard);
}

void test_enigma_set_plugboard_WithInvalidArguments(void) {
    enigma_set_plugboard(&enigma, "QWERTY");
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_plugboard(NULL, "AB"));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_plugboard(&enigma, NULL));
    TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_plugboard(&enigma, "ABC1"));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("QWERTY",
                                     enigma.plugboard,
                                     "Expected a failed call to change nothing");
}

void test_enigma_set_reflector(void) {
    int ret = enigma_set_reflector(&enigma, 0); // assuming 0 is a valid reflector index
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_NOT_NULL(enigma.reflector);
}

void test_enigma_set_rotor(void) {
    int ret = enigma_set_rotor(&enigma, 1, 2); // set rotor 1 to rotor index 2
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_NOT_NULL(enigma.rotors[1]);
}

void test_enigma_set_rotor_count(void) {
    int ret = enigma_set_rotor_count(&enigma, 4);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_INT(4, enigma.rotor_count);

    for (int count = -1; count <= 5; count++) {
        if (count != 3 && count != 4) {
            TEST_ASSERT_EQUAL_INT(ENIGMA_FAILURE, enigma_set_rotor_count(&enigma, count));
        }
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, enigma.rotor_count, "Expected failures to change nothing");

    // Every slot is usable after enigma_init_default_config(), so encoding is safe
    Enigma* e = enigma_new();
    enigma_set_rotor_count(e, 4);
    TEST_ASSERT_TRUE(enigma_encode(e, 'A') >= 'A');
    enigma_free(e);
}

void test_enigma_set_rotor_flag(void) {
    int ret = enigma_set_rotor_flag(&enigma, 1);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_INT(1, enigma.rotor_flag);
}

void test_enigma_set_rotor_index(void) {
    enigma.rotor_count = 3;
    int ret            = enigma_set_rotor_index(&enigma, 2, 15);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_INT(15, enigma.rotor_indices[2]);
}

void test_enigma_encode_string_IsReversibleForEveryReflector(void) {
    const char* plaintext = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOGANDKEEPSONRUNNINGPASTTHERIVER";
    const int   length    = (int) strlen(plaintext);
    char        ciphertext[128];
    char        decrypted[128];

    for (int rotorCount = 3; rotorCount <= 4; rotorCount++) {
        for (int r = 0; r < ENIGMA_REFLECTOR_COUNT; r++) {
            Enigma e;
            enigma_init_default_config(&e);
            e.rotor_count = rotorCount;
            for (int i = 0; i < rotorCount; i++) {
                e.rotors[i]        = enigma_rotors[(i * 3 + r) % ENIGMA_ROTOR_COUNT];
                e.rotor_indices[i] = (7 * i + 5 * r) % 26;
            }
            e.reflector = enigma_reflectors[r];
            strcpy(e.plugboard, "AZBYCXDWEVFU");

            Enigma encoder = e;
            Enigma decoder = e;
            enigma_encode_string(&encoder, plaintext, ciphertext, length);
            enigma_encode_string(&decoder, ciphertext, decrypted, length);
            TEST_ASSERT_EQUAL_STRING_MESSAGE(plaintext, decrypted, e.reflector->name);
        }
    }
}

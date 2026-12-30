/**
 * @file enigma/io.c
 *
 * This file implements input/output functions.
 */
#include "io.h"

#include "common.h"
#include "crack.h"
#include "enigma.h"
#include "ngram.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ENIGMA_STATIC int enigma_ipow(int, int);
ENIGMA_STATIC int enigma_name_matches(const char*, const char*, size_t);

/**
 * @brief Print an error message to stderr.
 *
 * @param func   Function name.
 * @param format Format string.
 * @param ...    Arguments for the format string.
 * @return       ENIGMA_FAILURE.
 */
int enigma_error_message(const char* func, const char* format, ...) {
    fprintf(stderr, "libenigma (%s): ", func);
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fprintf(stderr, "\n");
    return ENIGMA_FAILURE;
}

/**
 * @brief Load an Enigma machine configuration from a string.
 *
 * The configuration string should be in the format:
 * "ROTORS|POSITIONS|REFLECTOR|PLUGBOARD",
 * as produced by enigma_print_config(). All four fields are required. See
 * enigma_load_rotor_config(), enigma_load_rotor_positions(),
 * enigma_load_reflector_config() and enigma_load_plugboard_config() for the
 * format of each field. Rotors and positions are given left to right.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      String representing the Enigma configuration.
 * @return       ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_load_config(Enigma* enigma, const char* s) {
    if (!enigma || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    char buf[64];
    if (strlen(s) >= sizeof(buf)) {
        return ENIGMA_ERROR("Configuration string too long: %s", s);
    }
    strcpy(buf, s);

    /* Not strtok(), which would skip empty fields */
    char* fields[4];
    int   count = 0;
    for (char* field = buf; field; count++) {
        char* end = strchr(field, '|');
        if (end) {
            *end++ = '\0';
        }
        if (count < 4) {
            fields[count] = field;
        }
        field = end;
    }
    if (count != 4) {
        return ENIGMA_ERROR("Expected ROTORS|POSITIONS|REFLECTOR|PLUGBOARD: %s", s);
    }

    /* The loaders report what is wrong with their field */
    Enigma parsed = *enigma;
    if (enigma_load_rotor_config(&parsed, fields[0])
        || enigma_load_rotor_positions(&parsed, fields[1])
        || enigma_load_reflector_config(&parsed, fields[2])
        || enigma_load_plugboard_config(&parsed, fields[3])) {
        return ENIGMA_FAILURE;
    }

    *enigma = parsed;
    return ENIGMA_SUCCESS;
}

/**
 * @brief Load a custom reflector alphabet from the given alphabet and name.
 *
 * @param reflector Pointer to the reflector structure to be populated.
 * @param alphabet The custom reflector alphabet (must be 26 characters long).
 * @param name The name of the custom reflector.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
EMSCRIPTEN_KEEPALIVE int
enigma_load_custom_reflector(EnigmaReflector* reflector, const char* alphabet, const char* name) {
    if (strlen(alphabet) != ENIGMA_ALPHA_SIZE) {
        return ENIGMA_FAILURE;
    }

    reflector->name = name;
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        reflector->indices[i] = toupper(alphabet[i]) - 'A';
    }
    return ENIGMA_SUCCESS;
}

/**
 * @brief Load a custom rotor alphabet from the given alphabet, name, and notches.
 *
 * @param rotor Pointer to the rotor structure to be populated.
 * @param alphabet The custom rotor alphabet (must be 26 characters long).
 * @param name The name of the custom rotor.
 * @param notches Array of notch positions (length must match numNotches).
 * @param numNotches Number of notches.
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_load_custom_rotor(
    EnigmaRotor* rotor, const char* alphabet, const char* name, int* notches, int numNotches) {
    if (strlen(alphabet) != ENIGMA_ALPHA_SIZE) {
        return ENIGMA_FAILURE;
    }
    rotor->name          = name;
    rotor->notches_count = numNotches;
    memcpy(rotor->notches, notches, numNotches * sizeof(int));
    for (int i = 0; i < ENIGMA_ALPHA_SIZE; i++) {
        rotor->fwd_indices[i]                     = toupper(alphabet[i]) - 'A';
        rotor->rev_indices[rotor->fwd_indices[i]] = i;
    }

    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_load_dict_f(EnigmaCrackParams* cfg, const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) {
        return ENIGMA_ERROR("Failed to open dictionary file: %s", path);
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
            len--;
        }
        if (len > 0 && line[len - 1] == '\r') {
            line[len - 1] = '\0';
            len--;
        }
        if (len > 0) {
            if (enigma_load_dict_s(cfg, line, len) != ENIGMA_SUCCESS) {
                fclose(f);
                return ENIGMA_FAILURE;
            }
        }
    }

    fclose(f);
    return ENIGMA_SUCCESS;
}

/**
 * @brief Load newline-separated words from a string into the cracking configuration.
 * @param cfg Pointer to the cracking configuration structure.
 * @param s String containing newline-separated words.
 * @param length Length of the string.
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_load_dict_s(EnigmaCrackParams* cfg, const char* s, size_t length) {
    if (!cfg || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    if (!cfg->dictionary) {
        cfg->dictionary = calloc(1, sizeof(EnigmaTrie));
        if (!cfg->dictionary) {
            return ENIGMA_ERROR("%s", "Failed to allocate dictionary trie root");
        }
    }

    size_t idx = 0;
    while (idx < length) {
        size_t wordStart = idx;

        while (idx < length && s[idx] != '\n') {
            idx++;
        }

        // Strip carriage return if present
        size_t wordEnd = idx;
        if (wordEnd > wordStart && s[wordEnd - 1] == '\r') {
            wordEnd--;
        }

        if (wordEnd > wordStart) {
            EnigmaTrie* node = cfg->dictionary;
            for (size_t i = wordStart; i < wordEnd; i++) {
                char c        = toupper((unsigned char) s[i]);
                int  childIdx = c - 'A';
                if (c < 'A' || c > 'Z') {
                    continue;
                }
                if (!node->children[childIdx]) {
                    node->children[childIdx] = calloc(1, sizeof(EnigmaTrie));
                    if (!node->children[childIdx]) {
                        return ENIGMA_ERROR("%s", "Failed to allocate dictionary trie node");
                    }
                }
                node = node->children[childIdx];
            }
            node->value = 1;
        }

        if (idx < length && s[idx] == '\n') {
            idx++;
        }
    }

    cfg->flags |= ENIGMA_DICTIONARY_EXISTS;
    return ENIGMA_SUCCESS;
}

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
EMSCRIPTEN_KEEPALIVE int enigma_load_ngrams(EnigmaCrackParams* cfg, const char* path) {
    char  line[256];
    int   n         = 0;
    int   charCount = 0;
    FILE* f         = fopen(path, "r");
    if (!f) {
        return ENIGMA_ERROR("Failed to open ngram file: %s", path);
    }

    if (fgets(line, sizeof(line), f)) {
        // First line should be n value and character count of original text
        if (sscanf(line, "%d %d", &n, &charCount) != 2) {
            ENIGMA_ERROR("Invalid ngram file format: %s", path);
            fclose(f);
            return ENIGMA_FAILURE;
        }
    } else {
        ENIGMA_ERROR("Failed to read ngram file: %s", path);
        fclose(f);
        return ENIGMA_FAILURE;
    }

    if (n > 4 || n < 2) {
        ENIGMA_ERROR("N-grams must be of size 2-4. Unsupported size: %d", n);
        fclose(f);
        return ENIGMA_FAILURE;
    }

    if (charCount <= 0) {
        ENIGMA_ERROR("Invalid ngram file format: %s", path);
        fclose(f);
        return ENIGMA_FAILURE;
    }

    /*
     * The scoring functions index the table with letter indices (A=0 ... Z=25)
     * packed 5 bits per letter, so the table must hold 32^n entries. Every
     * entry starts at the log-probability of an unseen n-gram so that missing
     * n-grams are penalized instead of scoring better than rare ones.
     */
    size_t tableSize = (size_t) 1 << (5 * n);
    float  unseen    = log10f(0.01f / (float) charCount);

    cfg->ngrams      = malloc(tableSize * sizeof(float));
    if (!cfg->ngrams) {
        fclose(f);
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    for (size_t i = 0; i < tableSize; i++) {
        cfg->ngrams[i] = unseen;
    }

    cfg->n             = n;
    cfg->ngrams_length = tableSize;

    /*
     * Lines that do not hold a valid n-gram (wrong length, letters outside A-Z such as
     * umlauts, a zero count) are skipped rather than ending the load, so one odd entry
     * does not leave every n-gram after it at the unseen floor. Lines longer than the
     * buffer are read to their end and skipped as well.
     */
    char s[64];
    int  count = 0;
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
            continue;
        }

        if (sscanf(line, "%d %63s", &count, s) != 2 || (int) strlen(s) != n || count <= 0) {
            continue;
        }

        int idx[4];
        int valid = 1;
        for (int i = 0; i < n; i++) {
            idx[i] = toupper((unsigned char) s[i]) - 'A';
            if (idx[i] < 0 || idx[i] >= ENIGMA_ALPHA_SIZE) {
                valid = 0;
            }
        }
        if (!valid) {
            continue;
        }

        float score = log10f((float) count / (float) charCount);
        switch (n) {
        case 2:
            cfg->ngrams[ENIGMA_BIIDX(idx[0], idx[1])] = score;
            break;
        case 3:
            cfg->ngrams[ENIGMA_TRIIDX(idx[0], idx[1], idx[2])] = score;
            break;
        case 4:
            cfg->ngrams[ENIGMA_QUADIDX(idx[0], idx[1], idx[2], idx[3])] = score;
            break;
        }
    }

    fclose(f);
    return ENIGMA_SUCCESS;
}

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
EMSCRIPTEN_KEEPALIVE int enigma_load_plugboard_config(Enigma* enigma, const char* s) {
    if (!enigma || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    /* Never a valid list of pairs, since it repeats N */
    if (!strcmp(s, "None")) {
        s = "";
    }

    size_t len = strlen(s);
    if (len % 2 != 0 || len > ENIGMA_ALPHA_SIZE) {
        return ENIGMA_ERROR("Plugboard must be up to 13 pairs of letters: %s", s);
    }

    char plugboard[ENIGMA_ALPHA_SIZE + 1] = { 0 };
    for (size_t i = 0; i < len; i++) {
        char c = (char) toupper((unsigned char) s[i]);
        if (c < 'A' || c > 'Z') {
            return ENIGMA_ERROR("Plugboard must contain only letters: %s", s);
        }
        if (strchr(plugboard, c)) {
            return ENIGMA_ERROR("Plugboard uses %c more than once: %s", c, s);
        }
        plugboard[i] = c;
    }

    memcpy(enigma->plugboard, plugboard, sizeof(plugboard));
    return ENIGMA_SUCCESS;
}

/**
 * @brief Load reflector configuration from a string.
 *
 * On failure the Enigma is left unchanged.
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param s      Name of the reflector, in either case (e.g., "B").
 *
 * @return ENIGMA_SUCCESS on success, ENIGMA_FAILURE on failure.
 */
EMSCRIPTEN_KEEPALIVE int enigma_load_reflector_config(Enigma* enigma, const char* s) {
    if (!enigma || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    for (int i = 0; i < ENIGMA_REFLECTOR_COUNT; i++) {
        if (enigma_name_matches(enigma_reflectors[i]->name, s, strlen(s))) {
            enigma->reflector = enigma_reflectors[i];
            return ENIGMA_SUCCESS;
        }
    }
    return ENIGMA_ERROR("Unknown reflector: %s", s);
}

/**
 * @brief Load rotor configuration from a string.
 *
 * The string should contain 3 or 4 different rotor names separated by spaces, in either case.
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
EMSCRIPTEN_KEEPALIVE int enigma_load_rotor_config(Enigma* enigma, const char* s) {
    if (!enigma || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    const EnigmaRotor* rotors[ENIGMA_MAX_ROTOR_COUNT];
    int                count = 0;

    for (const char* p = s + strspn(s, " "); *p; p += strspn(p, " ")) {
        size_t len = strcspn(p, " ");
        if (count == ENIGMA_MAX_ROTOR_COUNT) {
            return ENIGMA_ERROR("Expected 3 or 4 rotors: %s", s);
        }

        const EnigmaRotor* rotor = NULL;
        for (int i = 0; i < ENIGMA_ROTOR_COUNT && !rotor; i++) {
            if (enigma_name_matches(enigma_rotors[i]->name, p, len)) {
                rotor = enigma_rotors[i];
            }
        }
        if (!rotor) {
            return ENIGMA_ERROR("Unknown rotor: %.*s", (int) len, p);
        }
        for (int i = 0; i < count; i++) {
            if (rotors[i] == rotor) {
                return ENIGMA_ERROR("Rotor %s is used more than once: %s", rotor->name, s);
            }
        }

        rotors[count++] = rotor;
        p += len;
    }

    if (count < 3) {
        return ENIGMA_ERROR("Expected 3 or 4 rotors: %s", s);
    }

    for (int i = 0; i < count; i++) {
        enigma->rotors[i] = rotors[count - 1 - i];
    }
    enigma->rotor_count = count;
    return ENIGMA_SUCCESS;
}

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
EMSCRIPTEN_KEEPALIVE int enigma_load_rotor_positions(Enigma* enigma, const char* s) {
    if (!enigma || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    if (enigma->rotor_count < 1 || enigma->rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", "Cannot load rotor positions without rotors");
    }

    int count = enigma->rotor_count;
    if (strlen(s) != (size_t) count) {
        return ENIGMA_ERROR("Expected %d rotor positions, one per rotor: %s", count, s);
    }

    int positions[ENIGMA_MAX_ROTOR_COUNT];
    for (int i = 0; i < count; i++) {
        char c = (char) toupper((unsigned char) s[count - 1 - i]);
        if (c < 'A' || c > 'Z') {
            return ENIGMA_ERROR("Rotor positions must be letters: %s", s);
        }
        positions[i] = c - 'A';
    }

    memcpy(enigma->rotor_indices, positions, (size_t) count * sizeof(int));
    return ENIGMA_SUCCESS;
}

/**
 * @brief Print the current Enigma machine configuration to out.
 *
 * The format is "ROTORS|POSITIONS|REFLECTOR|PLUGBOARD", with rotors and positions listed left to
 * right. It can be read back with enigma_load_config().
 *
 * @param enigma Pointer to the Enigma machine instance.
 * @param out    Buffer to store the configuration string (64 bytes is enough for the built-in
 *               rotors and reflectors).
 */
EMSCRIPTEN_KEEPALIVE void enigma_print_config(const Enigma* enigma, char* out) {
    int rotorCount = enigma->rotor_count == 4 ? 4 : 3;
    int len        = 0;

    for (int i = rotorCount - 1; i >= 0; i--) {
        len += sprintf(out + len, "%s%s", enigma->rotors[i]->name, i ? " " : "|");
    }
    for (int i = rotorCount - 1; i >= 0; i--) {
        out[len++] = (char) (enigma->rotor_indices[i] + 'A');
    }
    sprintf(out + len,
            "|%s|%.26s",
            enigma->reflector->name,
            enigma->plugboard[0] == '\0' ? "None" : enigma->plugboard);
}

/* Compare the first `len` characters of `s` with a rotor or reflector name, ignoring case. */
ENIGMA_STATIC int enigma_name_matches(const char* name, const char* s, size_t len) {
    if (strlen(name) != len) {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        if (toupper((unsigned char) s[i]) != toupper((unsigned char) name[i])) {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Calculate base raised to the power of exp.
 *
 * @param base The base integer.
 * @param exp The exponent integer.
 * @return The result of base raised to the power of exp.
 */
ENIGMA_STATIC int enigma_ipow(int base, int exp) {
    int result = 1;
    for (int i = 0; i < exp; i++) {
        result *= base;
    }
    return result;
}

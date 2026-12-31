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

const char* const enigma_invalid_argument_message = "Invalid argument provided.";

ENIGMA_STATIC int enigma_ipow(int, int);
ENIGMA_STATIC int enigma_name_matches(const char*, const char*, size_t);

int               enigma_error_message(const char* func, const char* format, ...) {
    fprintf(stderr, "libenigma (%s): ", func);
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fprintf(stderr, "\n");
    return ENIGMA_FAILURE;
}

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
    char* fields[5];
    int   count = 0;
    for (char* field = buf; field; count++) {
        char* end = strchr(field, '|');
        if (end) {
            *end++ = '\0';
        }
        if (count < 5) {
            fields[count] = field;
        }
        field = end;
    }
    if (count != 4 && count != 5) {
        return ENIGMA_ERROR("Expected ROTORS|POSITIONS|REFLECTOR|PLUGBOARD[|RINGS]: %s", s);
    }

    /* The loaders report what is wrong with their field */
    Enigma parsed = *enigma;
    memset(parsed.ring_settings, 0, sizeof(parsed.ring_settings));
    if (enigma_load_rotor_config(&parsed, fields[0])
        || enigma_load_rotor_positions(&parsed, fields[1])
        || enigma_load_reflector_config(&parsed, fields[2])
        || enigma_load_plugboard_config(&parsed, fields[3])
        || (count == 5 && enigma_load_ring_settings(&parsed, fields[4]))
        || enigma_validate_config(&parsed)) {
        return ENIGMA_FAILURE;
    }

    *enigma = parsed;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int
enigma_load_custom_reflector(EnigmaReflector* reflector, const char* alphabet, const char* name) {
    if (!reflector || !alphabet || !name) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    EnigmaReflector parsed = *reflector;
    if (enigma_reflector_generate_indices(&parsed, alphabet)) {
        return ENIGMA_FAILURE;
    }
    parsed.name = name;
    *reflector  = parsed;
    return ENIGMA_SUCCESS;
}

EMSCRIPTEN_KEEPALIVE int enigma_load_custom_rotor(EnigmaRotor* rotor,
                                                  const char*  alphabet,
                                                  const char*  name,
                                                  const int*   notches,
                                                  int          numNotches) {
    if (!rotor || !alphabet || !name || numNotches < 0 || numNotches > 2
        || (numNotches > 0 && !notches)) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }

    EnigmaRotor parsed = *rotor;
    if (enigma_rotor_generate_indices(&parsed, alphabet)) {
        return ENIGMA_FAILURE;
    }
    for (int i = 0; i < numNotches; i++) {
        if (notches[i] < 0 || notches[i] >= ENIGMA_ALPHA_SIZE) {
            return ENIGMA_ERROR("Notch positions must be 0-25, not %d", notches[i]);
        }
        parsed.notches[i] = notches[i];
    }
    parsed.name          = name;
    parsed.notches_count = numNotches;
    *rotor               = parsed;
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
            EnigmaTrie* node    = cfg->dictionary;
            int         letters = 0;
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
                letters++;
            }
            // A line with no letters (e.g. "123") is not a word
            if (letters > 0) {
                node->value = 1;
            }
        }

        if (idx < length && s[idx] == '\n') {
            idx++;
        }
    }

    cfg->flags |= ENIGMA_DICTIONARY_EXISTS;
    return ENIGMA_SUCCESS;
}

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

    float* table     = malloc(tableSize * sizeof(float));
    if (!table) {
        fclose(f);
        return ENIGMA_ERROR("%s", "Out of memory");
    }
    for (size_t i = 0; i < tableSize; i++) {
        table[i] = unseen;
    }

    // Replace any table loaded before
    free(cfg->ngrams);
    cfg->ngrams        = table;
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
    for (int i = 0; i < ENIGMA_THIN_REFLECTOR_COUNT; i++) {
        if (enigma_name_matches(enigma_thin_reflectors[i]->name, s, strlen(s))) {
            enigma->reflector = enigma_thin_reflectors[i];
            return ENIGMA_SUCCESS;
        }
    }
    return ENIGMA_ERROR("Unknown reflector: %s", s);
}

EMSCRIPTEN_KEEPALIVE int enigma_load_ring_settings(Enigma* enigma, const char* s) {
    if (!enigma || !s) {
        return ENIGMA_ERROR("%s", enigma_invalid_argument_message);
    }
    if (enigma->rotor_count < 1 || enigma->rotor_count > ENIGMA_MAX_ROTOR_COUNT) {
        return ENIGMA_ERROR("%s", "Cannot load ring settings without rotors");
    }

    int         count = enigma->rotor_count;
    int         rings[ENIGMA_MAX_ROTOR_COUNT]; // left to right
    int         found = 0;

    const char* p     = s + strspn(s, " ");
    if (isdigit((unsigned char) *p)) {
        while (*p && found < count) {
            size_t len  = strcspn(p, " ");
            int    ring = 0;
            for (size_t i = 0; i < len && ring <= ENIGMA_ALPHA_SIZE; i++) {
                ring = isdigit((unsigned char) p[i]) ? ring * 10 + (p[i] - '0')
                                                     : ENIGMA_ALPHA_SIZE + 1;
            }
            if (ring < 1 || ring > ENIGMA_ALPHA_SIZE) {
                return ENIGMA_ERROR("Ring settings must be numbers from 1 to 26: %s", s);
            }
            rings[found++] = ring - 1;
            p += len;
            p += strspn(p, " ");
        }
    } else {
        for (p = s; *p && found < count; p++) {
            char c = (char) toupper((unsigned char) *p);
            if (c < 'A' || c > 'Z') {
                return ENIGMA_ERROR("Ring settings must be letters or numbers: %s", s);
            }
            rings[found++] = c - 'A';
        }
    }
    if (found != count || *p) {
        return ENIGMA_ERROR("Expected %d ring settings, one per rotor: %s", count, s);
    }

    for (int i = 0; i < count; i++) {
        enigma->ring_settings[i] = rings[count - 1 - i];
    }
    return ENIGMA_SUCCESS;
}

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
        for (int i = 0; i < ENIGMA_GREEK_ROTOR_COUNT && !rotor; i++) {
            if (enigma_name_matches(enigma_greek_rotors[i]->name, p, len)) {
                rotor = enigma_greek_rotors[i];
                if (count != 0) {
                    return ENIGMA_ERROR("%s can only be the left-most of four rotors: %s",
                                        rotor->name,
                                        s);
                }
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
    if (count == 3 && enigma_is_greek_rotor(rotors[0])) {
        return ENIGMA_ERROR("%s can only be the left-most of four rotors: %s", rotors[0]->name, s);
    }

    for (int i = 0; i < count; i++) {
        enigma->rotors[i] = rotors[count - 1 - i];
    }
    enigma->rotor_count = count;
    return ENIGMA_SUCCESS;
}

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

EMSCRIPTEN_KEEPALIVE void enigma_print_config(const Enigma* enigma, char* out) {
    int rotorCount = enigma->rotor_count == 4 ? 4 : 3;
    int len        = 0;

    for (int i = rotorCount - 1; i >= 0; i--) {
        len += sprintf(out + len, "%s%s", enigma->rotors[i]->name, i ? " " : "|");
    }
    for (int i = rotorCount - 1; i >= 0; i--) {
        out[len++] = (char) (enigma->rotor_indices[i] + 'A');
    }
    len += sprintf(out + len,
                   "|%s|%.26s",
                   enigma->reflector->name,
                   enigma->plugboard[0] == '\0' ? "None" : enigma->plugboard);

    // Ring settings are printed only when one is not at A
    int rings = 0;
    for (int i = 0; i < rotorCount; i++) {
        rings |= enigma->ring_settings[i];
    }
    if (rings) {
        out[len++] = '|';
        for (int i = rotorCount - 1; i >= 0; i--) {
            out[len++] = (char) (enigma->ring_settings[i] + 'A');
        }
        out[len] = '\0';
    }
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

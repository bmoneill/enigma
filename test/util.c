#include <stdio.h>

#ifndef TEST_DATA_DIR
#error "TEST_DATA_DIR must be defined (see test/CMakeLists.txt)"
#endif

static char path_buffer[4096];

/* Return the path of a file in test/data. The file is not checked, so a missing one makes the
 * caller's fopen() fail rather than crash. */
char* get_path(const char* filename) {
    snprintf(path_buffer, sizeof(path_buffer), "%s%s", TEST_DATA_DIR, filename);
    return path_buffer;
}

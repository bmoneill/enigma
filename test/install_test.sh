#!/bin/sh
# Check that an installed copy of libenigma can be used: every public header must compile on its
# own, and a program linked with the library must run.
#
# Usage: install_test.sh <install prefix>
set -eu

prefix=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# Each header must compile on its own, without warnings, in C and in C++
for header in "$prefix"/include/enigma/*.h; do
  echo "#include <enigma/$(basename "$header")>" > "$work/header.c"
  ${CC:-cc} -std=c99 -Wall -Wextra -Werror -I "$prefix/include" -c "$work/header.c" -o "$work/header.o"
  ${CXX:-c++} -x c++ -Wall -Wextra -Werror -I "$prefix/include" -c "$work/header.c" -o "$work/header.o"
done

cat > "$work/consumer.c" <<'EOF'
#include <enigma/crack.h>
#include <enigma/io.h>
#include <string.h>

int main(void) {
    Enigma enigma;
    char   out[6];
    if (enigma_load_config(&enigma, "I II III|AAA|B|None")
        || enigma_encode_string(&enigma, "AAAAA", out, 5)) {
        return 1;
    }
    return strcmp(out, "BDZGO") != 0;
}
EOF

# The library directory is lib, lib64 or lib/<triplet>, depending on the system
lib=$(find "$prefix" -name 'libenigma.*' | head -n 1)
libdir=$(dirname "$lib")
${CC:-cc} -std=c99 -I "$prefix/include" "$work/consumer.c" -L "$libdir" -lenigma \
  -Wl,-rpath,"$libdir" -o "$work/consumer"

# A C++ program must link against the C library
${CXX:-c++} -x c++ -I "$prefix/include" "$work/consumer.c" -L "$libdir" -lenigma \
  -Wl,-rpath,"$libdir" -o "$work/consumer_cpp"
"$work/consumer_cpp"
"$work/consumer"
echo "Installed library works"

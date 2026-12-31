#!/bin/sh
# Check that an installed copy of libenigma can be used: every public header must compile on its
# own, and programs linked with the shared and static libraries, through find_package(enigma)
# and, where pkg-config is installed, through pkg-config, must run.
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

# The library directory is lib, lib64 or lib/<triplet>, depending on the system. Search for the
# static library by its full name: libenigma.* also matches pkgconfig/libenigma.pc.
lib=$(find "$prefix" -name libenigma.a | head -n 1)
libdir=$(dirname "$lib")
${CC:-cc} -std=c99 -I "$prefix/include" "$work/consumer.c" -L "$libdir" -lenigma \
  -Wl,-rpath,"$libdir" -o "$work/consumer"

# A C++ program must link against the C library
${CXX:-c++} -x c++ -I "$prefix/include" "$work/consumer.c" -L "$libdir" -lenigma \
  -Wl,-rpath,"$libdir" -o "$work/consumer_cpp"
"$work/consumer_cpp"
"$work/consumer"

# The static library, with what it needs from the pkg-config file's Libs.private
pc=$(find "$prefix" -name libenigma.pc | head -n 1)
private=$(sed -n 's/^Libs.private://p' "$pc")
# shellcheck disable=SC2086 # the flags are separate words
${CC:-cc} -std=c99 -I "$prefix/include" "$work/consumer.c" "$libdir/libenigma.a" $private \
  -o "$work/consumer_static"
"$work/consumer_static"

# pkg-config
if command -v pkg-config > /dev/null 2>&1; then
  export PKG_CONFIG_PATH="$(dirname "$pc")"
  # shellcheck disable=SC2046 # the flags are separate words
  ${CC:-cc} -std=c99 "$work/consumer.c" $(pkg-config --cflags --libs libenigma) \
    -Wl,-rpath,"$libdir" -o "$work/consumer_pc"
  "$work/consumer_pc"
else
  echo "pkg-config not found: skipping the pkg-config check"
fi

# A CMake project using find_package(enigma)
mkdir "$work/cmake"
cp "$work/consumer.c" "$work/cmake/"
cat > "$work/cmake/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.16)
project(consumer C)
find_package(enigma 0.1 REQUIRED)
add_executable(consumer consumer.c)
target_link_libraries(consumer enigma::enigma)
add_executable(consumer_static consumer.c)
target_link_libraries(consumer_static enigma::enigma_static)
EOF
cmake -S "$work/cmake" -B "$work/cmake/build" -DCMAKE_PREFIX_PATH="$prefix" > /dev/null
cmake --build "$work/cmake/build" > /dev/null
"$work/cmake/build/consumer"
"$work/cmake/build/consumer_static"

echo "Installed library works"

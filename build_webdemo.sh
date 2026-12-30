#!/bin/sh
# Build the web demo with Emscripten (emcc) into a directory, by default build/webdemo.
# Usage: ./build_webdemo.sh [output directory]
# Serve the result over HTTP, for example: python3 -m http.server -d build/webdemo

set -eu

cd "$(dirname "$0")"
out=${1:-build/webdemo}

if ! command -v emcc > /dev/null 2>&1; then
  echo "Error: emcc not found. Install Emscripten (https://emscripten.org) and activate it." >&2
  exit 1
fi

# The C functions the demo calls, and the runtime helpers it uses
functions='["_malloc","_free","_enigma_new","_enigma_free","_enigma_set_rotor","_enigma_set_rotor_index","_enigma_set_reflector","_enigma_set_plugboard","_enigma_validate_config","_enigma_encode_string","_enigma_print_config"]'
runtime='["cwrap","stringToUTF8","UTF8ToString"]'

version=$(git rev-parse --short HEAD 2> /dev/null || echo unknown)

mkdir -p "$out"
emcc -O3 -std=c99 -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=700 -DENIGMA_VERSION="\"$version\"" -s WASM=1 -s ALLOW_MEMORY_GROWTH=1 \
  -s EXPORTED_FUNCTIONS="$functions" -s EXPORTED_RUNTIME_METHODS="$runtime" \
  -I src/enigma/ src/enigma/*.c -o "$out/a.out.js"
cp webdemo/index.html webdemo/style.css webdemo/api.js webdemo/demo.js "$out/"
echo "Built the web demo in $out"

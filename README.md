<div align="center">
    <h1><b>enigma</b></h1>
    <h4>An Enigma machine simulator and toolset for cryptanalysis</h4>
    <a href="https://github.com/bmoneill/enigma/actions/workflows/ci-linux.yml"><img src="https://github.com/bmoneill/enigma/actions/workflows/ci-linux.yml/badge.svg?branch=main" alt="Linux CI status" /></a>
    <a href="https://github.com/bmoneill/enigma/actions/workflows/ci-macos.yml"><img src="https://github.com/bmoneill/enigma/actions/workflows/ci-macos.yml/badge.svg?branch=main" alt="macOS CI status" /></a>
    <a href="https://github.com/bmoneill/enigma/actions/workflows/ci-windows.yml"><img src="https://github.com/bmoneill/enigma/actions/workflows/ci-windows.yml/badge.svg?branch=main" alt="Windows CI status" /></a>
    <a href="https://bmoneill.github.io/enigma"><img src="https://github.com/bmoneill/enigma/actions/workflows/doxygen.yml/badge.svg?branch=main" alt="Doxygen status" /></a>
    <a href="https://github.com/bmoneill/enigma/actions/workflows/clang-format.yml"><img src="https://github.com/bmoneill/enigma/actions/workflows/clang-format.yml/badge.svg?branch=main" alt="clang-format status" /></a>
    <a href="https://github.com/bmoneill/enigma/actions/workflows/demo.yml"><img src="https://github.com/bmoneill/enigma/actions/workflows/demo.yml/badge.svg?branch=main" alt="Demo status" /></a>
    <a href="https://coveralls.io/github/bmoneill/enigma?branch=main"><img src="https://coveralls.io/repos/github/bmoneill/enigma/badge.svg?branch=main" alt="Coverage status" /></a>
</div>

## Table of Contents

- [Overview](#overview)
- [Features](#features)
  - [Limitations](#limitations)
  - [Rotor order](#rotor-order)
- [About the Enigma](#about-the-enigma)
- [Building](#building)
  - [Prerequisites](#prerequisites)
  - [Building and Installing](#building-and-installing)
  - [Using the Library](#using-the-library)
  - [Building the Web Demo](#building-the-web-demo)
- [Tutorial: Cracking a Key](#tutorial-cracking-a-key)
- [Testing](#testing)
- [Tool Documentation](#tool-documentation)
- [Further Reading](#further-reading)
- [License](#license)

## Overview

This is a C99 library and toolset (with WebAssembly support) for simulating and
cracking the Enigma.

It simulates the three-rotor Enigma I and M3 with rotors I-VIII, reflectors A, B
and C, and a plugboard, and the four-rotor M4 with the Beta and Gamma wheels and
the thin reflectors. It also supports cracking ciphertext utilizing Index of
Coincidence and n-gram analysis. See [Limitations](#limitations) for
what is not covered.

An online [demo](https://oneill.sh/apps/enigma) is available.

## Features

- [x] Simulate the Enigma I and M3 (rotors I-VIII, reflectors A, B and C, plugboard)
- [x] Ring settings (Ringstellung) for simulation
- [x] Simulate the Enigma M4 (Beta or Gamma, then three of rotors I-VIII, with reflector
      B-thin or C-thin)
- [x] Cracking tools for ciphertext using Index of Coincidence and n-gram analysis
- [x] Mark results that contain dictionary words
- [x] WebAssembly support for running in the browser
- [x] Command-line tools for simulating and cracking Enigma ciphertext
- [x] Interactive shell for cracking Enigma ciphertext
- [x] C99 library for building your own Enigma tools

### Limitations

- **Cracking does not cover ring settings (Ringstellung).** The library and
  `enigmacli` simulate them, but `enigmacrack` assumes every ring is at A (01)
  and does not search them.
- **Cracking an M4 is slow.** The `all` target searches real M4 keys when `-w`
  lists a Greek wheel first, but that covers about 35 times as many settings as
  a three-rotor search. A four-rotor setting from rotors I-VIII with reflector
  A, B or C is also accepted, although no historical machine had one; as on the
  M4, the fourth (left-most) rotor never turns.
- **No frequency analysis on the command line.** The interactive shell can mark
  results that match a table of letter frequencies (`ldfreq`).

### Rotor order

Rotors and start positions are always listed left to right, as in historical key
sheets. With `-w 'I II III' -p ABC`, rotor III is the right-hand (fast) rotor and
starts at C. For an M4, the Greek wheel comes first:

```bash
echo WEATHERREPORT | enigmacli -w 'Beta II IV I' -u B-thin -p AAAA
```

In the C library, slot 0 of an `Enigma` is the right-hand rotor. The functions
that read and write settings as text convert between the two.

## About the Enigma

The Enigma was a cipher device used by the Germans during World War II to encrypt
military communication. It uses a very complex wiring system to scramble the input.

When a key is pressed, the signal first passes through the plugboard, which swaps
the letter with another according to its configuration. It then travels through
three rotors, each further scrambling the signal. Next, the signal
reaches the reflector, which further scrambles the signal. Then, the signal passes
through the rotors again in reverse. Finally, the signal passes through the
plugboard again, and the resulting encoded letter lights up on the lampboard.
The Enigma's encryption was symmetric &mdash; ciphertext is decrypted using the
same key as was used to create it.

## Building

### Prerequisites

- A C99 compiler
- [CMake](https://cmake.org) 3.16 or later
- [Ruby](https://www.ruby-lang.org) (only to build the tests)
- [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) (only
  for the web demo; tested with 6.0.4)
- WSL or [MinGW](https://www.mingw-w64.org) (Windows only)

### Building and Installing

```shell
# build library and tools (optimised; add -DCMAKE_BUILD_TYPE=Debug to debug)
cmake -S . -B build
cmake --build build

# install library and tools
cmake --install build
```

`-DLIBONLY=ON` builds only the library, and `-DENIGMA_WERROR=ON` treats compiler
warnings as errors (CI uses it). The install has the shared and static
libraries, the headers under `enigma/`, the tools and their man pages, a CMake
package and a pkg-config file.

The getters and setters for the library's structs, declared in
`enigma/accessors.h`, are optional: `-DENIGMA_ACCESSORS=OFF` leaves them out.
C programs can use the struct fields directly.

### Using the Library

```c
#include <enigma/io.h>
#include <stdio.h>

int main(void) {
    Enigma enigma;
    char   out[6];
    // rotors left to right | start positions | reflector | plugboard pairs
    if (enigma_load_config(&enigma, "II IV I|QEV|B|AVBS")
        || enigma_encode_string(&enigma, "HELLO", out, 5)) {
        return 1; // the library prints what was wrong
    }
    puts(out);
    return 0;
}
```

Build it against an installed library with pkg-config:

```shell
cc example.c $(pkg-config --cflags --libs libenigma)
```

or from CMake, with `find_package(enigma)` and
`target_link_libraries(app enigma::enigma)` (or `enigma::enigma_static`). A
project that adds this repository with `add_subdirectory` can link the same
targets. The headers are documented in the
[library documentation](https://bmoneill.github.io/enigma/).

### Building the Web Demo

This needs Emscripten (`emcc`) and a POSIX shell (Linux, macOS or WSL). The
script compiles the library itself, so CMake is not needed. It writes the demo
to `build/webdemo` (or the directory given), which must be served over HTTP
rather than opened as a file:

```shell
./build_webdemo.sh
python3 -m http.server -d build/webdemo
```

Then open <http://localhost:8000>. The demo encrypts with three-rotor settings;
cracking is only in the command-line tools.

## Tutorial: Cracking a Key

This walkthrough encrypts a message and then recovers its key from the
ciphertext alone. Run the commands from the repository root after
[building](#building-and-installing).

### 1. Encrypt a message

Pick a key: rotors II IV I, start positions QEV, reflector B and nine plugboard
pairs. `enigmacli` prints the key to standard error and the ciphertext to
standard output.

```shell
echo WEATHERREPORTFORTHENORTHERNSECTORSTRONGWINDSFROMTHEWESTWITHHEAVYRAINEXPECTEDTHROUGHOUTTHENIGHTVISIBILITYISPOORNEARTHECOASTANDALLSHIPSSHOULDREMAININHARBOURUNTILFURTHERNOTICETHENEXTREPORTWILLBESENTATSIXTOMORROWMORNING |
  ./build/tools/enigmacli -w 'II IV I' -p QEV -u B -s AVBSCGDLFUHZINKMOW > ciphertext.txt
```

### 2. Build a trigram table

The cracker needs to know what the target language looks like. Any large sample
of it will do; this one uses the Bash manual. The message has no spaces, so
strip them from the sample too.

```shell
man bash | col -b | tr -cd '[:alpha:]' > corpus.txt
./tools/genngrams.sh 3 corpus.txt > trigrams.txt
```

### 3. Search for the key

```shell
./build/tools/enigmacrack ngram all -n trigrams.txt ciphertext.txt
```

The `all` target searches every rotor order, reflector, start position and
plugboard of a three-rotor machine (`-r 4` or `-r M4` for others). The search
takes a while: this example used about 22 CPU-minutes (4 minutes on 6 cores of
an Apple A18 Pro, built with GCC 15 and OpenMP). It runs on several cores when
the build finds OpenMP; otherwise expect the CPU time as the wait. See
[Cost and tuning](docs/enigmacrack.md#cost-and-tuning) for faster options; if
you already know the rotor order or reflector, `-w` and `-u` keep them fixed and
the search takes seconds.

The best 10 results are listed best first, as
`score  rotors|positions|reflector|plugboard` (`-t` changes how many, and `-o`
adds each one's plaintext):

```plaintext
-3.481992		II IV I|QEV|B|AVBSCGDLFUHZINKMOW
-5.082440		VIII I III|FAP|B|AHBUCGDQEXIKJVLRMPNTYZ
-5.087110		VI IV II|CAS|C|ATBQCKDOFYGUHJLRMV
...
```

The first line is the key from step 1. Its score stands well clear of the rest,
which is how you can tell the search succeeded. Your scores will differ
slightly if your copy of the manual does.

### 4. Decrypt

The Enigma is symmetric, so run the ciphertext back through with the recovered
key:

```shell
./build/tools/enigmacli -w 'II IV I' -p QEV -u B -s AVBSCGDLFUHZINKMOW < ciphertext.txt
```

See the [cracking documentation](docs/enigmacrack.md) for the other targets and
the options that trade accuracy for speed.

## Testing

```shell
git submodule update --init
cmake -S . -B build -DTEST=ON
cmake --build build
cd build
ctest --verbose
```

## Tool Documentation

- [Enigma Simulator Documentation](docs/enigmacli.md)
- [Enigma Cracking Tools Documentation](docs/enigmacrack.md)
- [N-Gram Generator Documentation](docs/genngrams.md)
- [Rotor Index Generator Documentation](docs/indexgen.md)
- [Library Documentation](https://bmoneill.github.io/enigma/)

## Further Reading

- [The Cryptographic Mathematics of Enigma](https://www.nsa.gov/portals/75/documents/about/cryptologic-heritage/historical-figures-publications/publications/wwii/CryptoMathEnigma_Miller.pdf)
- [Enigma Cipher Machine on Crypto Museum](https://www.cryptomuseum.com/crypto/enigma/index.htm)
- [The Turing-Welchman Bombe (National Museum of Computing)](https://www.tnmoc.org/bombe)
- [Cracking Enigma in 2021 (Computerphile on YouTube)](https://youtu.be/RzWB5jL5RX0)

## License

Copyright (c) 2025-2026 Ben O'Neill <ben@oneill.sh>. This work is released under
the terms of the MIT License. See [LICENSE](https://github.com/bmoneill/enigma/blob/main/LICENSE) for the license terms.

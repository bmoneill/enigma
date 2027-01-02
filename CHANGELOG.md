# Changelog

All notable changes to libenigma are listed here. The project follows
[Semantic Versioning](https://semver.org); before 1.0, minor versions may break
compatibility.

## Unreleased (0.1.0)

The first versioned release, after an audit of the whole repository.

### Changed (breaking)

- Rotor stepping, double stepping and rotor order now match the historical
  machine. Rotors and positions are written left to right, as on key sheets.
- Settings, wiring and input are validated, and invalid ones are rejected with
  a message instead of producing wrong output.
- `enigma_init_random_config()` no longer calls `srand()`, which reset the
  program's `rand()` sequence and repeated a configuration within a second.
  Programs that relied on it must seed `rand()` themselves.
- `enigmacli` prints its settings to standard error, so standard output holds
  only the text.
- `enigmacrack` reads the ciphertext from an argument, a file or standard input,
  removes non-letters instead of turning them into X, sorts its results and
  prints the best 10. `all -w` now keeps the rotor order fixed; `-r` picks the
  machine.
- The library is versioned (0.1.0, soname 0.1), and `ENIGMA_WERROR` makes
  warnings errors instead of always.
- Release builds no longer use `-ffast-math`.
- The getters and setters are declared in `enigma/accessors.h` instead of the
  other headers, and `-DENIGMA_ACCESSORS=OFF` leaves them out of the library.

### Added

- The M4: Beta and Gamma Greek wheels and the B-thin and C-thin reflectors, in
  the library, the tools and the joint search.
- The `all` target: a joint search of rotor order, positions, reflector and
  plugboard, multi-threaded with OpenMP.
- The `dict` cracking method, `-t`, `-o`, `-h` and `-v` in `enigmacrack`, and
  `search`, known-plaintext and X-separated settings in its shell.
- Ring settings (Ringstellung) in the library and `enigmacli` (`-R`).
  `enigmacrack` does not search them.
- A CMake package (`find_package(enigma)`), a pkg-config file, the static
  library in the install, and C++ support in the headers.

### Fixed

- Memory errors and leaks found by the sanitizers, a heap overflow in the web
  demo, and many smaller bugs in the cracking code.
- The web demo builds with current Emscripten, and failed demo builds are no
  longer deployed.

<h1 align="center">
  enigmacrack
</h1>

<h4 align="center">
  Cryptanalysis tools to break Enigma ciphers
</h4>

## Table of Contents

- [Usage](#usage)
- [Options](#options)
  - [Enigma Settings](#enigma-settings)
  - [Cryptanalysis Settings](#cryptanalysis-settings)
- [Methods](#methods)
  - [Index of Coincidence](#ioc)
  - [N-Grams](#ngram)
- [Targets](#targets)

## Usage

```shell
enigmacrack [method target [options] ciphertext]|shell
```

## Options

### Interactive shell

Run `enigmacrack shell` to enter an interactive shell for cracking Enigma
ciphertext. The shell provides a command-line interface for running
cryptanalysis methods and managing settings.

### Enigma Settings

| Flag           | Description                                    |
| -------------- | ---------------------------------------------- |
| `-w rotors`    | Set the rotor configuration (e.g. 'I II III'). |
| `-p positions` | Set the initial rotor positions (e.g. 'ABC').  |
| `-u reflector` | Set the reflector (e.g. 'B').                  |
| `-s plugboard` | Set the plugboard pairs (e.g. 'ABCDEF').       |

### Cryptanalysis Settings

| Flag           | Description                                                                                                                           |
| -------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| `-c plaintext` | Set the known plaintext.                                                                                                              |
| `-C position`  | Set the position of known plaintext.                                                                                                  |
| `-d path`      | Load dictionary words from the given file. Dictionary must contain one word per line, be sorted alphabetically, and be all uppercase. |
| `-k count`     | Number of coarse-stage candidates to refine for the `all` target (default 20000). Larger values tolerate heavier plugboards but take longer. |
| `-l language`  | Set the language ('english' or 'german', for IOC method).                                                                             |
| `-m float`     | (**REQUIRED**) Set the minimum score threshold.                                                                                       |
| `-M float`     | (**REQUIRED**) Set the maximum score threshold.                                                                                       |
| `-n file`      | Load n-grams from the given file.                                                                                                     |
| `-x`           | Assume X-separated words in plaintext.                                                                                                |

## Methods

### ioc

This method uses Index of Coincidence for cryptanalysis. The Index of
Coincidence measures how likely it is to draw two random letters from a given
text. As correct settings are discovered, intermediary plaintexts should
approach the established Index of Coincidence value for its language.

Utilizing this method, it is possible to decrypt ciphertext with no known
settings in a short amount of time, given we know the language the source text
was written in. This requires some user intervention, however.

### ngram

Use n-grams for cryptanalysis. n-grams may be generated from a corpus using the [genngrams](../tools/genngrams.sh)
script.

## Targets

| Target          | Description                                                                   |
| --------------- | ----------------------------------------------------------------------------- |
| `rotor[1-3]`    | Crack the rotor (Walzen) configuration. Index indicates which rotor to crack. |
| `rotors`        | Crack all rotor configurations.                                               |
| `position[1-3]` | Crack an initial rotor position.                                              |
| `positions`     | Crack all initial rotor positions.                                            |
| `reflector`     | Crack the reflector (Umkehrwalze).                                            |
| `plugboard`     | Crack a plugboard (Steckerbrett) setting.                                     |
| `all`           | Crack everything at once (`ngram` method only). See [Joint search](#joint-search). |

## Joint search

The other targets crack one component while the rest are held fixed, so they
cannot be used when more than one component is unknown. The `all` target
searches rotor order, reflector, initial positions and plugboard together:

```shell
enigmacrack ngram all -w 'I II III' -n trigrams.txt -k 300000 CIPHERTEXT
```

It works in two stages:

1. **Coarse stage.** Every rotor order, reflector and initial position is
   decrypted with an empty plugboard and ranked by Index of Coincidence. The
   best `-k` are kept. This runs on all cores when built with OpenMP.
2. **Refinement stage.** The plugboard of each survivor is recovered by
   hill-climbing on the n-gram score, trying every move that makes two letters
   partners or splits them. The rotor-dependent part of decryption is
   tabulated once per candidate, so each plugboard trial costs only lookups.

The number of rotors (3 or 4) comes from `-w` (default 3). Results are sorted
best first; a correct solution scores far above the rest. A heavy plugboard
blurs the coarse statistic, so use a larger `-k` the more plugs you suspect
(roughly: `-k 300000` for up to ~6 pairs on ~250 letters). A 4-rotor search is
about 26 times slower in the coarse stage.

Build n-gram files with [genngrams](genngrams.md) from text with the spaces
removed if your ciphertext has none. Scores are mean log10 probabilities, so
they are negative and higher is better.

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

Rotors and positions are listed **left to right**, as in historical key sheets:
the last rotor is the right-hand (fast) one. `-w` takes 3 or 4 different rotors
and `-p` one letter per rotor. Results are printed the same way.

Ring settings and the M4's Beta and Gamma rotors and thin reflectors are not
supported, so ciphertext made with them cannot be cracked.

### Cryptanalysis Settings

| Flag           | Description                                                                                                                           |
| -------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| `-c plaintext` | Set the known plaintext.                                                                                                              |
| `-C position`  | Set the position of known plaintext.                                                                                                  |
| `-d path`      | Load dictionary words from the given file. Dictionary must contain one word per line, be sorted alphabetically, and be all uppercase. |
| `-F percent`   | Share of start positions to plugboard-climb in the `all` coarse stage (default 100). See [Joint search](#joint-search). |
| `-k count`     | Number of coarse-stage candidates to refine for the `all` target (default 20000). |
| `-l language`  | Set the language ('english' or 'german', for IOC method).                                                                             |
| `-m float`     | (**REQUIRED**) Set the minimum score threshold.                                                                                       |
| `-M float`     | (**REQUIRED**) Set the maximum score threshold.                                                                                       |
| `-n file`      | Load n-grams from the given file.                                                                                                     |
| `-P moves`     | Plugboard moves per setting in the `all` coarse stage (default 13; 0 disables). See [Joint search](#joint-search). |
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
| `rotor[1-4]`    | Crack one rotor (Walzen), numbered left to right as in `-w`.                  |
| `rotors`        | Crack all rotor configurations.                                               |
| `position[1-4]` | Crack one initial rotor position, numbered left to right as in `-p`.          |
| `positions`     | Crack all initial rotor positions.                                            |
| `reflector`     | Crack the reflector (Umkehrwalze).                                            |
| `plugboard`     | Crack a plugboard (Steckerbrett) setting.                                     |
| `all`           | Crack everything at once (`ngram` method only). See [Joint search](#joint-search). |

## Joint search

The other targets crack one component while the rest are held fixed, so they
cannot be used when more than one component is unknown. The `all` target
searches rotor order, reflector, initial positions and plugboard together:

```shell
enigmacrack ngram all -w 'I II III' -n trigrams.txt CIPHERTEXT
```

It works in two stages:

1. **Coarse stage.** Every rotor order, reflector and initial position is
   scored by the Index of Coincidence reached after hill-climbing the
   plugboard for up to `-P` moves (default 13), and the best `-k` are kept
   along with their plugboard estimates.
2. **Refinement stage.** The plugboard of each survivor is refined by
   hill-climbing on the n-gram score, starting from the coarse estimate.

Results are sorted best first; a correct solution scores far above the rest.
The number of rotors (3 or 4) comes from `-w` (default 3). If `-w` lists a
Greek wheel first (for example `-w 'Beta I II III'`), the search covers real M4
keys: Beta or Gamma at any position with B-thin or C-thin.

### Why the coarse stage climbs the plugboard

Without a plugboard estimate, the correct rotor setting decrypts to text whose
Index of Coincidence is barely above noise once about 7 plug pairs are in use.
On ~250 letters with 10 pairs it typically ranks somewhere in the middle of
the 17,576 start positions of its own rotor order. Climbing the plugboard for
every setting fixes that (the correct setting then ranks first or second with
10 pairs), and it is affordable because:

- **Only the input side matters.** The plaintext is `S(E(S(c)))` for plugboard
  `S` and rotor core `E`. Relabelling letters does not change the Index of
  Coincidence, so the outer `S` can be ignored.
- **Each move costs the same however long the message is.** For each
  ciphertext letter `u` and possible plug partner `v`, a histogram records
  the rotor core's outputs. Letter counts for any plugboard are sums of those
  histograms, and a move changes at most four of them, so its effect on the
  Index of Coincidence is `sum(d * (2c + d))` over 32 vectorizable lanes.
- **The rotor core is tabulated once per rotor order and reflector.** There are
  only 26^rotors rotor states, and every start position walks through them.

### Cost and tuning

| Option | Effect |
| ------ | ------ |
| `-P moves` | Plugboard moves per setting in the coarse stage. `-P 0` disables the climb: about 24 times less CPU time, but only reliable up to ~6 pairs (it missed the README tutorial's 9-pair key). |
| `-F percent` | Only climb this share of each rotor order's start positions, picked by plain IOC. Faster, but plain IOC ranks heavily plugged settings poorly, so this can drop the correct setting; leave at 100 unless the plugboard is known to be light. |
| `-k count` | Candidates passed to the refinement stage (default 20000). |

Measured on the [README tutorial](../README.md#tutorial-cracking-a-key) (215 letters,
9 plug pairs), on 6 cores of an Apple A18 Pro with GCC 15, `-O3` and OpenMP:

| Search | Wall time | CPU time | Found the key |
| ------ | --------- | -------- | ------------- |
| 3 rotors, defaults | 4.0 minutes | 22.4 minutes | Yes |
| 3 rotors, `-F 5` | 21 seconds | 115 seconds | Yes, but not reliably: it missed in another run of the same tutorial |
| 3 rotors, `-P 0` | 10 seconds | 57 seconds | No |

Without OpenMP the wall time is about the CPU time. Times grow with the
message length.

An M4 search (a Greek wheel and a thin reflector) treats the Greek wheel's 26
positions, the 2 Greek wheels and the 2 thin reflectors as 104 reflector
choices, so it covers about 35 times as many settings as a 3-rotor search:
estimated at 13 CPU-hours with the defaults, before `-F`. A 4-rotor machine
from rotors I-VIII (not a historical one) covers about 130 times as many
settings as a 3-rotor one.

Build n-gram files with [genngrams](genngrams.md) from text with the spaces
removed if your ciphertext has none. Scores are mean log10 probabilities, so
they are negative and higher is better.

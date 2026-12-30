<h1 align="center">
  enigmacrack
</h1>

<h4 align="center">
  Cryptanalysis tools to break Enigma ciphers
</h4>

## Table of Contents

- [Usage](#usage)
  - [Interactive shell](#interactive-shell)
- [Options](#options)
  - [Enigma settings](#enigma-settings)
  - [Cryptanalysis settings](#cryptanalysis-settings)
  - [Output](#output)
- [Methods](#methods)
  - [Index of Coincidence](#ioc)
  - [N-Grams](#ngram)
  - [Dictionary](#dict)
- [Targets](#targets)
- [Joint search](#joint-search)

## Usage

```shell
enigmacrack method target [options] [ciphertext | file]
enigmacrack shell
enigmacrack -h | -v
```

The ciphertext is the last argument, the file it names, or standard input when
it is left out or is `-`. Options may come before or after it. Only letters are
used: spaces, punctuation and line breaks are removed (they are not enciphered),
and lower case is read as upper case.

Results are printed best first, one per line, as the score, markers, and the
key as `rotors|positions|reflector|plugboard`. The markers are `D` (two
dictionary words found, see `-d`), `F` (letter frequencies match, shell only)
and `P` (the known plaintext appears, see `-c`). Errors exit with status 1.

### Interactive shell

Run `enigmacrack shell` to enter an interactive shell. Type `help` there for the
commands. Commands and names are case-insensitive. The shell offers the same
methods and targets as the command line: `set` changes the machine, the method
and the options below (`set known`, `set xsep`, `set minscore`, `set maxscore`),
`attribute` chooses which parts of the key to vary, `analyze` cracks them, and
`search` runs the [joint search](#joint-search) (`set keep`, `set candidates`,
`set plugmoves` and `set climb` match `-w`/`-u`, `-k`, `-P` and `-F`).

## Options

### Enigma settings

| Flag           | Description |
| -------------- | ----------- |
| `-w rotors`    | Rotors, left to right (e.g. `'I II III'`, or `'Beta II IV I'` for an M4). |
| `-p positions` | Start positions, one letter per rotor (e.g. `ABC`). |
| `-u reflector` | Reflector: `A`, `B` or `C`, or `B-thin` or `C-thin` for an M4. |
| `-s plugboard` | Plugboard pairs (e.g. `ABCDEF`). |
| `-r machine`   | For `all` without `-w`: `3` (default), `4` or `M4`. |

Rotors and positions are listed **left to right**, as in historical key sheets:
the last rotor is the right-hand (fast) one. `-w` takes 3 or 4 different rotors;
a Greek wheel (Beta or Gamma) can only be the first of four, and needs a thin
reflector (B-thin is used if `-u` is not given). Results are printed the same
way. Ring settings are not supported, so ciphertext made with rings other than
A cannot be cracked.

### Cryptanalysis settings

| Flag           | Description |
| -------------- | ----------- |
| `-n file`      | N-gram file, made with [genngrams](genngrams.md). Needed by the `ngram` method. |
| `-d file`      | Dictionary, one word per line, in any order and case. Results whose plaintext holds two dictionary words are marked `D`. Needed by the `dict` method. |
| `-x`           | Words in the plaintext are separated by X (for `-d`). |
| `-c plaintext` | Known plaintext: results whose plaintext contains it anywhere are marked `P`. |
| `-k count`     | Candidates the `all` target refines (default 20000). |
| `-P moves`     | Plugboard moves per setting in the `all` coarse stage (default 13; 0 disables). See [Joint search](#joint-search). |
| `-F percent`   | Share of start positions to plugboard-climb in the `all` coarse stage (default 100). |

### Output

| Flag       | Description |
| ---------- | ----------- |
| `-t count` | Print the best `count` results (default 10; 0 prints all). |
| `-o`       | Also print each result's plaintext. |
| `-m score` | Print only results scoring at least `score`. |
| `-M score` | Print only results scoring at most `score`. |
| `-h`       | Print the help. |
| `-v`       | Print the version. |

`-l` (language) has been removed: it did not change the results. It is still
accepted, with a warning.

## Methods

### ioc

This method uses Index of Coincidence for cryptanalysis. The Index of
Coincidence measures how likely it is to draw two random letters from a given
text. As correct settings are discovered, intermediary plaintexts should
approach the established Index of Coincidence value for its language.

Utilizing this method, it is possible to decrypt ciphertext with no known
settings in a short amount of time, given we know the language the source text
was written in. Each run varies one part of the key (one target), keeping the
rest from `-w`, `-p`, `-u` and `-s`, so cracking a whole key takes several runs.
English text has an Index of Coincidence of about 0.067 and German about 0.076;
random text about 0.038.

### ngram

Use n-grams for cryptanalysis. n-grams may be generated from a corpus using the [genngrams](../tools/genngrams.sh)
script. Scores are mean log10 probabilities: they are negative, and higher is
better.

### dict

Score 1 if the plaintext holds two words from the dictionary (`-d`), else 0.
Use it with `-x` for X-separated plaintext.

## Targets

| Target          | Description                                                                   |
| --------------- | ----------------------------------------------------------------------------- |
| `rotor[1-4]`    | Crack one rotor (Walzen), numbered left to right as in `-w`.                  |
| `rotors`        | Crack all rotor configurations.                                               |
| `position[1-4]` | Crack one initial rotor position, numbered left to right as in `-p`.          |
| `positions`     | Crack all initial rotor positions.                                            |
| `reflector`     | Crack the reflector (Umkehrwalze).                                            |
| `plugboard`     | Add the plug pair that scores best to the plugboard from `-s` (each run adds one). |
| `all`           | Crack everything at once (`ngram` method only). See [Joint search](#joint-search). |

## Joint search

The other targets crack one component while the rest are held fixed, so they
cannot be used when more than one component is unknown. The `all` target
searches rotor order, reflector, initial positions and plugboard together:

```shell
enigmacrack ngram all -n trigrams.txt ciphertext.txt
```

It works in two stages:

1. **Coarse stage.** Every rotor order, reflector and initial position is
   scored by the Index of Coincidence reached after hill-climbing the
   plugboard for up to `-P` moves (default 13), and the best `-k` are kept
   along with their plugboard estimates.
2. **Refinement stage.** The plugboard of each survivor is refined by
   hill-climbing on the n-gram score, starting from the coarse estimate.

Results are sorted best first; a correct solution scores far above the rest.

`-r` picks the machine: `3` rotors (default), `4` rotors from I-VIII, or `M4`,
which covers real M4 keys: Beta or Gamma at any position with B-thin or C-thin.
`-w` keeps the rotor order fixed instead (and sets the machine), and `-u` the
reflector, which makes the search far quicker: the README tutorial with both
takes about 10 CPU-seconds. `-s` gives the plugboard the search starts from.
`-p` is not used, since every start position is searched.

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

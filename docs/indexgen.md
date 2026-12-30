<h1 align="center">
  indexgen
</h1>

<h4 align="center">
  A rotor index generator for libenigma.
</h4>

## Usage

```shell
indexgen rotor_alphabet
```

Given a rotor alphabet, this tool generates forward and reverse index mappings
(EnigmaRotor.fwd_indices and EnigmaRotor.rev_indices), given a rotor's standard
alphabet. This is useful for implementing custom or obscure Enigma rotors. To utilize
these mappings, you need to modify libenigma - there is no way to directly use them
in `enigmacli` or `enigmacrack`.

`rotor_alphabet` is the letter each of A-Z is wired to, in either case, and
must hold each letter once. The forward table is printed first, then the
reverse table. For rotor I:

```shell
$ indexgen EKMFLGDQVZNTOWYHXUSPAIBRCJ
[4, 10, 12, 5, 11, 6, 3, 16, 21, 25, 13, 19, 14, 22, 24, 7, 23, 20, 18, 15, 0, 8, 1, 17, 2, 9]
[20, 22, 24, 6, 0, 3, 5, 15, 21, 25, 1, 4, 2, 10, 12, 19, 7, 23, 18, 11, 17, 8, 13, 16, 14, 9]
```

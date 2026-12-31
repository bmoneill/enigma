<h1 align="center">
  enigmacli
</h1>

<h4 align="center">
 A CLI Enigma simulator.
</h4>

## Usage

```shell
enigmacli [-q] [-r] [-w rotors] [-p positions] [-R rings] [-u reflector] [-s plugboard]
enigmacli -h | -v
```

`enigmacli` encrypts standard input to standard output. It prints the settings
to standard error first, so the output holds only the text and can be piped or
saved. Letters keep their case, and everything else passes through unchanged.
The Enigma is symmetric, so the same settings decrypt.

The following options are supported:

| Flag            | Description |
| --------------- | ----------- |
| `-w rotors`     | Rotors (Walzen), left to right (e.g. `'I II III'`). |
| `-p positions`  | Start position of each rotor, left to right (e.g. `'ABC'`). |
| `-R rings`      | Ring settings (Ringstellung), left to right, as letters (`'BUL'`) or numbers (`'2 21 12'`). |
| `-u reflector`  | Reflector (Umkehrwalze): `A`, `B` or `C`, or `B-thin` or `C-thin` for an M4. |
| `-s plugboard`  | Plugboard (Steckerbrett) pairs (e.g. `'ABCDEF'`). |
| `-r`            | Random settings (printed to standard error). |
| `-q`            | Do not print the settings. |
| `-h`, `--help`  | Print the help. |
| `-v`, `--version` | Print the version. |

Rotors and positions are listed **left to right**, as in historical key sheets:
the last rotor is the right-hand (fast) one. `-w` takes 3 or 4 different rotors
(I-VIII). Without it, the rotors are I II III. For an M4, list Beta or Gamma
first and use a thin reflector (`-w 'Beta II IV I' -u B-thin -p AAAA`). Plugboard
pairs may not repeat a letter. Invalid settings are reported, nothing is
encrypted, and the exit status is 1.
Without `-R`, every ring is at A (01), and `-r` leaves them there. When a ring is
not at A, the printed settings end with the ring settings, as in
`II IV V|BLA|B|AVBSCG|BUL`.

Here is an example encryption/decryption with a custom rotor/plugboard configuration:

```shell
$ echo HELLO | enigmacli -s "ABCD" -w "I II IV" -u "B" -p "XYZ"
I II IV|XYZ|B|ABCD
NUCUG
$ echo NUCUG | enigmacli -q -s "ABCD" -w "I II IV" -u "B" -p "XYZ"
HELLO
```

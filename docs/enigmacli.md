<h1 align="center">
  enigmacli
</h1>

<h4 align="center">
 A CLI Enigma simulator.
</h4>

## Usage

```shell
enigmacli [-s plugboard] [-w rotors] [-p rotor_positions] [-u reflector]
```

`enigmacli` reads from stdin and outputs to stdout by default, and is case-agnostic.

The following options are supported:

| Flag | Description                                                      |
| ---- | ---------------------------------------------------------------- |
| `-p` | Set the initial rotor (Walze) positions (e.g. `'ABC'`), one per rotor |
| `-s` | Set the plugboard (Steckerbrett) configuration (e.g. `'ABCDEF'`) |
| `-u` | Set the reflector (Umkehrwalze) (e.g. `'B'`)                     |
| `-w` | Set the rotor (Walze) configuration (e.g. `'I II III'`)          |
| `-r` | Generate a random Enigma configuration.                          |

Rotors and positions are listed **left to right**, as in historical key sheets:
the last rotor is the right-hand (fast) one. `-w` takes 3 or 4 different rotors
(I-VIII). Without it, the rotors are I II III. Plugboard pairs may not repeat a
letter. Invalid settings are reported and nothing is encrypted.

Ring settings and the M4's Beta and Gamma rotors and thin reflectors are not
supported.

Here is an example encryption/decryption with a custom rotor/plugboard configuration:

```shell
$ enigmacli -s "ABCD" -w "I II IV" -u "B" -p "XYZ"
I II IV|XYZ|B|ABCD
HELLO # user input
NUCUG # output
$ enigmacli -s "ABCD" -w "I II IV" -u "B" -p "XYZ" # same configuration
I II IV|XYZ|B|ABCD
NUCUG
HELLO
```

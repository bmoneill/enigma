#!/usr/bin/env python3
# Generate index tables for a given rotor alphabet
# Usage: indexgen rotor_alphabet

import string
import sys

ALPHABET = string.ascii_uppercase


def generate_indexes(rotalpha):
    """Return the forward and reverse index tables of a rotor wiring.

    rotalpha is the letter each of A-Z is wired to: a permutation of A-Z, in any case.
    """
    rotalpha = rotalpha.upper()
    if sorted(rotalpha) != list(ALPHABET):
        raise ValueError("the rotor alphabet must hold each letter A-Z exactly once")

    fwd = [ALPHABET.index(c) for c in rotalpha]
    rev = [0] * 26
    for i, out in enumerate(fwd):
        rev[out] = i
    return fwd, rev


def usage(out):
    print("Usage: %s rotor_alphabet" % sys.argv[0], file=out)


def main():
    if len(sys.argv) == 2 and sys.argv[1] in ("-h", "--help"):
        print("This script generates rotor index mappings, given a rotor alphabet.")
        print("This is a part of the Enigma project <https://github.com/bmoneill/enigma>.")
        print("")
        usage(sys.stdout)
        return 0
    if len(sys.argv) != 2:
        usage(sys.stderr)
        return 1
    try:
        fwd, rev = generate_indexes(sys.argv[1])
    except ValueError as e:
        print("%s: %s" % (sys.argv[0], e), file=sys.stderr)
        return 1
    print(fwd)
    print(rev)
    return 0


if __name__ == "__main__":
    sys.exit(main())

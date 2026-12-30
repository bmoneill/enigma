#!/bin/bash
# ngram generator
# usage: genngrams n file
# Prints n-gram counts to stdout. The first line of output is "n lettercount".
# N-grams are counted within words: anything that is not a letter separates words.

set -euo pipefail

usage() {
  echo "Usage: $0 n file"
  echo "Counts the n-grams (n = 2, 3 or 4) of the words in file, for libenigma and enigmacrack."
}

if [[ $# -eq 1 && ( $1 == -h || $1 == --help ) ]]; then
  echo "This script generates n-grams from a given file."
  echo "This is a part of the Enigma project <https://github.com/bmoneill/enigma>."
  echo ""
  usage
  exit 0
fi

if [[ $# -ne 2 ]]; then
  usage >&2
  exit 1
fi

n=$1
f=$2

if [[ ! $n =~ ^[2-4]$ ]]; then
  echo "Error: n must be 2, 3 or 4 (libenigma reads only these): $n" >&2
  exit 1
fi

if [[ ! -f $f || ! -r $f ]]; then
  echo "Error: cannot read file \"$f\"" >&2
  exit 1
fi

export LC_ALL=C
letters=$(tr -cd '[:alpha:]' < "$f" | wc -c | tr -d ' ')
if [[ $letters -lt $n ]]; then
  echo "Error: \"$f\" has fewer than $n letters" >&2
  exit 1
fi

echo "$n $letters"
tr -cs '[:alpha:]' '\n' < "$f" | tr '[:upper:]' '[:lower:]' | awk -v n="$n" '{
  for (i = 1; i <= length($0) - n + 1; i++) {
    print substr($0, i, n)
  }
}' | sort | uniq -c | sort -k1,1nr -k2,2 | sed 's/^[[:space:]]*//'

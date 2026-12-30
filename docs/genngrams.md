<h1 align="center">
  genngrams
</h1>

<h4 align="center">
  An N-Gram Generator
</h4>

## Usage

```shell
genngrams n file
```

This script counts the n-grams in a text file. `n` is the n-gram size: 2, 3 or
4, the sizes libenigma reads. N-grams are counted within words, and anything
that is not a letter (spaces, tabs, punctuation, digits) separates words. If
your ciphertext has no word breaks, remove them from the corpus first
(`tr -cd '[:alpha:]'`) so n-grams across words are counted too.

Errors (a bad `n`, an unreadable file, a file with too few letters) are printed
to standard error with exit status 1.

## Output

Output is formatted like so:

```plaintext
n lettercount
count ngram
count ngram
...
```

Where:

- `n` is the number of characters in each N-Gram,
- `lettercount` is the number of letters in the input text,
- `count` is the number of occurrences of the given N-Gram (most common first),
- and `ngram` is the N-Gram value.

The output can be directly used by `libenigma` and `enigmacrack`.

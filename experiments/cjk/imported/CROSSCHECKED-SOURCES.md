# Additional native spelling sources

The two tracked `*-crosschecked-long.tsv` files are a reproducible, unreviewed
inventory, not published gameplay dictionaries. Each has 4,000 unique
7–20-letter, NFC, lowercase surface spellings that occur **verbatim** in
the spelling dictionary and in the 2018 FrequencyWords corpus list with at
least five occurrences. Columns: spelling, corpus occurrence count,
1-based dictionary file line. No definitions, suffix generation, invented
words or accent stripping were used. These counts precede deduplication
against the existing game packs, Hunspell validation and glyph checking.

Spelling dictionaries: wooorm/dictionaries commit
`8cfea406b505e4d7df52d5a19bce525df98c54ab`.

- Turkish index.dic: `8462432906aded651c05dedc13c3b5f127035837`;
  index.aff: `c663303c9a9c0549c4ec825a1840249c5ab67601`;
  license: `31821280dc22483b1df9974d941472501a564f30` (MIT,
  Harun Reşit Zafer; exact notice retained).
- Greek index.dic: `e490e628150303209f174d806f74708d46b7ca2a`;
  index.aff: `c85beebd333105355340dcd434f8286460b3e285`;
  license: `c67a49438619db7709c80161b7faf6f2e537fa3c` (MPL 1.1 /
  GPL 2.0 / LGPL 2.1, see exact retained notice and original source).
  The source and any derived data must be redistributed under applicable
  upstream terms, separately identified from WordPass code.

Immutable source files:
https://github.com/wooorm/dictionaries/tree/8cfea406b505e4d7df52d5a19bce525df98c54ab/dictionaries/tr
https://github.com/wooorm/dictionaries/tree/8cfea406b505e4d7df52d5a19bce525df98c54ab/dictionaries/el

Corpus: FrequencyWords by Hermit Dave, commit
`525f9b560de45753a5ea01069454e72e9aa541c6`,
2018 OpenSubtitles-based frequency lists. Content CC BY-SA 4.0,
https://creativecommons.org/licenses/by-sa/4.0/ ; source README
https://github.com/hermitdave/FrequencyWords/blob/525f9b560de45753a5ea01069454e72e9aa541c6/README.md .
The two TSV inventories are filtered extracts, with line-number annotation,
and are provided under CC BY-SA 4.0 for the corpus-derived selection/counts
subject also to the separate spelling-data license notices.

- Turkish full list blob: `a57a6d386ac8cafcd39eca82968877ad222ceac1`;
  359,235 distinct lowercase spellings 2–20 letters in dictionary;
  133,398 also in corpus at least twice; 94,742 at least five times;
  117,346 of the >=2 intersection have 7–20 letters.
- Greek 50k list blob: `d715cf3a3482b240dca8b167569b9994f6601952`;
  807,439 distinct lowercase spellings 2–20 letters in dictionary;
  35,988 also in the 50k list at least twice (all at least five times);
  27,574 have 7–20 letters.
- Greek full list blob `3bb8a697f5f814c2082c9d062dd01be2e2fa6cf9` is
  reserved for the automated intake; the full list exceeded the connector's
  response limit and was not counted here.

These are **source intersections**, not additions to playable totals.
The full-list automated pass should use exact pinned bytes, Hunspell, existing
base/glyph checks, and a separately labeled definition-unavailable record.
Keep all previously published definitions and word IDs intact. Do not
include the new source-derived records in a release until attribution and
redistribution requirements have been reviewed.

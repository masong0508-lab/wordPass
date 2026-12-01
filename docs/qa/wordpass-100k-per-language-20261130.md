# 100,000 new words per language: expansion checkpoint

Baseline: 4579db87e681ebf5d6d12d6d688ff7310f7821d9, with the dictionary counts from the last verified 21-language ROM at d1bcae5. Count only new, distinct playable word paths; source-attested inflections count, duplicate spellings do not. The total requested increase is 2,100,000, to at least 4,639,358 entries.

| Language | Baseline | Candidate | Minimum goal |
|---|---:|---:|---:|
| English | 183419 | 183419 | 283419 |
| Spanish | 188926 | 188926 | 288926 |
| French | 146690 | 146690 | 246690 |
| German | 167158 | 167158 | 267158 |
| Italian | 213295 | 213295 | 313295 |
| Portuguese | 220000 | 220000 | 320000 |
| Dutch | 220000 | 220000 | 320000 |
| Swedish | 220000 | 220000 | 320000 |
| Polish | 220000 | 220000 | 320000 |
| Danish | 202198 | 202198 | 302198 |
| Finnish | 220000 | 220000 | 320000 |
| Russian | 100000 | 200000 | 200000 |
| Ukrainian | 100000 | 200000 | 200000 |
| Simplified Chinese | 25000 | 25000 | 125000 |
| Traditional Chinese | 25000 | 25000 | 125000 |
| Japanese | 25000 | 25000 | 125000 |
| Korean | 25000 | 25000 | 125000 |
| Hindi | 15662 | 15662 | 115662 |
| Indonesian | 8151 | 8151 | 108151 |
| Turkish | 7832 | 7832 | 107832 |
| Greek | 6027 | 6027 | 106027 |
| **Total** | **2539358** | **2739358** | **4639358** |

Russian and Ukrainian candidates are generated from the pinned LibreOffice Hunspell sources already used for the baseline. Preserve every original word, common tier, spelling mask, themed password pool and tile bag. New words are uncommon-tier, selected for playable lengths and compact storage, not claimed to be frequency-ranked or editorially reviewed. Each candidate adds exactly 100000 words. CI checks their exact SHA256 hashes before staging, and checks the linked original-DS memory reserve and ROM size independently. Historical 13/16-language builds still use the original packs.

The checkpoint compatibility regression compares 128 seeded opening shelves per language, with identical starting boards and matching prior checkpoint tags. New words may change subsequent legal moves, hints and scores. The old emulator harness had a zero-length slice failure; it now reads each chain byte explicitly. Local host tests passed; a new linked-ROM and emulator result is required before distributing a verified ROM. No physical DS performance claim is made.

Remaining work: the 11 Latin dictionaries must grow within a constrained main-memory budget (including linked English data). The eight CJK2 packs have a 32768-record format limit and 16-bit record indices; they require a bounded larger storage/index design, including safe save and Daily compatibility and original-DS memory checks. Obtain pinned, appropriately licensed additional source data for each language, preserve old records, and audit playable glyphs, translations and normalization collisions before counting additions. Target counts are minimum goals, not permission to fabricate entries. Nineteen languages remain below their expansion goals. The candidate is not a fully verified 21-language expansion release.

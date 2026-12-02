# Legendary shelves — December 1, 2026

After completing the original tutorial or clearing a Classic shelf, hold L+R and press X on the title. Select one of the three shelves with L/R, trace or tap adjacent tiles, submit with A or SUBMIT, backtrack with B or clear with Y/CLEAR, and return with START.

The three special challenges use 51, 45 and 55 tiles respectively: Peacock's literary coinage, pneumonoultramicroscopicsilicovolcanoconiosis, and the first 56 letters of Hamlet's Act III, Scene I soliloquy (spaces/punctuation removed and QU combined). They have guaranteed adjacent routes with eight orientation variants, and use independent achievement markers alongside the existing settings file. A valid full chain is required; partial and duplicate-cell chains cannot earn an award. No FAT means session-only awards. These shelves are not ordinary vocabulary entries or ranked Classic/Daily runs. The original settings, WPD3/WPD4 formats and 20-tile standard limits are unchanged.

Host verification: gcc C11 with -O2 -Wall -Wextra -Wshadow -Werror passed 768 boards, exact spelling, adjacency, backtracking and marker corruption checks. Local copies of legendary.h, legendary.c and legendary_test.c matched Git blob hashes 3b5468023e088dac134fbfe85f1e33f8cc2c26d9, 3c77bad1feb9005f7c56d900ac87436ec87d8e63 and 19b9396c24ce835fb3f21bced2696908d760ab42. The test is now in make check. ARM9 linked build, input/render emulator testing and physical-hardware validation are still required.

## Probability

Source text: https://www.folger.edu/explore/shakespeares-works/hamlet/read/3/1/

The first 56 letters are tobeornottobethatisthequestionwhethertisnoblerinthemindt. This is 55 physical tiles because of QU. A fresh ordinary 56-tile shelf draws from a single 100-tile English bag without replacement; the sequence needs 11 T, 5 H and 3 B against maxima 6, 3 and 2. Its chance is therefore exactly zero for that opening deal, even before adjacency. Later refills and specially planted shelves are different models.

For a hypothetical independent with-replacement model, condition on QU being enabled in the rare rotation (probability one half); use weight/100 for each tile including the two active rare tiles. A particular directed 55-cell path has probability 4.257613313394639e-69 averaged across the rotation. At most 56*6*5^53 directed non-revisiting paths exist by the degree bound, so the union bound is 1.588238511041727e-29, at most one in 6.2962835433583535e28. Actual probability would be smaller and is not an exact game RNG result.

## Long-word vocabulary

Ten new curated recognition entries append to the earlier Latin long-word table. The 11 Latin intake jobs can now independently spell-check source candidates up to 64 letters and 56 physical tiles; the two Cyrillic imports preserve source-attested 21–56-letter forms with original orthography; eight native imports preserve 7–36-tile words. Generated inventories carry source provenance and hashes via the existing manifests. They remain outside playable vocabulary totals until their engine integration and source review are complete. The 200,000 playable-words-per-native-language target remains unchanged. No new source inventory totals or new ROM are claimed by this report.


## Follow-up: The Immortal Bard and further source intake

The fourth legendary shelf is the 56-tile extract from Coriolanus, Act V,
Scene VI: “Forced to scold. Your judgments, my grave lords, must give this
cur the…” (public-domain text; 56 letters, no QU tile). It keeps award IDs
0–2 unchanged and assigns ID 3 to The Immortal Bard. L/R selects the shelf
after the existing tutorial/Classic unlock; X regenerates its layout.
A bounded 192-step endpoint-reversal mixer retains an adjacent path visiting
all 56 cells exactly once. The fourth shelf gives no per-letter correctness
hints. A rejected submission now shows an explicit retry message.

Local C11 host regression passed 1,024 cases (256 seeds per challenge),
with adjacency, unique cells, exact spelling, backtracking, layout diversity
and separate award persistence checks. Exact Git blobs checked locally:
`a82243087376a703f19cf2f6f935dc81da1cef9f` (legendary.h),
`2b0b20bb3d74638a4acd3f7cd73b0f7c2f591b8d` (legendary.c),
`73e500269f262f7e89d380fe16329a32a016ad8e` (legendary_test.c).
ARM9 link, DS input/render integration and emulator performance remain unverified.

The extended Latin recognition table now contains 177 entries: the preceding
61 plus 116 distinct 21+-letter English words selected from the retained,
public-domain ENABLE list, blob `15995c93b39f88c2b1c5992721efedba90e7394a`.
These do not expand ordinary 20-tile board play or WPD3.

The separate native candidate workflow now optionally admits explicitly
attested noun, adjective and verb forms for Greek, Turkish, Indonesian,
Hindi and Korean, with same-POS unambiguous parent meanings, source sense IDs,
deduplicated tile paths and existing glyph and pack-budget gates. It never
generates suffix combinations or counts an inventory as playable vocabulary.
The original base packs and earlier selections are unchanged. New candidate
counts and full ROM CI have not been verified.


## Follow-up: full-field manual Classic candidate

`WP_LONG_CLASSIC=1` enables manual chains through all 56 cells and
recognition through 64 letters on the eleven Latin-script languages.
This is limited to Classic, Full library, non-training play; English
also requires Both spellings until extended variant metadata exists.
Every candidate must match an actual entry in the active dictionary.
Long chains use the original scoring, repeat penalty, fire, clue and
gravity rules. The original WPD3 length and 20-tile automatic hint
search remain unchanged. A separate 4096-node exact-target fallback
screens letter counts and prevents a known long-word-only shelf from
being declared dead; exhausting that budget is treated as unknown.
The extended HUD wraps accepted words and abbreviates narrow summaries.
Legacy settings are unchanged: lifetime word/rare counters include
accepted long words, but the legacy saved longest-word/best-word fields
retain records of 20 letters or fewer. Full long records remain in
the current shelf's live word history; a persistent extended lifetime
record remains future work.

Default builds now reject a recognized spelling that exceeds the live
word buffer, avoiding the previously unsafe recognition-to-ledger path.
No historical dictionary, theme pool, achievement ID or saved layout
has been replaced.

Build locally with `make clean` followed by the existing 21-language
build command plus `WP_LONG_CLASSIC=1`. The sourced ROM workflow
includes a separate artifact named
`wordPass-21-language-long-classic-candidate`, with the original
21-language main candidate retained. Added host and DeSmuME regression
tests check the planted 51-letter chain, scoring, full ledger,
mode restrictions, and Qu buffer limits. These tests and the linked
memory/ROM audit are configured but their results have not yet been
verified. This pass integrates the earlier 177 recognition entries;
it does not claim additional sourced dictionary counts.


## Follow-up: persistent extended Classic records (2026-12-02)

The opt-in `WP_LONG_CLASSIC=1` configuration now saves the longest extended
word and highest-scoring extended word independently for each of the eleven
Latin-script language IDs. Only successfully submitted, non-practice Classic
words longer than the legacy 20-letter ceiling can update these records. The
ledger's top LCD wraps the full spellings and displays the sidecar save status.
The existing WPS2 file, ordinary career fields, four legendary awards,
published word lists and default ROM remain unchanged.

Two alternating WLC1 files (`wordPass.cfg.lw0` and `wordPass.cfg.lw1`) have
fixed little-endian fields, generation numbers, validated zero-padded
spellings and an FNV checksum. Writes target only the inactive slot, then
re-read the exact image before marking it current. A damaged or truncated
latest slot falls back to the older valid slot. A failed write retains
the in-memory record for a subsequent retry. These are file-level recovery
measures, not a guarantee against all physical card or power failures.

The standalone module and test were compiled locally with gcc C11, -O2,
-Wall, -Wextra, -Wshadow, -Werror and address/undefined-behavior sanitizers.
Tests passed for language isolation, independent longest/best records,
invalid inputs, two-slot recovery, failed-write retry and unchanged legacy
settings bytes. The tested final Git blobs are:

- `ce08308d98bfca29c4e061be51b52193478db9dd` (long_career.h)
- `a055a702bfd28cfc3836551c4f25a35f50dc0275` (long_career.c)
- `3f0a5ffc1ac19ba3a0c6b8376985c171c3ec7e46` (long_career_test.c)

The test is now included in make check. The main-loop and renderer wiring
has not yet been tested on the linked Nintendo DS ROM; the extended record
screen labels are currently English. No new source-backed vocabulary counts
or ROM artifacts are claimed in this follow-up. The eight CJX2 native
dictionary candidates still require verified source intake results and a
separate approved staging/budget profile before release.

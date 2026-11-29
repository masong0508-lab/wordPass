# WordPass native vocabulary and playability pass — November 29, 2026

This pass continues main from `09246ec4738bf4f4122707e8ef20bbbf79ff1510`.
It retains every language, the previous released content, save identities and
historical Daily vocabulary boundaries. The design and implementation plan are
in `docs/superpowers/` under `2026-11-29-wordpass-playability-expansion`.

## Vocabulary

| Dictionary | Previous records | Appended forms | Current records |
|---|---:|---:|---:|
| Greek | 4,276 | 1,751 | 6,027 |
| Turkish | 7,095 | 737 | 7,832 |
| All eight native dictionaries | 135,184 | 2,488 | 137,672 |

The additions are source-attested noun/adjective declensions from the same
checksum-pinned Greek and Turkish Kaikki snapshots used by the previous release.
They are appended after the complete earlier selections. The importer requires
a single qualifying parent with the same part of speech and the exact source
sense and meaning of an existing selected record. Legacy records without an
explicit source identity cannot qualify new parents. Multiple eligible meanings
within or across parent entries, multiple qualifying parents for a form spelling,
unsupported or unknown tags, regional/old
forms, invalid readings and definitions exceeding the format limit are excluded.
It never generates suffixes or shortens a meaning to make it fit.

The new TSV identifier retains both source sense IDs. The word's reading remains
native or source-romanized, and its English definition explicitly labels the
grammatical form before the complete source-derived parent meaning. Original
selected TSV files are unchanged. Reproduction and attribution are documented
in `experiments/cjk/imported/NOTICES.md`.

`published_expanded_09246ec.json` was generated from successful main-build asset
`15298972809`, SHA-256
`25ccef9b95c90cb492c31f1bd65b692b4a4bdc814710d178a9e6ea3cdeee824f`.
The downloaded artifact digest and ZIP integrity were verified before extracting
these independent record/glyph/UI pins. The extended preservation suite passes
for all 135,184 earlier records as an unchanged prefix and for every preceding
glyph, UI strip and ASCII font. It also retains the original 1,539-record checks.

All eight generated CJK2 packs round-trip through the production C reader.
The largest calculated resident native-pack allocation remains 877,510 bytes;
the Greek and Turkish increases stay below that existing maximum. This excludes
other game allocations and is not a measurement of runtime free memory.

## Gameplay

### Continuous touch selection

Held native-language word strokes now sample every crossed pixel segment using
the same visible tile rectangles. Fast vertical drags select crossed adjacent
tiles, and reverse strokes shorten the chain. An opened empty hole blocks the
rest of that gesture until release. Revealed diamonds remain playable. Gutters,
panel actions, retouch, clear suppression and armed-peel cancellation retain
their distinct behavior.

The constant-time hit calculation matches the former rectangle scan at all
49,152 touch-screen coordinates. Each held segment takes at most 255 pixel
steps. The production-input harness contains ten regression scenarios. Review
found and fixed a boundary case in which a stroke leaving the board could skip
crossed tiles or bypass a hole on re-entry. The emulator script now exercises
fast strokes, reversal, open holes, overshoots and release/retouch for every
native language it tests.

### Fire-aware hints

When the next accepted word advances fire, Hint first looks for a legal word
clearing every visible flame that would leave the board, including flames above
open-hole chimneys. It shares landing geometry with the real fire step and does
not inspect unrevealed password positions. The additional search has 12,000 DFS
visits; the original urgent-flame and ordinary passes remain as fallback. The
combined due-turn ceiling is 48,000 visits. A safe word beyond this bounded
search is not guaranteed to be found.

Three baseline fixtures selected a losing word despite a saving alternative.
The revised search survives each, plus a case where surviving fire lands on a
newly refilled tile. Tests cover impossible combinations, revealed diamonds,
hidden-state/RNG invariance, fire-off/training and non-due turns. All 768 existing
reference comparisons keep their non-due hint selections and search counts.
These are bounded-work checks; no new FPS or physical-device latency result is
claimed.

## Validation and delivery

The ordinary `make check` now includes the production-input and native fire
regressions. The integrated-language asset job includes source-policy tests and
the full earlier-expansion preservation check. Existing 13/16/21-language build,
memory audit, native-script gameplay/save, corruption fallback and retail gates
remain enabled. The ROM and its matching ELF must come from the exact successful
main commit, with a matching checksum and packed-language audit.

The full host suite, source-policy tests, generated-pack round trips and prefix
preservation checks passed during this pass. The focused input tests also passed
UBSan, and the fire/recovery tests passed ASan/UBSan with LeakSanitizer disabled
because this local executor runs under ptrace. Separate review approved the two
gameplay fixes after the overshoot correction. The published package's evidence
records the final GitHub build and emulator results; this document does not
substitute a source check for a ROM or hardware test.

Final source review caught ambiguity within parent entries, mismatches with the
previously selected part of speech, and forms with multiple qualifying parents.
Five added policy regressions reproduced those failures and now pass. The
reviewer independently verified the source identities and meanings of all 2,488
regenerated additions and approved the corrections. There are 20 offline
source-policy and supplement tests in total.

Physical Nintendo DS testing and comprehensive native-language editorial review
remain outstanding. Greek (6,027 entries) remains the smallest native pack;
future additions should continue to use pinned, renderable, source-attested
vocabulary and preserve all existing indices.

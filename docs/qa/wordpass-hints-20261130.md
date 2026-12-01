# Native hint and clue navigation pass — November 30, 2026

Baseline: `d1bcae5548828bb3a53d62f1737e9dc3e254ee94`. This update changes
native board gameplay only: no dictionary, glyph, UI label pack, language ID,
Daily generation, scoring, or save-format changes.

## Hint search

The root index now contains a fixed 64-slot glyph table (256 extra stack bytes).
Each entry stores a codepoint, first sorted root and visible tile multiplicity.
At most 36 entries are occupied. Impossible candidates—including repeated
characters with too few distinct tiles—are rejected before entering the DFS.
Opened empty holes never count as tiles; revealed diamonds do. Dictionary
order, feasible root order, adjacency and fire priority remain intact. Removing
impossible work can expose a valid earlier candidate previously hidden by the
visit cap. The existing 36,000 non-due / 48,000 due DFS caps are unchanged.

A 129-word adversarial fixture now reaches the saving final word after 128
impossible candidates. A geometry-only fixture still reaches the old caps.
All 768 starter reference paths match exactly. On 1,024 seeded boards drawn
from the eight unchanged expanded packs (128 per locale), both versions return
legal hints; the previous version visits 2,405,438 nodes and the new version
641,089. This is a host-side search-work measurement, not Nintendo DS FPS or
hardware latency. Reproduce with the generated packs from the verified release:

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -DCJ_HINT_TEST \
  -Iexperiments/cjk/source -Inative-packs \
  experiments/cjk/test_hint_packs.c experiments/cjk/source/cjk_core.c \
  experiments/cjk/source/cjk_pack.c -o /tmp/wp-hint-packs
/tmp/wp-hint-packs native-packs
```

## Clue navigation

SELECT on an integrated native board cycles existing useful numbered clues for
free. It prefers a clue whose visible remaining count is zero or equals the
number of covered neighbors, falls back to an unresolved published clue, and
skips clues without an inspectable neighbor. The currently focused clue is
considered last to prevent trapping the user on a single decisive clue.
It never opens a tile or changes score, heat, turn, word selection or RNG.
SELECT during a stylus gesture is ignored, and existing keys retain priority.
The native footer advertises the shortcut without changing the packed labels.
The host input harness and native emulator test cover cycling and state
preservation. The emulator test additionally checks settled VRAM-bank equality.

## Verification boundary

Local host rules, dictionary/pack tests, input tests, guide and translation
checks completed; the focused native hint/fire/input tests also passed.
The Nintendo DS toolchain is not installed in this local environment. A new
ROM must be built and the updated emulator test run by GitHub Actions before
calling this a verified playable build. No new vocabulary is claimed; expansion
requires additional pinned source records and editorial checks.

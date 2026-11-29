# WordPass vocabulary and native playability pass

## Intent and authority

Continue the user's requested improvements, expansions, optimizations and playability work on WordPass. Their standing instruction is to preserve prior content, develop directly on main and deliver the resulting ROM. This pass starts at `09246ec4738bf4f4122707e8ef20bbbf79ff1510`; the unmodified `make check` suite passed locally on November 29, 2026.

## Approach

Keep the existing Nintendo DS engine and CJK2 pack format. Expand the two smallest native dictionaries (Greek and Turkish) with explicitly sourced noun/adjective grammatical forms that fit the existing two-to-six tile limit. Append separately pinned selections after all existing records. Use the existing input and hint APIs to repair two reproduced gameplay problems.

Increasing the maximum word length would raise the resident size of every word record and change layouts throughout the engine. Adding unsourced lists would weaken definition quality. Neither is needed for this pass. The selected approach preserves current formats, language identities, released word order, and historical Daily vocabulary.

## Vocabulary requirements

- Retain all 135,184 existing native records in order, including their readings and meanings. Retain the independent 1,539-record original-prefix and glyph checks.
- Reuse the already-pinned Greek and Turkish Kaikki snapshots and notices. Verify their exact compressed hashes before importing.
- Add only explicitly tagged, modern noun/adjective inflections whose single parent lemma resolves to an accepted, existing spelling with the same part of speech. Reject ambiguous parent meanings, names, obsolete/regional/offensive forms, unsupported scripts, missing source IDs, invalid text and unrenderable glyphs.
- Definitions identify the grammatical form and retain the complete source-derived parent meaning within the existing metadata limit. Do not manufacture words, infer suffixes or truncate definitions to admit a row.
- Preserve existing selected TSV files byte for byte. New supplemental TSVs and their checksums/counts are recorded in `SOURCES.json`; builds remain offline and deterministic.
- Keep the 32 MiB expanded-ROM maximum and 65,536-byte minimum static reserve. No language IDs, save record layouts or Daily cutoff dates change.

## Native gameplay requirements

### Fire-aware hints

The unmodified hint search can choose AB through one of two bottom flames and lose, although BC clears both and survives. When the next accepted word will advance fire, first search for a word covering every visible flame that would leave the board through the bottom or an open-hole chimney. Search remains bounded. If no such word is found, retain the existing urgent-flame and ordinary-word fallback. Hints must not change RNG, hidden password state, score, turns, heat or flame positions. Training, fire-off play and turns without imminent fire retain existing selection order.

### Stylus continuity

A held stylus jump from `(18,20)` to `(18,95)` currently selects only the first tile. Sample the segment between consecutive held touches so crossed adjacent tiles join the chain, with backtracking following the existing `cjAdd` rules. A hole or inaccessible tile must block the stroke; never invent a route around it. Keep touch-button isolation, release/retouch behavior, armed-peel cancellation and suppression intact. Match the visible tile rectangles and gutters exactly; any faster hit test must be exhaustively equivalent to the previous one.

## Delivery and validation

Add regressions that fail on the baseline before implementation. Run the full native suite, source-policy and pack-preservation checks, clean 21-language build, ROM/memory audits and relevant emulator gameplay/save tests. An independent review checks the combined changes. Publish by fast-forwarding main only after verifying the current head and host tests; use the exact resulting main build for the package. Keep the earlier release intact and report any verification limits explicitly.

# WordPass recovery and dictionary expansion

## Intent and authorization

Continue the user's request to expand WordPass and recover all available work.
The user has authorized implementation, verified updates directly to main, and
delivery of the resulting ROM. Keep existing releases and all historical source.
Implementation choices below are engineering decisions for that request.

Baseline: `05ac36fd9ed4ff4b7906a73d46decedfbcca277b`. Its complete GitHub build
and extended retail emulator suite passed before this pass began implementation.

## Recovery findings

The audit covered 97 remote branches, 95 PR heads, 754 reachable commits, 2,267
Git blobs, 22 scratch workspaces, eight matching local source/build copies and
77 saved WordPass artifacts. No additional active feature or the previously
claimed 114,996-word expansion was located. Older closed PRs 13/16/17/19 have
their source, data, tests and docs intact in merged PR20. Intentional spelling
corrections must not be undone. Preserve PR95's original generator and design
as explicitly historical source beside its already recovered vocabulary/UI.

The expansion here is newly implemented work from the verified baseline, not
a claim that the unlocated expansion was recovered.

## Chosen approach

Increasing the existing fully loaded CJK1 pack limit would duplicate all text
in the DS heap and leave linear word lookup too expensive. Replacing the game
engine would create unnecessary compatibility risks. Keep the game engine and
published word order, add an indexed CJK2 storage format, and read explanatory
text from ROM only when the displayed word changes. CJK1 remains supported.

## Content and provenance

- CC-CEDICT supplies paired simplified/traditional Chinese and source Pinyin.
- JMdict basic English supplies Japanese forms, applicable kana readings and
  English senses; honor reading and sense restrictions.
- Pinned Kaikki English-Wiktionary language snapshots supply Korean, Hindi,
  Indonesian, Turkish and Greek lexical entries. Document their deprecated
  processed-snapshot status; do not mix in other fields or inflection tables.
- Prefer the first applicable unflagged source meaning. Keep it complete up
  to 255 ASCII bytes; wrap/ellipsize its display, not the stored definition.
- Source readings may be UTF-8 BMP text up to 63 bytes. Preserve diacritics and
  Japanese kana; never invent readings. Missing optional readings may be empty.
- Native spelling stays NFC and retains distinctions such as Turkish dotless
  i and Greek accents. Hindi uses complete existing orthographic units.
- Retain lexical lemmas with 2..6 playable units; exclude explicit form/variant,
  obsolete, rare, dialect, abbreviation, misspelling and proper-name entries.
- Rank eligible new entries using pinned wordfreq 3.1.1 exact whole-word
  frequency, with source priority and a deterministic tie break. Frequency-key
  folding never changes the emitted spelling. Aim for up to 25,000 total
  records per locale, reducing that target if the final ROM budget requires it.
- Commit deterministic compressed selected TSVs, source checksums, counts,
  filters, ranking version and attribution. Builds consume those checked-in
  selections and do not depend on a mutable download URL.
- Check every added native unit and non-ASCII reading glyph with the actual
  Noto fonts; reject unrenderable additions before counting them as playable.

## CJK2 binary contract

Little-endian header is `<4sHHHHIII>` (24 bytes): magic `CJK2`, word count,
glyph count, UI count, zero flags, FNV-1a payload checksum, metadata byte count,
and a zero reserved u32. Count is 1..32768, glyphs 1..8192; file is at most 4 MiB.

Payload sections in order:

1. `count` records `<6HBx>` (14 bytes): six padded u16 tile IDs, length 2..6,
   zero padding byte. Unused tile IDs are zero.
2. `count` u16 word indices sorted lexicographically by actual tile IDs and
   then length, with original record index as the tie break.
3. `count+1` u32 metadata offsets relative to metadata start; first is zero,
   last equals metadata bytes and each record span is strictly positive.
4. `glyphs` existing 34-byte glyph records, strictly ordered by code point.
5. `ui_count` existing 30-byte UI records, followed by the 950-byte ASCII font.
6. Metadata records `reading UTF-8 + NUL + English ASCII meaning + NUL`, with
   no extra padding; reading <=63 bytes and meaning 1..255 bytes.

The runtime allocates CjWord descriptors plus sections 2..5. It streams and
validates all records/checksum/metadata during load, then retains one open file
and one small reading/meaning cache. No dictionary text pool stays in RAM and
no per-frame file read occurs for an unchanged word. Validate overflow, every
offset, order permutation, glyph coverage, UTF-8 and terminators before play.
Definitive failures retain the existing disabled-choice/English-fallback path.
The pack exposes an error enum (none, I/O, format, memory); failed allocation
is retryable and must not disable a valid language. Failed opens clear all
owned resources but retain this error. Metadata offsets use bytewise little-
endian loads because the retained table may be unaligned for odd word counts.

## Runtime interfaces and compatibility

Extend `CjLexicon` after its existing fields with `const uint16_t *order` and
`uint16_t orderCount`. Legacy initializers use NULL/0. `cjLookup` uses a
lower-bound binary search over the entire orderCount range when order is
present, selecting the first matching original index for duplicate spellings.
An index beyond the active `count` is unavailable,
even if the full orderCount includes newer words. This preserves Daily caps.
Original record order, PRNG calls and board-deal rules stay unchanged.

Portable `cjk_pack.h/.c` owns CJK1/CJK2 file validation and resources:

- `bool cjPackProbe(const char *path, unsigned expectedUi)`
- `bool cjPackOpen(CjPack *pack, const char *path, unsigned locale, unsigned expectedUi)`
- `void cjPackClose(CjPack *pack)`
- `bool cjPackText(CjPack *pack, unsigned index, const char **reading, const char **meaning)`

`CjPack` exposes `lex`, `data`, `glyphs`, `glyphCount`, `labels`, `ascii`,
`allocatedBytes` and `format`; the header defines its private file/cache state.
`glyphs`, `labels` and `ascii` point into `data`. `format` is 1 or 2. A failed
open closes and clears all resources. Text pointers are borrowed until a
different index is requested or the pack is closed; both outputs are cleared
on failure. Cache failed reads by index too, and publish text only after a
complete read so UI stripes cannot display stale or partial text. No global
gameplay state is required.

Python `experiments/cjk/pack_format.py` is standard-library-only, exposing
`decode_pack(data)` and `encode_v2(records, glyphs, labels, ascii_font)`.
Records are `(tile_ids_tuple, reading, meaning)`; glyphs map code points to
16 u16 rows; labels are sequences of up to 14 code points; ascii_font is 950
bytes. Decoding returns those fields, order, format and resident byte count
using the DS's 24-byte CjWord descriptors.

`gen_expanded.py --out DIR` builds all eight packs, preserving every baseline
record and Hindi ID before appending imports. Hindi IDs are limited to
U+E000..EFFF (UI begins at U+F000), and discarded candidates consume no IDs.
Skip candidates that exceed tile or glyph capacity. Existing generators stay usable.

Daily boundaries: original CJK 132 through 20261127; prior 20-language pools
through 20261128; baseline 21-language pools `[252,252,252,159,176,160,195,93]`
through 20261129; expanded pools for later dates and Classic. Saves retain all
language IDs and filenames, including Greek/Indonesian isolation.

## Resource limits and verification

The expanded ROM has an explicit 32 MiB content budget; retail/preview legacy
flavors retain 18 MiB. The original DS heap bounds and 65,536-byte minimum
static reserve remain unchanged. Budget reports include the measured resident
native allocations and metadata-cache assumptions, not just Latin/Cyrillic.

Tests must prove old and new formats, malformed data rejection, logarithmic
lookup, old Daily board equivalence, exact original records/Hindi IDs, source
selection policy, glyph coverage, complete staged packs and total resident
memory. Run actual-ROM audits and all eight native plus Latin/Cyrillic emulator
workflows, including source-backed words beyond the old vocabulary, text cache,
save/reboot and damaged-pack fallbacks. Review the full change independently.
Publish only verified source, retain all histories, and deliver matching ROM,
ELF, notices, source manifest, recovery evidence and verification in a ZIP.

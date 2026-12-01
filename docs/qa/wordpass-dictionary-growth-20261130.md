# Dictionary growth: second expansion checkpoint

Verified baseline: `41145273d2efe7a64351438007458ec8c7ef73bc`, integrated CI
run 46567544374. The packed-ROM audit confirms 2,739,358 entries (21 languages),
including 200,000 Russian and 200,000 Ukrainian. The 27,778,048-byte ROM has
SHA-256 `0ab4494f5fe608ddbcd5ae43a33612ca8793ba7a9af91b66e0bc95a72215ba8c`.
The linked heap span is 1,818,316 bytes; the largest active pack is 1,749,447
bytes, leaving 68,869 bytes of static reserve (not measured free RAM). Do not
increase a linked dictionary blindly or relax the original DS reserve gate.

## New source intake

`tools/lang/expand_latin_candidates.py` uses the pinned wooorm/dictionaries
revision `8cfea406b505e4d7df52d5a19bce525df98c54ab` and verifies every downloaded
`.dic`, `.aff` and license against its Git blob ID. The existing affix expander
can optionally filter forms before retaining them, without changing the old
import path. The real Hunspell library independently validates each retained
surface spelling. The importer rejects duplicate normalized paths, missing
letters, impossible Qu paths, out-of-range lengths and unsupported spellings.
The source dict, affixes, license, exact hashes and surface spelling mapping
travel with each candidate supplement. All additions are rare tier, with no
fabricated frequency ranking. Old dictionaries, letter bags, common tiers and
password pools are not rewritten. The nine-language CI matrix reports actual
new word counts (which may be less than 100,000); its candidate packs are not
staged into the game. German lower-case-only intake is deliberately conservative.
English and Finnish need separately sourced/licensed importers.

## Native streaming experiment

CJX1 supplements are a sorted 20-byte index per record, followed by metadata.
The header stores a 32-bit count (up to 250,000), the exact base file's FNV-1a
stamp, the text section length and payload checksum. It requires existing
visible glyphs and legal locale tile IDs, no duplicate paths, no overlap with
the original dictionary, strict offsets and a 32 MiB per-file ceiling. It uses
bounded sequential validation, binary search on disk and a fixed 320-byte text
cache rather than allocating descriptors for every word. The base pack must
outlive its supplement reader. Host capacity test: 100,000 deliberately
synthetic keys, 3,900,020 bytes, all exact lookups and selected metadata passed;
indices beyond 65,535 work. 352-byte reader structure on the tested 64-bit host,
excluding stdio and stack. Wrong base, truncation, checksum, ordering, and offset
errors are rejected. Metadata is validated on demand. These are not word-count
or DS latency measurements. Synthetic fixtures never enter ROM staging.

CJX1 is an experimental reader/encoder, **not yet connected to live board lookup,
hints or rendering**. Next steps: select source-attested rows, extend glyphs as
needed, widen live word IDs, cache disk searches, preserve published Daily seed
pools, integrate Classic/Daily validation policy, and measure on original DS.
The 32 MiB full-ROM limit is a separate bound; large multi-language assets will
need compression and/or a deliberately larger cartridge image with budget and
hardware tests. Latin supplements also need a streaming validation path before
shipping. Nineteen languages remain below the requested +100,000 each. No new
lexical additions are claimed for this source/engineering checkpoint alone.

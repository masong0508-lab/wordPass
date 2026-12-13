# Self-contained native dictionary growth ROM (2026-12-02)

The dictionary-growth build now has its own ROM budget profile:
`native-growth` permits up to 256 MiB. The standard expanded 21-language
profile remains 32 MiB; the retail/preview limit remains 18 MiB.
The original DS main-RAM, ITCM, DTCM and 64 KiB static heap-reserve checks
are unchanged. This is a maximum permitted image size, not a claim that
the actual ROM is 256 MiB or that all flashcarts/emulators support it.

The optional `NATIVE_GROWTH_DIR` build input embeds verified CJX2 files
under NitroFS `cjk/` and enables the existing read-only streamed native
dictionary and up-to-20-tile manual Classic chain code. No separately
installed card dictionary is required. The eleven Latin-script long
Classic feature is enabled in the dedicated candidate as well.
Standard builds do not stage the supplements. All existing base packs,
record IDs, Daily words and training paths remain in place.

The updated remaining-growth workflow:
1. Generates source candidates for each native language independently,
   with the absolute 200,000-word goal.
2. Checks all eight candidate reports, source and base digests, mappings,
   counts, glyph coverage and exact CJX2 re-encoding; records shortfalls.
3. Stages the validated files and rechecks their hashes before embedding.
4. Builds a distinct 21-language ROM against the retained published assets.
5. Audits the actual NitroFS bytes, rejecting duplicate/undealable keys,
   malformed metadata and unexpected supplements. Applies the larger ROM
   size limit without relaxing the original DS RAM checks.
6. Uploads a distinct candidate named
   `wordPass-21-language-native-growth-ROM-candidate`, plus checksums,
   matching ELF, language/budget reports and attribution. Emulator
   regression jobs are configured for the resulting image.

Build command (after staging the eight real candidate artifacts):
```sh
make clean
make WP_21_MAIN=1 WP_LONG_CLASSIC=1 CYR_EXTERNAL_DIR=expanded-preview CJK_ASSETS_DIR=native-packs NATIVE_GROWTH_DIR=staged-native
```

The pinned base asset and sourced RU/UK artifacts in run 46572420837 were
listed as unexpired when checked. A future expired artifact must be
regenerated and verified, not silently replaced with a mismatched base.

New regression cases cover the 256 MiB boundary, unchanged 32 MiB boundary
and RAM reserve, all eight embedded supplements, changed bytes, unexpected
files and duplicate keys with recomputed checksums. These are added tests,
not a report of passing CI. The actual new dictionary counts, ROM size,
build completion and emulator compatibility remain unverified. The 200k
goal is not counted as met merely because the new capacity is available.


## Follow-up: source breadth and bounded seek optimization

The previously added Greek/Turkish spelling-and-corpus candidate importer is
now enabled in the enlarged ROM workflow, together with its Hunspell runtime
dependency. Hindi is also supported from the pinned LibreOffice dictionary
and corpus below. Staging rechecks every selected supplemental spelling
against the pinned source files and real spell checker, then preserves the
source data and exact license notices with the candidate artifact. Missing
definitions remain explicit rather than invented. Upstream redistribution
conditions must be reviewed before promoting these candidates to a release.

Additional source survey (preliminary exact intersection, before Hindi
orthographic-unit segmentation, glyph availability, Hunspell filtering and
deduplication against the base):

| Language | Exact dictionary entries also in corpus >=2 times |
| --- | ---: |
| Indonesian (2–20 ASCII lowercase letters) | 14,450 |
| Hindi (NFC Devanagari-script spelling shape) | 7,170 |

Dictionary source: LibreOffice/dictionaries commit
`79195b017e6d70151337856c59e7d13d311d6630`.
Hindi dictionary blob `146545b06232a3fbd241f5709e999e29062bfa47`,
affix blob `6fca3ed326ab982de207ae120efc1659fc90d093`, original
copyright notice `01562e9396ffce32d698101ec1b0445ee84675a9`,
GPL text `5b6e7c66c276e7610d4a73c70ec1a1f7c1003259` and README
`ed3cdb260452cbbdfa5425da4626b3b036f0ed3f` are pinned.
Indonesian dictionary blob `b7dbe8e70d11262536d56d710a9072b6e186084a`;
its affix file has an LGPL-3.0-only SPDX notice, but the full upstream
dictionary redistribution terms still require review, so it is not enabled.
Corpus commit `525f9b560de45753a5ea01069454e72e9aa541c6`:
Hindi `6036afb5137ab3caa4053418f8ad1f234a1bdcd6`, Indonesian
`fc21153809ee462b073effc0708e9ac76737055f`. The survey is not an
increase to playable-word totals.

The streamed reader retains a fixed sparse index of at most 64 boundaries
(2,560 bytes of key storage), validates records in batches, and caches
recently validated glyph IDs during opening. It keeps full checksum,
ordering, padding, and base-duplicate checks. At the 250,000-record
per-supplement limit, the searched interval is at most 3,907 records
instead of 250,000, so a cold binary lookup needs at most 12 disk seeks
rather than 18; exact fence hits require zero seeks.

Local isolated GCC C11 regression used exact Git blobs
`f95fe5dad307f9f63531dfb9affcd4c78a19b9c5` (cjk_stream.c) and
`2756f2266c7361b0ad87a2123862e5c4e797364e` (cjk_stream.h), a stub
base-lexicon interface and synthetic CJX1/CJX2 files. It passed
1,100,386 exact lookups across sizes 1, 63, 64, 65, 100,000, 200,000 and
250,000 in both formats, repeated cache hits, sampled absent keys and
definitions, bad-base rejection, duplicate/padding/checksum rejection.
A host fseek wrapper measured a maximum of 12 seeks. Host reader state
was 2,976 bytes (not an ARM9 memory measurement). The repository regression
now checks all sparse boundaries and reset behavior as well.

The isolated test does not validate the real base loader, emulator,
physical hardware speed, or generated vocabulary totals. The larger
candidate ROM, source intake jobs and complete CI remain unverified.

## Follow-up: reuse validation storage for streamed record reads

The full c3171e2 combined package passed all six emulator suites and the
original DS memory gate, including the normal-order Grand Shelf test.
Native CJX1/CJX2 lookup, sampling and metadata decoding now share a
four-record cache. The 256-byte glyph-validation scratch is reused only
after the full checksum/ordering scan publishes the stream. Two ordinal
fields are the only new persistent storage (8 bytes on ARM9). No packed
file or record ID changes. Cache hits retain the original binary search
comparisons; incomplete reads invalidate the block, and closing the
stream clears it. Metadata uses a separate existing text cache.

The combined host job counts real fseek calls over all 100,000 fixture
CJX1 records and all 200,000 long CJX2 records, compares them with the
uncached fence-aware binary search, checks adjacent record reuse and
retains corruption/metadata/lifecycle coverage. These new tests and the
new DS memory/ROM verification are pending. The earlier fully verified
c3171e2 package remains available.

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

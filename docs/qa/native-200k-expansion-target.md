# Native dictionary expansion release gates

Owner requirement (2026-12-01): at least 200,000 distinct, source-attested, playable word spellings in EACH of zh-Hans, zh-Hant, Japanese, Korean, Hindi, Indonesian, Turkish and Greek. Aggregate minimum 1,600,000; current documented baseline 137,672; gap 1,462,328. No language can compensate for a shortfall in another.

## Implementation sequence

1. Inventory licensed pinned lexical sources, including additional native-language dictionaries and independently attested grammatical forms. Count unique playable spellings, not senses or duplicate romanizations. Do not fabricate words or blindly generate inflections. Report any genuine source shortfall.
2. Preserve all published records, tile IDs, readings, definitions, glyphs, Daily pools and saves. Maintain the existing production build while developing the larger format on main behind an opt-in build flag.
3. `experiments/cjk/gen_expanded.py` currently stops at 25,000 records and rejects supplements above 25,000. Do not merely raise these constants: audit pack counts, record indexes, offset widths, glyph limits and DS heap use first. Use the native CJX1 streamed-reader experiment as the starting point; integrate real source-backed packs and live gameplay before claiming success.
4. Keep common vocabulary for board generation and bounded hint search; allow the entire verified dictionary for manual Classic validation. Resolve supplemental-only dead-shelf/hint correctness before promoting to default. Preserve Daily determinism and tutorial behavior.
5. Verify all records, source IDs, uniqueness, renderable tile sequences and old record prefixes. Test actual positive and negative lookup, board submission, language switching, cold/warm latency, hint work ceiling, corruption rejection and save compatibility. Report linked memory reserve and ROM size; explicitly review any change from the 32 MiB content budget, retain at least 64 KiB static reserve.
6. Release only after CI and emulator gates pass for the exact commit, with a complete ROM/source checkpoint and notices. Native-speaker editorial and redistribution reviews remain separate requirements.

This file is an acceptance specification, not an expanded dictionary or a tested ROM.

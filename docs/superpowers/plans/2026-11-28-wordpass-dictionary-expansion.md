# WordPass Dictionary Expansion Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox syntax for tracking.

**Goal:** Recover historical WordPass artifacts and ship substantially larger native dictionaries without discarding existing content or saves.

**Architecture:** Keep word IDs and the game engine. Add an indexed CJK2 pack with on-demand metadata, a portable strict reader, and deterministic licensed imports. Preserve the CJK1 build path.

**Tech Stack:** C11, Python3, Pillow/RAQM and Noto fonts, pinned wordfreq3.1.1 for import ranking, pinned devkitARM, DeSmuME.

**Spec:** `docs/superpowers/specs/2026-11-28-wordpass-dictionary-expansion-design.md`

## Global Constraints

- Direct verified publication to main; no new PR, no branch deletion.
- Preserve all released records, Hindi tile IDs, language/save identities and historical Daily pools.
- CJK2 contract and portable interfaces are exactly those in the spec.
- Expanded ROM <=32 MiB; legacy modes <=18 MiB; static reserve >=65,536 bytes.
- Count only generated, audited, renderable entries; do not claim the unlocated114,996 expansion was recovered.
- Existing generators and CJK1 packs remain supported; build from committed selected sources.

## Review Focus

- Full sorted index with a smaller historical Daily prefix must never accept later words (Task3).
- A valid checksum must not make bad offsets, duplicate index entries, broken UTF-8 or missing glyphs safe (Task2).
- Japanese sense/reading restrictions and unrenderable Hindi clusters must not create false playable entries (Task1).
- UI metadata caching must not show the preceding word's definition or read the file every frame (Task3).
- New native buffers and retained file state must be freed on failed load and every language transition (Tasks2/3).

### Task 1: Deterministic sources and CJK2 writer

**Files:** create `experiments/cjk/import_lexicons.py`, `experiments/cjk/imported/*`, `experiments/cjk/pack_format.py`, `experiments/cjk/gen_expanded.py`, `tools/check/expanded_import_test.py`, `tools/check/expanded_pack_test.py`.

**Interfaces:** produce `decode_pack(data)` and `encode_v2(records,glyphs,labels,ascii_font)` per spec; `gen_expanded.py --out DIR` emits0.bin..7.bin andEXPANDED-MANIFEST.json. Imported TSV records are locale-local native spelling, source reading and complete chosen English meaning; retained source attribution is explicit.

- [ ] Write failing tests for restricted Japanese readings/senses, source sense selection, native spelling/diacritics, malformed Hindi units, stable old prefixes and binary layout round trips.
- [ ] Run tests and retain the failure evidence.
- [ ] Implement streaming pinned-source imports, exact-frequency ranking, deterministic selected TSV gzip files and provenance/notices.
- [ ] Implement pure Python format validation and generator, rendering all new native units and non-ASCII readings while retaining baseline IDs.
- [ ] Run import/pack tests; inspect source-derived samples and actual counts before committing.

### Task 2: Portable pack reader

**Files:** create `experiments/cjk/source/cjk_pack.h`, `experiments/cjk/source/cjk_pack.c`, `experiments/cjk/test_pack.c`; modify only the shared-interface fields in `cjk_core.h` if coordinated with Task3.

**Interfaces:** expose `cjPackProbe`, `cjPackOpen`, `cjPackClose`, `cjPackText` andCjPack fields exactly as in the spec. CjWord remains unchanged; root owns theCjLexicon extension and lookup.

- [ ] Write a failing C test with independently constructed CJK1/CJK2 fixtures, including >64KB data and changed cached word IDs.
- [ ] Verify failure before implementing the reader.
- [ ] Implement strict bounded file loading, streamed checksum/metadata validation, sorted-index/permutation checks, glyph coverage and resource cleanup.
- [ ] Run host tests under ASan/UBSan with malformed lengths/offsets/UTF-8/indexes/glyphs, and compile warning-free for the DS.
- [ ] Compare Python writer output with the C reader using real generated packs.

### Task 3: Core, UI and release integration

**Files:** modify `cjk_core.h/.c`, `cjk_integrated.c`, daily/index tests, Makefile, `tools/check/{rom_budget,audit_rom_languages}.py`, CI workflow and preservation/emulator tests. Add recovery report and archival PR95 generator/design.

**Interfaces:** consumes Tasks1/2; existing CJK gameplay/career API remains unchanged. Metadata rendering uses valid UTF-8 readings and word-wrapped ASCII definitions with visible ellipsis when clipped.

- [ ] Write failing tests for indexed lookup with old Daily caps, logarithmic comparisons, and all existing Daily cutoff dates.
- [ ] Extend CjLexicon, add indexed lookup without changing PRNG/deal order, and add the20261129 preservation boundary.
- [ ] Wire the portable reader into existing failure/fallback paths and free resources on all exits; draw cached readings/definitions within screen bounds.
- [ ] Extend audits and resource budgets to strict CJK2 validation and measured resident native memory; add an explicit expanded32MiB mode without changing the reserve.
- [ ] Archive PR95 historical source/design with warnings about old language IDs; record the full recovery audit and unavailable-claim evidence.
- [ ] Generate expanded packs, verify original-prefix records and glyphs, run native tests and actual clean ARM builds, then execute actual-ROM audits and all relevant emulator workflows.
- [ ] Obtain independent whole-change review; fix important findings with regression evidence.
- [ ] Prepare the exact GitHub commit object before the final stamped build, verify it, then advance main with an expected-head guard. Package and save the resulting ROM/ZIP with licenses, provenance and checksums.

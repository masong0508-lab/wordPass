# WordPass Playability and Vocabulary Implementation Plan

> **For agentic workers:** Use superpowers:subagent-driven-development or superpowers:executing-plans to implement the scoped tasks. Steps use checkbox syntax for tracking.

**Goal:** Expand the smallest native dictionaries and improve stylus and fire-hint playability, then deliver the tested main ROM.

**Architecture:** Add checksum-pinned supplemental selections to the existing offline CJK2 generator. Repair bounded hint selection and held-stylus sampling without changing game/save structures.

**Tech Stack:** C11, Python 3, Pillow/RAQM, pinned devkitARM, DeSmuME, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-29-wordpass-playability-expansion-design.md`

## Global Constraints

- Work from main `09246ec4738bf4f4122707e8ef20bbbf79ff1510`; fast-forward main, no new PR and no branch/history deletion.
- Preserve all 135,184 existing native records and the original glyph/prefix checks; leave existing selected TSV files unchanged.
- Preserve language IDs, saves, PRNG and historical Daily puzzles through November 29, 2026.
- Expanded ROM <=32 MiB; static reserve >=65,536 bytes. Runtime buffers stay bounded.
- Use source-attested forms, retain attribution, and claim only counts verified in actual generated packs.

## Review Focus

- Inflections must resolve to the same part of speech and an unambiguous, modern lemma; names or unrelated meanings must not enter a pack (Task 1).
- Supplemental builds must retain the entire previous record prefix, not only the original small vocabulary (Task 1).
- Hints must handle multiple simultaneous exits and open-hole chimneys without examining unrevealed password positions (Task 2).
- Fast drags, reversals, holes, gutters, button crossings, peel cancellation and retouch must keep their distinct input meanings (Task 3).
- Final source SHA, ROM checksum, build evidence and package contents must identify the same revision (Task 4).

### Task 1: Append verified Greek and Turkish forms

**Files:** new `experiments/cjk/import_forms.py`, `tools/check/native_forms_test.py`, supplemental TSVs and prior-selection pin file; modify `experiments/cjk/gen_expanded.py`, source manifests/notices, `Makefile`, README and workflow test steps.

**Interfaces:** supplemental selection metadata provides `filename`, `sha256_gzip`, `added` and source provenance. `gen_expanded.py` appends verified supplement rows after the existing selection, checks exact expected totals, and emits the usual `EXPANDED-MANIFEST.json`.

- [ ] Write source-policy tests for same-POS resolution, ambiguity, exclusions, script validation, full meanings and stable append order; observe failure before implementing the importer.
- [ ] Implement a deterministic two-pass importer over pinned snapshots and generate separate append-only selections for Greek/Turkish.
- [ ] Add offline checks of existing selection hashes, supplemental checksums, duplicates and counts; wire them into host/asset verification.
- [ ] Generate all eight packs and verify every old native record is an unchanged prefix; record actual new counts and memory sizes.

### Task 2: Prefer a survivable fire hint

**Files:** `experiments/cjk/source/cjk_core.c`, `experiments/cjk/test_fire.c`, optionally `test_optimization.c` for bounded-work evidence. Do not edit headers, UI files, manifests or workflows.

**Interfaces:** existing `bool cjHint(CjGame *g)`; no API or struct changes.

- [ ] Add failing fixtures for two exit flames, an open-hole chimney and a word clearing all urgent flames. Assert submitting the selected hint survives when a survivable word exists in the bounded search.
- [ ] Implement a public-geometry imminent-exit mask and bounded all-required-flames pass only when the next turn advances fire. Keep existing fallback and no-advance order.
- [ ] Test fire-off/training, non-due turns, unsatisfiable exits, hidden-state/RNG invariance and a firm visit bound. Run fire/core regressions.

### Task 3: Continuous native stylus selection

**Files:** `experiments/cjk/source/cjk_integrated.c`, new focused host-input test/stub files if needed, `tools/emu/test_cjk_integration.py`. Do not edit core headers/core logic, Makefile or workflows; report integration commands to parent.

**Interfaces:** existing `cjkInput` and `cjAdd`; no persisted layout changes.

- [ ] Reproduce fast sample jumps in a production-input harness: `(18,20)` to `(18,95)` must select `[0,1,2,3]`; reverse to row 1 yields `[0,1]`.
- [ ] Add failures for opened-hole blocking, release/retouch, panel transitions and armed-peel cancellation before changing production input.
- [ ] Sample bounded screen segments only for active word strokes. Preserve current hit rectangles; if using constant-time hit lookup, compare every screen coordinate against the old reference.
- [ ] Add the fast-stroke/backtrack/hole cases to the existing native emulator workflow script and run the host harness.

### Task 4: Combined verification, main and package

**Files:** Makefile/workflow wiring, README and `docs/qa/wordpass-playability-20261129.md`; generated deliverables outside tracked source.

- [ ] Run complete `make check`, expanded import/pack/preservation suites and the focused gameplay tests. Review the combined diff independently and fix material findings with regressions.
- [ ] Fast-forward main with a verified current-head check; no force update. Run/observe clean main CI builds and relevant emulator gates for that exact SHA.
- [ ] Download the exact successful 21-language build, verify its ROM checksum/headers and audited language counts, and package notes, attribution and verification with it.
- [ ] Preserve a recoverable source/verification record and deliver the new ROM and ZIP with explicit remaining limits.

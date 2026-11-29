# WordPass Main Reconciliation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Consolidate all pending WordPass work on main without losing content,
and deliver a verified integrated Nintendo DS build.

**Architecture:** Start from the tested 20-language stack. Apply compatible
history normally, reconcile conflicting language content additively, and retain
experimental difficulty changes behind an explicit build option.

**Tech Stack:** C/libnds/devkitARM, Python asset generation and native/emulator
tests, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-28-wordpass-main-reconciliation-design.md`

## Global Constraints

- Existing language IDs 0–19 and published word ordering remain stable.
- Greek is appended at ID 20 and retains WPEL save identity.
- Keep the minimum 65,536-byte static memory reserve and existing test gates.
- Preserve history, existing game modes, tutorials, vocabulary and save recovery.
- Push verified work to main using ordinary fast-forward semantics.

## Review Focus

- Existing Indonesian saves must still load Indonesian, with independent Greek records.
- Historical Daily games must retain their existing vocabulary and Hindi tile IDs.
- Missing/corrupt native packs must fail safely without leaving an invalid language selected.
- Greek chooser rows and native labels must remain usable on the 256x192 screen.
- Urgent-fire hints must not push integrated builds below the memory reserve.

## Task 1: Reconcile pending history

**Files:** `source/gfx.c`, `source/script_board.c`, `source/script_board.h`,
`tools/check/script_board_test.c`, `docs/qa/wordpass-main-reconciliation.md`.

**Interfaces:** Existing title hint and `sbFindHint` behavior remain compatible.

- [x] Run original main `make check` and record the clean baseline.
- [x] Fast-forward the local main checkout to the tested 20-language stack.
- [ ] Merge #57 while preserving its equivalent side-aware title hint.
- [ ] Merge #86 and run its urgent-fire regression tests.
- [ ] Preserve #30's study and alternative ramp under an explicit opt-in switch.
- [ ] Verify default-rule tests and experiment tests independently.

## Task 2: Retain both native-language branches

**Files:** `experiments/cjk/gen_extended.py`, `experiments/cjk/new_languages.tsv`,
`experiments/cjk/source/cjk_integrated.c`, `experiments/cjk/source/cjk_integrated.h`,
`source/game.h`, `source/gfx.c`, `source/script_career.c`,
`source/script_career.h`, `source/build_info.h`,
`tools/check/cjk_records_test.c`, `tools/check/audit_rom_languages.py`,
`tools/emu/test_cjk_integration.py`, and new focused preservation tests.

**Interfaces:** `LANG_ID == 18`, `LANG_TR == 19`, `LANG_EL == 20`;
new Greek pack `cjk/7.bin`; existing pack IDs remain unchanged.

- [ ] Add tests asserting stable language/save IDs, old vocabulary prefixes,
  and the new Greek pack's independent records; observe failure first.
- [ ] Recover unique words and Greek UI from #95, appending rather than replacing.
- [ ] Adapt chooser, native loader, records, and audits to 21 languages.
- [ ] Pin historical Daily prefixes and Hindi tile IDs before vocabulary additions.
- [ ] Run native suite and generated pack/glyph/preservation checks.

## Task 3: Verify, publish, and deliver

**Files:** `.github/workflows/sourced-cyr-preview.yml`, `Makefile`,
`README.md`, `docs/qa/wordpass-main-reconciliation.md` and release artifacts.

**Interfaces:** Main pushes validate and publish the combined language build.

- [ ] Run combined native-language CI on main, retaining the original checks.
- [ ] Build matching ROM and ELF; run memory and actual-ROM language audits.
- [ ] Run existing retail/integrated and expanded-language emulator tests.
- [ ] Obtain a fresh independent review of changed code and preservation decisions.
- [ ] Record exact verification, counts, hashes, ancestry, and remaining limits.
- [ ] Push to main with no force, verify remote head and all pending PR ancestry.
- [ ] Save and deliver the verified ROM and package.

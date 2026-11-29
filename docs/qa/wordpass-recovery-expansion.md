# WordPass deeper recovery audit and expansion

Baseline: `05ac36fd9ed4ff4b7906a73d46decedfbcca277b` (all CI jobs passed,
including the extended retail run). This pass continues the user's instruction
to recover forgotten work and expand the game while retaining published content.

## Recovery coverage

| Area inspected | Coverage | Result |
|---|---:|---|
| Remote branch heads | 97 | Retained; no branch deleted |
| Pull requests and retained PR heads | 95 | No open PRs; all heads match retained source |
| Reachable commits | 754 | No separate large native expansion found |
| Git blobs searched | 2,267 (1,976 text) | No 114,996-word expansion source found |
| Scratch workspaces searched | 22 | Eight matching source/build copies, all accounted for |
| Saved WordPass artifacts | 77 | Includes the two baseline release files; no unmerged expansion bundle |
| Unreachable objects | 31 blobs, 38 trees, zero commits | Larger loader fragments were unresolved merge intermediates retaining the 64 KB limit |

82 branch heads are ancestors of the baseline. The other 15 are older imported
or squashed trees. PRs 1–7, 14 and 18 have exact tree equivalents. PRs 12/15 differ
only in later CI/QA/Makefile work whose product changes were retained.

The closed, unmerged PRs 13/16/17/19 are accounted for in merged PR20. Their stack
head `7c3d1fe4ff9d726a7dff49d11af41261363a0953` has identical product source,
data, tests and documentation to PR20 head
`6f0d257217b540d136a2929798a03500049839b5`; the differences are CI and
translation-QA additions. PR20 merge `a9cf33395d71ee55b50f77bf8a46129b76c48497`
has the same tree as that PR20 head. The wordlib expansion commit
`e0bc4ee25c004ba906c5d1fef52e45e4d730dfbc` and release tag v0.1.0 are already
represented on main.

Local `stage-check.D2mwXq` had four modified files; each matched current main
byte for byte. All matching source TSV copies held the same 756 base records,
623 later records, and380 overlapping recovered PR95 records. No source
matching the historical claim of 114,996 expanded native words was located.
That claim is therefore not counted as recovered work; this pass builds a new,
reproducible expansion from the released baseline.

## Additional historical material restored

The original PR95 generator and design are now retained under
`experiments/cjk/recovered/historical/pr95/`, with original Git blob hashes and
an explicit warning about their obsolete Greek language ID. The authored PR95
words and UI were already retained. None of these historical files replaces
current compatible build inputs.

Intentional corrections remain intact: Russian МЕЧЬ was replaced by ГОРН;
Ukrainian СУМОК by СМУТОК and ПАПКА by ТЕКА. Earlier Finnish corpora were
intentionally replaced by the Voikko and written-Finnish ranking updates.
The `wn_shapes` to `wn_figures` rename retained the same content. Obsolete
screenshots and generated ROM tracking are not restored as active inputs.

## Expansion preservation contract

The source selection, pack format and runtime design are documented in
`docs/superpowers/specs/2026-11-28-wordpass-dictionary-expansion-design.md`.
All 1,539 released native word records, readings, definitions, Hindi tile IDs
and existing glyph bitmaps remain the prefix of their respective packs.
Original game/save language IDs remain unchanged. Historical Daily vocabulary
limits stay active through 2026-11-29; Classic and later Daily dates use the new
packs. The expanded ROM receives a 32 MiB content budget while the original-DS
64 KiB minimum static memory reserve remains a required gate.

Final per-language counts, binary hashes, source licenses and verification
results are supplied in the generated EXPANDED-MANIFEST and release evidence.

## Reviewed expansion results

The final selected packs contain 135,184 records: 25,000 each for simplified
Chinese, traditional Chinese, Japanese and Korean; 15,662 Hindi; 8,151 Indonesian;
7,095 Turkish; 4,276 Greek. They add 133,645 records without modifying the 1,539
released prefix entries. Native pack bytes total 7,478,245; the largest resident
pack needs 877,510 DS heap bytes, with the fixed metadata cache included in the
linked static-state budget rather than allocated as a full text pool.

Independent source review corrected three import-policy defects before release:
JMdict proper-name categories and inherited part-of-speech labels, nested
Kaikki definitions whose parent headings were previously mistaken for complete
meanings, and CC-CEDICT old senses where a modern sense was available. The
source-policy tests exercise each defect. The Japanese capitalized-gloss rule
is conservative and can omit valid common terms. All original prefixes remain
immutable despite these filtering changes.

Verification includes native gameplay and parser fixtures, strict binary
C/Python round trips, old-release record/glyph/UI/font pins, indexed lookup
boundaries, metadata failure-cache and allocation cleanup tests, actual-ROM
language audits and the original DS resource gate. Matching release evidence
records the final emulator results and exact ROM/source hashes.

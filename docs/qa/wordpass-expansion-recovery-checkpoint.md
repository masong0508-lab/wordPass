# WordPass expansion recovery checkpoint

The reviewed expansion is preserved by commit `cf839f9f63940cb849871b2145cf31d0813a8687` (tree `f3e9bf02a9d955071c9ab216f95cec8a6aff471b`). Its parent is the published baseline `05ac36fd9ed4ff4b7906a73d46decedfbcca277b`.

## Checks completed before the workspace outage

- The fresh full `make check` suite passed, including 15 actual-ROM audit fixtures, 26 budget fixtures, parser allocation/IO failure cases, indexed lookup, historical Daily compatibility, text formatting, save/career isolation, gameplay and translation regressions.
- The final source review and the independent release-fix review approved the changes. All six expanded pack/generator tests and all 15 publication-audit tests passed in the scoped final review.
- The canonical ARM build was 26,092,544 bytes and passed the 32 MiB expanded-ROM budget and the unchanged 65,536-byte minimum static-reserve requirement. Its calculated reserve was 70,101 bytes before other dynamic allocations; this is not a measurement of free runtime RAM or hardware timing.
- The actual-ROM audit passed for all 21 language options with 2,536,870 records. It required exact CJK2 hashes and record counts for all eight embedded packs.
- All 1,539 published native records, their order, tile IDs, readings, meanings, original glyphs, UI labels and ASCII bitmap fonts matched independent released-ROM pins. Every embedded native pack also matched its reviewed staged asset bytes.

The local canonical ROM SHA-256 was `5b2fab1c9efb5395754acf64714a7a401f00662c33a740f972f5a540f2a1165c`. This identifies the locally checked build, not any later CI build with a different source-revision stamp or newly generated glyph assets.

## Expanded content

| Locale | Records | Added records |
|---|---:|---:|
| Simplified Chinese | 25,000 | 24,748 |
| Traditional Chinese | 25,000 | 24,748 |
| Japanese | 25,000 | 24,748 |
| Korean | 25,000 | 24,841 |
| Hindi | 15,662 | 15,486 |
| Indonesian | 8,151 | 7,991 |
| Turkish | 7,095 | 6,900 |
| Greek | 4,276 | 4,183 |
| **Total** | **135,184** | **133,645** |

The exact selected dictionaries and original source/license notices are committed. The expanded source manifest SHA-256 is `20ae37913b4a375f3c206ae7e54a0565d116e317af2962db16d5db4914c30c0c`. The local generated asset-manifest SHA-256 was `64bb9405e8661388b4cb99a354858b7b6611cf1000d154e7fc200fefea121a35`.

## Reason for the recovery workflow

Two native-emulator attempts were killed by the host with exit137, without a completed test or a gameplay assertion identifying a defect. Low host memory was observed, and the local executor then became unavailable. No emulator success is claimed from those attempts. A planned consolidation of old validation copies stopped before deleting original files; the recovery workflow reconstructs the release from committed source rather than depending on that interrupted local operation.

The recovery branch keeps the reviewed source reachable while main remains at the previously validated release. The focused recovery workflow must pass native checks, expanded-asset preservation, actual-ROM audits, all eight expanded-language emulator tests, all 13 existing-language integration tests, corrupt-pack fallback and a retail build/smoke test before it packages any release. Publishing main remains a separate guarded operation after those gates.

Russian/Ukrainian source assets are reused from successful baseline run `46222474647`, artifact `15294174380` (`wordPass-ru-uk-sourced-lexicons`). The artifact has SHA-256 `05b970167210847e79d3766b0cf0ed7d8c5a18b7b36dc1c6e4a5b59dbe8ec953` and is tied to baseline commit `05ac36fd9ed4ff4b7906a73d46decedfbcca277b`; all relevant source inputs are unchanged. The new workflow revalidates its source manifests, licenses and binary packs.

The release packager verifies the exact embedded bytes again, includes the full source tree, all fetched branch and PR history in a Git bundle, the exact build assets, notices and validation evidence, and checks every ZIP member and its checksum.

## Recovery scope and remaining limits

See `docs/qa/wordpass-recovery-expansion.md` for the completed 97-branch, 95-PR and 754-commit recovery accounting. The original PR95 generator/design are retained as historical files. The historical 114,996-word expansion claim was not located and is not represented as recovered; the current expansion is newly built and source-attributed.

Comprehensive native-speaker editorial review and physical Nintendo DS tests remain outside this pass. Two nonblocking tooling limitations remain documented: diagnostic normalization of unused legacy UI padding differs between the C and Python round-trip helpers; and the legacy generator's script assertions are not intended for optimized `python -O` execution.

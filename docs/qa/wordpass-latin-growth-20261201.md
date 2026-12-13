# Nine-language streamed Latin growth experiment — December 1, 2026

Baseline: 8874fdb56d5bd5c816d54fa2dbd22521491859ef. All three workflows for that revision passed. The playable baseline contains 2,739,358 entries in 21 languages (including the previous 200,000-word RU/UK growth).

The nine candidate jobs from run 46572420766 each supplied exactly 100,000 additional normalized WPD3 paths. Exact supplemental SHA-256 values are pinned in `tools/lang/stage_latin_growth.py`. The stage verifies the published dictionary, letters and password pool hashes; original source blob hashes; disjoint rare-tier records; and a complete mapping of source spellings to playable paths. No original resource is replaced.

| Language | Published | Candidate (Classic Full library) |
|---|---:|---:|
| Spanish | 188926 | 288926 |
| French | 146690 | 246690 |
| German | 167158 | 267158 |
| Italian | 213295 | 313295 |
| Portuguese | 220000 | 320000 |
| Dutch | 220000 | 320000 |
| Swedish | 220000 | 320000 |
| Polish | 220000 | 320000 |
| Danish | 202198 | 302198 |

900,000 real new word paths, 5,561,066 bytes of additional data. Combined with the prior expansion, 1,100,000 added paths out of the 2,100,000 goal; prospective total 3,639,358. Do not count this as a verified ROM until the separate linked and emulator gates pass. The original default 21-language build still has the 2,739,358 entries.

## Design and boundaries

The experimental `LATIN_GROWTH_DIR` build flag stages a second, file-backed WPD3 table in each of the nine language folders. One descriptor and fixed length offsets/counts are retained; exact binary search reads only the required records. The last manual query (including a miss) is cached so settled-chain HUD refresh does not repeat disk reads. Dictionary switches close the descriptor and invalidate the cache. Missing, malformed-header or truncated packs fail closed; full source and payload validation occurs before embedding. The immutable ROM payload is not rehashed at each load.

Manual chain preview and submit use the extra table in ordinary Classic with Full library only. All new paths are rare-tier, receive normal scoring, ledger and clue behavior and never enter the password pool. Common-only, Daily and training retain the original dictionary. Automatic hint/dead-shelf search still considers the base dictionary only; the candidate may miss a supplemental-only solution in the rare case the base search finds none. That limitation, physical-card read latency, linked memory reserve and actual emulator behavior are not yet certified. Do not promote the candidate to the normal release without addressing them. No comprehensive native-speaker or redistribution-rights review is claimed. The accompanying upstream notices and source data must be retained.

## Verification and reproduction

The local host harness `tools/check/latin_growth_test.c` exercised all 900,000 actual supplemental records using the same streamed C reader. In each language it also checked positive Classic chain previews and real board submission, rare-tier accounting, rejected common-only, Daily and training submissions, invalid lookups, corrupt headers and language switch cleanup. The source stage passed on all nine CI artifacts.

The separate `latin-growth-integration.yml` workflow uses the exact inputs of successful runs 46572420766 and 46572420837. It independently builds the experimental ROM, audits embedded dictionaries and the 32 MiB ROM / 64 KiB static reserve limits, and tests touch submission and existing language paths in DeSmuME. If the pinned Actions artifacts expire, regenerate via the existing source workflows or restore the full checkpoint. Normal retail and integrated build flavors are unchanged.

Local build from the checkpoint (with devkitARM/libnds from the existing workflow):

```sh
make clean
make WP_21_MAIN=1 CYR_EXTERNAL_DIR=expanded-preview CJK_ASSETS_DIR=native-packs LATIN_GROWTH_DIR=growth-candidates
```

Next: complete English and Finnish intake, extend automated search to the supplemental dictionary without unbounded I/O, and connect the native CJX1 reader to real source-backed packs and live gameplay. Ten languages remain below the requested growth count even if this candidate succeeds.

## Follow-up: bounded streamed lookup cache

The WPD3 supplemental reader retains one 16-record block (208 bytes)
and the last sampled record (13 bytes). Binary searches still perform
all original comparisons, including the rare-tier bit, but adjacent
probes and the sampled ordinal no longer require repeated file reads.
The cache is invalidated on close and every language change; an I/O
failure still closes the supplement. The existing 900,000 genuine-word
host regression now counts actual lseek calls against the original
one-seek-per-probe algorithm, verifies a sampled midpoint lookup needs
no seek, and checks cache invalidation on reopening. The new tests are
configured, not yet reported as passing. No vocabulary or rules change.

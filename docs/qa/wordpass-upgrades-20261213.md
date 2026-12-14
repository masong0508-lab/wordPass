# WordPass hint, selection and memory improvements

Baseline: `c025e803ef93f55fd999916f2e6220970f8058ac`.

## Player-facing changes

Native Classic hints now skip long candidate words when a consecutive pair of
glyphs cannot be adjacent anywhere on the visible playable board. This allows
the existing bounded search to reach useful later words, including words through
an active flame. Ordinary short hints avoid the adjacency-index setup. The
filter is a necessary-condition check; every returned hint still passes the
complete unique-cell path search. Open holes cannot connect a path, while
revealed password diamonds remain playable.

The selected-word preview and submission paths reuse the exact last packed
dictionary key and tier. Dictionary and English spelling-variant caches are
independent and reset on every table initialization, including failed loads and
replacement at the same address. Library and spelling settings are checked
again on every acceptance decision. Bulk automatic hint/dead-board searches
retain their ordinary lookup path and cannot evict the live selection cache.
The two caches add 32 bytes of static storage on ARM9.

The combined vocabulary candidate at the baseline failed its original DS
memory gate: Ukrainian left 64,509 bytes, below the 65,536-byte minimum. The
HUD signature routine is now shared instead of duplicated in the renderers.
Deal-time bonus placement, history/progression/unlock operations and career
file handling use compact Thumb code in separate compilation units. Touch
geometry, dictionary search, board rendering and audio retain their existing
compilation mode. Full vocabulary, save layouts and the memory threshold are
unchanged.

## Measured hint work

The existing expanded-pack hint probe was run against the baseline core and the
updated core with identical packs and seeds, 128 boards per language.

| Native pack | Baseline path visits | Updated path visits |
| --- | ---: | ---: |
| Simplified Chinese | 8,382 | 8,088 |
| Traditional Chinese | 7,040 | 6,836 |
| Japanese | 12,037 | 9,282 |
| Korean | 23,085 | 12,714 |
| Hindi | 40,629 | 14,698 |
| Indonesian | 190,280 | 80,254 |
| Turkish | 177,284 | 69,308 |
| Greek | 182,352 | 28,674 |
| **Total** | **641,089** | **229,854** |

All 1,024 returned hints are legal. Total path visits fall by 64.1%.
1,018 paths are unchanged. Six cases now find a flame-clearing word instead of
the former fallback that missed the active flame: Indonesian seeds 31/127,
Turkish 79, and Greek 49/79/107. Dictionary/cell traversal order is unchanged
for feasible candidates; previously exhausted searches can now reach them.

The native filter adds 296 bytes of temporary stack storage and no static or
heap buffer. The pinned ARM compiler reports a `cjHint` stack frame of 752
bytes, compared with 456 before the change. The original aggregate search
ceilings, including the 36,000/48,000-visit adverse fixtures, remain enforced.

## Regression evidence

- `make check` passes, including rules, all eleven Latin dictionaries, saves,
  career migration/recovery, UI translations, music, native pack readers and
  input/state lifecycle checks.
- `dict_cache_test.c` checks 137,280 repeated validations with zero additional
  binary-search probes, including 990 real samples across eleven languages.
  Coverage includes WPD3/WPC3 record widths, common/rare tiers, absent words,
  upper/lower case, spelling isolation, failed reloads and same-address
  replacement. Interleaved uncached searches leave the selected-word cache
  intact.
- `benchmark_search.py --baseline c025e803 --samples 300` reports 7,222 exact
  matching automatic-search results, with board state and RNG unchanged.
- The native optimization suite retains 768 independently referenced starter
  hints. Core rules and recovery each pass 384 seeded boards. Fire/survival
  fixtures, open-diamond connectivity, high glyph IDs and a valid word after
  256 distinct impossible candidates pass. That late word is found in two
  visits and prevents an unnecessary paid recovery.
- Baseline/current bonus-placement comparison covers 12,288 complete boards
  after five bonus placement attempts each, producing identical state/RNG/
  reservation fingerprints (`078ae084`). Existing input tests retain 98,304
  exact stylus sweeps and 589,824 hit-map pixel checks.
- The warning-free combined ARM build passes the unchanged memory gate with
  67,421 bytes of worst-case static reserve: 2,912 bytes recovered versus the
  failing baseline, and 1,885 bytes above the gate. DTCM use remains 11,192
  static bytes, with 5,192 bytes before the stack.

Full ROM dictionary audits and emulator-suite results are recorded alongside
the packaged candidate. The release retains 4,369,958 audited dictionary
entries and the existing separately inventoried long-word additions; this
pass does not add vocabulary or alter dictionary selection.

## Reproduction

Use the pinned `devkitpro/devkitarm:20240511` toolchain and the exact source
artifacts specified in `.github/workflows/complete-growth-rom.yml`. Build the
combined candidate using that workflow's flags. Run its structural, vocabulary,
memory and emulator gates against the matching ROM/ELF pair.

Host checks:

```sh
make check
python3 tools/check/benchmark_search.py --baseline c025e803 --samples 300
gcc -std=c11 -O2 -Wall -Wextra -Werror -DCJ_HINT_TEST \
  -Iexperiments/cjk/source -Iexperiments/cjk/generated \
  experiments/cjk/test_optimization.c experiments/cjk/source/cjk_core.c \
  -o build/cjk_optimization_check
build/cjk_optimization_check
```

The generated starter fixtures are built by the existing sourced-language
workflow. Expanded-pack probes use `experiments/cjk/test_hint_packs.c` and the
validated `native-packs` directory.

These are measured search-work and memory improvements. They are not a
physical-hardware FPS measurement or a claim that every language has reached
200,000 entries. Existing Daily deal/vocabulary gates, save compatibility and
word-scoring rules remain unchanged; improved bounded hints can differ where
the baseline exhausted its budget.

# Unlockable Word Hunt board sizes — 2026-12-02

The new independent ST_VARIANT mode retains the fixed retail board, Classic,
Daily, training, language resources, career data and four legendary awards.
It is not a replacement for the password/fire Classic rules.

## Access and progression

Select one of the eleven Latin-script languages. After completing training
(or having cleared an ordinary shelf), hold L+R and press SELECT at the title.
The new title hint identifies the shortcut. Word Hunt starts in Compact:

- Compact: 5 columns by 5 rows, 25 physical tiles.
- Standard: 7 columns by 8 rows, 56 physical tiles.
- Grand: 10 columns by 10 rows, 100 physical tiles.

Compact and Standard are available at entry. Grand unlocks on three target
clears during a Compact run, five previously cleared ordinary shelves, or the
Immortal Bard award. The first route saves a separate immutable WPVB1 marker
next to the existing settings when a writable card is available. A no-card
session retains the unlock until reboot. Size switching starts a new local run.

L/R or the touch SIZE button cycles available sizes. Trace or tap adjacent
tiles, B backs up, Y/CLEAR removes the chain, A/SUBMIT accepts it, A/NEXT
deals again, X redeals the same target, START returns to title. Accepted
non-target words score but do not advance the target count. Clearing a
target adds a bonus, and the next deal attempts a new real dictionary goal.
The mode uses a separate weighted deal with replacement and a planted route,
not the exact finite Classic bag probability model.

The generator samples genuine packed base entries and the active language's
existing curated long entries. Locale tile eligibility, Qu compression,
library tier and spelling restrictions apply. A 100-cell chain has a 201-byte
spelling buffer, but the existing dictionary still recognizes at most 64
letters; the larger field does not imply a 100-letter word vocabulary.
The initial mode UI is English and does not yet support the ten separately
implemented Cyrillic/native-script language paths or left-handed mirroring.

## Verification

Standalone strict gcc C11, address/undefined-behavior sanitizer test passed
768 seeded boards (256 per size), plus touch coordinate coverage, unique
adjacent routes, scoring, Qu, the 100-cell/200-letter worst case, backtracking,
invalid words and independent unlock marker read/write and corruption recovery.
The locally compiled files matched exact Git blobs:

- shelf_variant.h: e1fb343f64841a9a682fc11ff8b28e7161e83449
- shelf_variant.c: cd897a4eabb060b38510f6936669d1fd215c9f4e
- shelf_variant_test.c: ed527169f93280fa18e33597e8df6606d5135098

The normal make check target now includes the host test and a base-dictionary
sampling regression. The retail emulator workflow includes a new actual
touch-input scenario for the training gate, three Compact goals, all three
dimensions and reopening the session unlock. Linked DS build, FAT-card
emulator behavior, visual rendering and hardware FPS remain unverified.
No new ROM artifact or increased dictionary-entry total is claimed here.
The recent source-backed native expansion and sparse stream-reader commits
remain present on Main.


## Follow-up: all 21 language paths

The integrated 21-language configuration now routes Russian and Ukrainian
to a separate ST_CYR_HUNT state. It reuses the validated WPD4/WPL2/WPP2
resources and the Unicode Word Hunt core, without entering a password shelf
or claiming a Daily date. The selected locale, original Classic records,
WVH1/WVH2 careers and earlier unlock markers remain unchanged.

Compact, Standard and Grand use 25, 56 and 100 physical tiles respectively.
Targets are sampled from actual dictionary records, preferring lengths near
8, 14 and 20 symbols as the field grows. Source alphabets and weights are
preserved. Ukrainian apostrophes are stored as orthography masks and rendered
before their correct letter in target and accepted-word displays; they do
not consume an extra tile. Russian/Ukrainian labels and both handed layouts
are included. Mode entry and size changes share the existing cumulative
unlock policy; Cyrillic submissions update their existing reserved WVH2
language rows. No extra word count is claimed merely from a bigger board.

The WPD4 decoder exposes bounded ordinal sampling without another dictionary
allocation. The renderer also fixes a prior CJK branch declaration placed
after an else, moving cache declarations and invalidation before dispatch.

New host regressions exercise 1,536 seeded Cyrillic fixture boards (two
languages, three sizes, 256 seeds), exact packed-word sampling at every
supported width, Ukrainian mask preservation, scoring, redeal and rejected
submission. These tests are included in make check. The existing native
emulator regression now also covers Russian and Ukrainian and reads the
selected language from Settings rather than the fallback Latin dictionary
debug field.

The source changes and tests are committed. Their execution, full DS linking,
emulator/FAT behavior, and actual enlarged ROM delivery remain unverified.
A local git clone attempt failed because github.com could not be resolved;
the GitHub contents connector was used for source changes. The preceding
host test counts in this document refer to their earlier implementation
passes, not to a newly completed run of the full integrated suite.


## Follow-up: common Word Hunt touch and controller input

All Latin, Cyrillic and CJK Word Hunt frontends now use the same transient
input state and bounded stylus segment traversal. A fast drag crosses the
intervening touched cells in order, supports backtracking, and stops rather
than jumping across a nonadjacent cell. A stroke starting outside the board
does not begin a chain by moving into it. Button actions cancel a pending
stroke, and redealing resets both the stroke and controller cursor.

D-pad activates/moves a visible cursor, SELECT adds its cell, B backtracks,
Y clears and A submits or continues. Both handed layouts use the same
geometry. The chain end has a distinct fill; cursor focus has a white
outline. The board renderers now build a single ordered mark array instead
of scanning the chain individually for every tile. X redeal is disabled
while an accepted result awaits continuation, preventing repeated target
completion via X on the result screen. No new persistent fields or
dictionary records are involved.

Local GCC C11, strict warnings and address/undefined-behavior sanitizers:
1,874 stroke cases passed, covering every directed adjacent pair on all
three sizes in both handed layouts, long vertical strokes, backtracks,
controller navigation, canceled/panel-origin strokes and the full 100-cell
chain. Locally tested exact Git blobs:

- shelf_variant.h: 57387a95e7158a8fe0f0ae019f19eb13de452809
- shelf_variant.c: f252bda7357eba314fe3aa56748c05fef96b079a
- shelf_input.c: afa7aad9df04202fa82ee006d1d37fe80cafd82d
- shelf_input_test.c: 9b47a31e5c53565dbd598e5921ffaafe26224177

The regression is part of make check. The Latin and integrated ten-script
emulator tests additionally exercise fast strokes, D-pad selection and
result-screen redeal protection. Those emulator tests have not been run
in this pass. No actual hardware frame-rate measurement, new compiled
ROM, or increased dictionary total is claimed.


## Follow-up: progressive targets and optional hints

Word Hunt now offers up to three explicit hints per target. The ? panel
button (or SELECT without an active controller cursor) reveals the next
tile on a known solvable route in blue. If the current selection does not
follow that route, it truncates to the matching prefix; it never selects
the hinted tile automatically. Re-requesting the same visible hint is
free. Each distinct hint reduces the target-completion bonus by 25
percentage points, without reducing the base word score or completed
target count. Hint use survives a same-target redeal, including one
after scoring a non-target word. Completing a goal or choosing a
different target starts a new hint allowance.

The target sampler now gradually raises its desired length ceiling
with completed goals in the current run. Latin Compact starts at 8
and progresses toward 25 tiles; Standard starts at 20 and progresses
toward 56; Grand starts at 40 and progresses toward 64 (the current
dictionary letter limit still applies). The Unicode paths start at
4/6/12 and progress toward 8/14/20. A sparse dictionary can force a
shorter target or a verified fallback. These are target-selection
preferences, not restrictions on the player's other valid submissions,
nor claims that real words exist at every length. The Latin sampler
prefers eligible curated long entries when they fit. Native and
Cyrillic samplers retain exact dictionary records and orthography.

Local strict GCC C11, address and undefined-behavior sanitizer runs
passed 768 seeded Latin/native hint rounds and reran all 1,874 input
cases successfully. Exact Git blob IDs of tested files:

- shelf_variant.h: 8c0fc588b1267b77a8577362ecfb153b9b2c0815
- shelf_variant.c: bb26f1abfcdbb510eefb5a8b71b8292764b95e86
- shelf_input.c: afa7aad9df04202fa82ee006d1d37fe80cafd82d
- native_hunt.h: 7abedd4fecffad040d1dad53d922a7ef7e06ea58
- native_hunt.c: c279bb89e36e4c1984c62d33bb4c8769e240ce2b
- shelf_hint_test.c: 18af089ae9db883902c936b98870f386aa473f91

The host regression and DS input regressions are committed. This pass
does not verify full DS compilation, native UI rendering, hardware
performance, or the new vocabulary totals. The old Classic, Daily,
legendary and save formats are unchanged.


## Follow-up: side words, clean streaks and actual CI recovery

A round now awards at most eight distinct non-target words. Exact ASCII
spellings or Unicode tile sequences are retained in fixed-size live
storage; duplicate words and further side words after the cap do not
score. Same-target redeals preserve the history. The required target
remains acceptable at the side-word cap. Completing it resets the side
allowance for the next target. Successive hint-free targets add 100
points per consecutive clear after the first, capped at +400 (five
clears); an assisted completion resets the clean streak. This is an
additional flat reward, not a multiplier. The existing hint penalties,
unlock counts and WVH2 save format remain unchanged. All three language
frontends show side progress, clean streak and specific rejection reasons.

Local GCC C11 strict warning and address/undefined-behavior sanitizer runs
passed 768 seeded reward cases; the preceding 768 hint and 1,874 input
cases also passed against the updated shared core. Exact tested blobs:
shelf_variant.h c9cab86d32c560fef72324034ddef121b1d84b5f,
shelf_variant.c e123d521576dd460c079179ec3a4329452fceb2b,
native_hunt.c 780147b214433f5b66dce0dde100f6599c655628,
shelf_rewards_test.c 4883b05737f8f4adc96a1aa40976708d0c8084d6.

CI investigation: run 46993487293 failed because the Makefile copy
loops used single-dollar shell variable references. These now use
literal double-dollar references; run 46995017274 subsequently passed
the complete host check and built a 17,157,120-byte retail NDS. That
run still failed the static budget: 47,421 bytes of remaining reserve,
below the existing 65,536-byte requirement, with _dtoa_r and
_svfprintf_r linked. The two new full snprintf calls in legendary.c
and gfx.c were replaced by bounded filename construction and integer
formatting. No RAM, ROM or emulator check was weakened. A successful
new linked-memory audit and emulator test remain required.

Actual source-candidate results from workflow run 46983110799:
zh-Hans 79,244 (+54,244); zh-Hant 79,115 (+54,115);
ko 26,577 (+1,577); hi 20,392 (+4,730); id 20,171 (+12,020);
tr 142,135 (+134,303); el 200,000 (+193,973). Japanese failed at
upstream network access, but earlier successful run 46790882262
reports 200,000 (+175,000). Its unexpired Japanese candidate artifact
15561604238 retains source.gz with SHA-256
4d2a8422a06406fb0d7d1bdfa3e5ae8ffee997fe709909ac42a13b05d6edd415.
The workflow now uses this exact earlier snapshot only if primary
download or gzip validation fails; the fallback remains subject to
hash checking and all ordinary source and pack validation.

Across these separately successful intake jobs, 629,962 additional
candidate records give 767,634 projected records including original
bases. The source runs are different revisions; this is not a single
verified embedded-ROM total. New integrated builds, staging audits,
redistribution/license review, and actual emulator results are still
required. The 200k per-language objective is not yet complete.


## Follow-up: verified retail candidate and lossless Latin memory packing

Run 46995716524 at revision 9c760c2 passed the full host check and
retail linked-memory/ROM budget audit. It uploaded wordPass artifact
15666109575 (17,119,232-byte NDS, with matching ELF and budget report).
The subsequent Cyrillic preview failed its existing 64 KiB reserve gate
(NL 34,413 bytes), so the dependent emulator job was skipped. Earlier
21-language and experimental Latin-growth ROMs compiled and passed their
packed-language audits (2,739,358 and 3,639,358 records respectively),
but failed their linked-memory reserve gates. These are not approved
integrated releases.

The new WPC3 format removes only unused bit padding in staged WPD3
dictionaries. All canonical WPD3 source files, words, tiers, ordering,
password pools, spelling-variant tables and source notices stay intact.
The build generates a compact built-in English image and compacts
staged Latin dictionaries after the existing Qu filter and optional
Latin-supplement staging. The runtime accepts both formats, using the
appropriate record widths for exact lookup, bounded prefixes and target
sampling. Short compact keys retain integer-only binary search. The
language audit reconstructs original WPD3 records, including the exact
original hash for the Latin growth baseline. The RAM gate measures the
actual staged packs; its minimum reserve is unchanged.

Independent exact-key roundtrip checks of the actual source blobs:
English 183,419 entries, 1,206,266 -> 1,156,084 bytes (-50,182);
Dutch 220,000 entries, 1,638,962 -> 1,579,056 bytes (-59,906).
Together these 403,419 unchanged records save 110,088 bytes when English
is linked and Dutch is active. This is format-level arithmetic, not a
measurement of the final integrated executable's free heap.

The exact compact_latin.py blob 3c891ba9ccefd5abba863626f08c5cf732233a23
passed its local selftest (all 18 lengths, tiers, exact reconstruction and
damaged input rejection). New host fixtures exercise compact lookup,
prefixes, target sampling and budget accounting. The latest compact
build and those additional C/CI checks remain unverified. The enlarged
native-growth ROM still requires a successful source-staging, memory
audit and integrated emulator test.


## Follow-up: complete retained Latin supplements and native loading improvements

The combined candidate at revision 3caf03f7fe78261edca0f72458d7e000ac55313c
passed native staging, full host checks, real native pack C-loader tests
(including Greek first and last), ROM compilation, exact 4,269,320-entry
packed audit and the original DS RAM-reserve gate. Artifact 15747568767
in run 47147929375 is a compiled candidate, not a final release. Its five
emulator jobs were still queued when this follow-up was prepared.

Added optional EN_FI_GROWTH_DIR to the combined pipeline, retaining all
nine existing Latin supplements, all eight native supplements, and both
Cyrillic packs. Pinned English and Finnish outputs from run 46983110799
are verified against the original dictionary/pool bytes, exact source
Git blobs, report counts, rare tiers, disjoint playable paths, and
source-to-normalized spelling rows. Independently checking the downloaded
artifacts against the actual previous ROM confirmed all 100,638 additions:
EN 183,419 + 638 = 184,057; FI 220,000 + 100,000 = 320,000.
The English supplement opens lazily with its exact expected count.
Both are available for manual Full-library Classic and Word Hunt, with
English restricted to Both spellings. Daily, training, original automatic
hint generation and published password pools remain unchanged.

Boot discovery now reads just the bounded native headers (192 header
bytes across the eight CJK2 files, plus filesystem operations). The full
payload/glyph/index/metadata/CRC checks still happen on launch. A pack
that fails definitive launch validation is disabled with a safe English
fallback in Classic and Hunt. Cold boot therefore no longer scans the
entire 7,705,974 bytes of native base pack data; no wall-clock hardware
timing is claimed.

Native metadata validation now reads sequential 1024-byte chunks, copying
records across chunk boundaries into the existing validated metadata
cache. Independently replaying the exact batching algorithm against all
137,672 metadata records in the previous combined ROM verified byte-for-byte
record identity and 4,358 chunk reads instead of 137,672 per-record reads
(96.83% fewer calls). This is a count of requested reads, not a measured
DS speedup. Whole-file and payload checksums remain unchanged. Fault
injection regression requires the new CJK2 header probe to issue just
two reads. The combined workflow retains the separate damaged-pack
emulator cases and now exercises real supplemental Classic words in all
eleven Latin languages.

The next ROM must audit exactly 4,369,958 entries and 1,000,638 Latin
supplement entries. These are target counts until the latest integrated
ROM audit passes. The additional source packs and read-count model were
independently verified locally; the new C source changes and exact
integrated emulator execution remain unverified. No prior vocabulary,
achievement or save format has been removed. The earlier Greek failure
still needs actual DS emulator confirmation; a successful host load alone
does not demonstrate a fix.

## Follow-up: explore the same shelf after bonus words

All Word Hunt frontends now continue on the same board after a side-word
result. A/NEXT dismisses that result without changing the tiles, target,
planted solution, RNG, score, side-word history, streak, or hints used.
The next target is still generated only after the current target is cleared.
X remains an explicit same-target redeal when no result is pending, and
repeated side words remain rejected. No new saved fields or dictionary
changes are introduced. The host reward regression checks exact live state
preservation, native tile preservation, repeated resume rejection and
protection against resuming a cleared target. New CI results are required.
The combined ROM workflow also serializes builds by ref, retaining the
active run and replacing obsolete pending runs rather than cancelling
active verification.

## Follow-up: hidden bonus paths

New Word Hunt deals attempt to plant up to two, three or four additional
short words on Compact, Standard or Grand boards respectively. Candidates
come from the active validated base dictionary and respect language tile
rules. A temporary reservation mask protects the main route and earlier
bonus paths; candidates cannot match the target, earlier planted words or
already scored side words. Placement is bounded, so tightly packed boards
or sparse dictionaries can receive fewer bonus words. Ordinary random tiles
remain where no bonus word is planted. No new vocabulary files or save
fields are added. Classic, Daily and training generation are unchanged.
Host tests cover Latin and Unicode placement and score preservation; an
independent JavaScript geometry model found a disjoint four-tile path in all
768 tested seeded boards with a five-tile target. Compiled C and DS emulator
verification remain pending for this revision.

## Follow-up: per-round side-word log

Tap the top of the Word Hunt side panel (LOG / СЛОВА), or hold DOWN and
press SELECT, to review up to eight accepted side words. The upper screen
shows all eight slots. Latin spellings up to 64 letters wrap onto two lines;
Unicode paths show the stored tile sequence, with Ukrainian apostrophe
positions preserved in transient round metadata. B, A, START, the panel or
the same chord closes the overlay without advancing the round. The board,
selected chain, score, target, hint allowance and history are unchanged;
only a pending stylus drag is cancelled. The log is transient and does
not change the existing career/save format. Host coverage checks exact
side-word retrieval, bounds and overlay open/close state preservation.
Native display and controller behavior still require emulator verification.

## Follow-up: indexed long-word lookup and board adjacency

The 252-entry curated long-word list and source comments remain intact.
Generated locale ranges and two compact ordinal arrays cost 528 bytes of
read-only table data; the active locale is searched by binary search and
enumerated in its original source order. This reduces a worst-case full
252-entry scan to at most eight spelling comparisons in the largest locale.
The index is checked in make check; after editing long_words.h run
python3 tools/lang/index_long_words.py. Independent model tests compared
11,088 lookup cases with the previous scan.
The shared Word Hunt hex adjacency test now rejects distant pairs before
coordinate decoding and uses constant divisors for the 5/8/10-row fields.
An independent model checked 147456 pairs across 2-10 rows and columns;
the host regression covers every pair on the three real fields. Seeded
adjacency and path rules remain identical. No hardware timing or full
post-change build is claimed until CI/emulator verification finishes.

## Follow-up: incremental manual Classic supplement validation

Native manual Classic now opens the validated base board before processing
its optional CJX supplement. The same complete checksum, sorted-key,
glyph, disjointness and metadata-offset checks are applied in bounded
960-byte batches. The unverified file is separate from the published
stream, so no lookup or long-chain acceptance uses it before validation
finishes. The loader also compares and decodes each key in one pass,
without copying the individual records. The lower screen identifies
loading or unavailable expansion data. Leaving Classic closes an in-flight
file. Daily and training remain base-only; Word Hunt keeps its synchronous
validation and full target sampling behavior. Host tests cover incremental
progress, cancellation, exact results, and corrupted-checksum rejection.
The emulator regression retains its original launch deadline, exercises
base-board selection during validation, and requires full supplemental
counts before testing stable rendering. New integrated build results and
hardware timing are not yet known.

## Follow-up: complete vocabulary edition input priority

Revision f566ea5 built the full 4,369,958-entry packed edition; the
standard and integrated builds passed, as did five combined emulator
suites. The remaining legacy suite failed its new selection-during-load
assertion. Native Classic now advances four 960-byte validation batches
only when no input is pending, held or released. Host coverage explicitly
submits a base word before validation and verifies the full supplemental
word and long-chain paths after readiness. Combined CI includes that
frontend regression and packages the curated 252-entry source list and
index with the existing packed-vocabulary audit. The original entry
frame limit remains; the separate validation deadline is increased to
account for smaller idle batches. No packed vocabulary counts or game
modes are changed. The new revision still requires CI confirmation.

## Follow-up: uniform language chooser

All editions share 11 rows per column, a 13-pixel pitch and uniform row
hitboxes. The full 21-language edition has an 11/10 column split; the
11-language retail edition has one full-width column. Language IDs,
preference persistence, availability checks and up/down cycling are
unchanged. Left/right selects the counterpart when available. A single
highlight and saved-language marker replace per-row framing and badges;
preview status and load errors occupy a single footer. The top screen
shows the selected language, current/unavailable status and availability
count, without title animation. The touch banks render only on focus or
saved selection changes (or a visible error); the top uses dirty slices
rather than a periodic redraw. The standalone strict C11 geometry test
passed 245,760 touch points across the five supported picker counts.
Emulator fixtures now use one shared coordinate helper and assert stable
idle rendering on both screens and horizontal controller navigation.
Full DS verification and hardware frame timings remain pending.

## Follow-up: static challenge HUD optimization

The Latin and Cyrillic Word Hunt and Legendary upper screens have no
frame-driven animation. Stop the periodic top-screen slice rotation for
these modes once their dirty slices settle. Include career records, Grand
unlock progress, save status, and Legendary award flags in signatures so
changes still invalidate the correct display. The lower screen cache is
unchanged. Emulator coverage checks idle stability, log opening and exact
board restoration. Also migrate the Cyrillic lifecycle test's remaining
old chooser coordinates to the shared language selector helper. The
previous revision passed host tests and DS compilation; this revision
requires its own verification. No measured FPS improvement is claimed.

## Follow-up: free recovery of an overlong correct target

If a Word Hunt chain already spells the full target but has accidental
trailing tiles, the hint button now removes only the excess. The correct
spelling path, score and paid hint count are retained, even when the hint
allowance is exhausted. The same rule applies to Latin and native tiles.
Tests cover planted and alternate routes, full allowance consumption,
exact path retention and subsequent successful submission.

## Follow-up: native long-target length fallback

The eight streamed native supplements index their first and last validated
ordinal per tile length during the existing scan. This costs 168 bytes
and does not change the packed files, dictionaries, checksum or save format.
Word Hunt retains its ordinary base/fence/random selection; if these miss a
rare eligible longer length, the endpoint lookup supplies an actual word
of that length using at most four extra seeks, excluding the previous goal
where possible. The index is inaccessible before full validation and is
cleared on close. Synthetic mixed-length and >65535 ordinal fixtures, plus
all real native pack endpoints, are checked in the host regression suite.
No new dictionary entries are added; existing long entries become easier
to encounter in normal progression. Full verification is pending.

## Follow-up: source-backed long vocabulary in the massive edition

The combined build now opts into a bounded extension of its 252 curated
long words. The nine Latin candidate artifacts from successful run
49066617387 retain the exact original short supplement hashes and carry
new source-checked long inventories. EN/FI retain run 46983110799. The
stager pins all eleven inventory digests/counts, verifies normalized
spellings and physical tile lengths, excludes curated duplicates, and
selects up to 64 per locale across represented lengths. Selection is
stable and bounded to protect DS RAM and dead-shelf search time. A compact
WLG1 table is compiled into the combined ROM, searched by locale and
binary search, and enumerated after the original curated list. The ROM
audit requires the exact staged bytes and reports the extra long count
separately from 4,369,958 packed dictionary records. Source mappings and
provenance ship with the artifact. Standard ROMs remain unchanged. The
new entries are source-checked forms, not necessarily distinct headwords;
actual selected counts and RAM/ROM/emulator checks are pending.

## Follow-up: long-word runtime verification and selection cost

The active locale's curated/generated long-word iterator is already an
exact validated rare-word list. Word Hunt now skips its scan in Common
library, English dialect-only mode, short recovery rounds, or when even
Qu expansion cannot fit an extended spelling. Eligible scans no longer
repeat binary dictionary searches for every candidate. Physical tile
length remains authoritative, so a Qu-compressed long spelling may fit
fewer than 21 tiles. The WLG1 reader bounds each terminator scan to 65
bytes and rejects offsets into its index table. The combined Latin
emulator suite now plants and submits a newly staged long word for every
locale with additions, checks exact score, rare tier and the entire live
word buffer. It continues exercising the original short supplements.
These are new regression gates, not a claim that the pending ROM passed.

## Follow-up: linear-time alternate-route hint joins

The shared Word Hunt hint engine previously revalidated the entire
selection and planted suffix for every potential joining point. It now
validates the longest usable suffix once and walks the candidate prefix
once, tracking the furthest overlapping suffix position. The longest
valid join is unchanged, including the ordinary planted-route fallback.
For a 64-tile target the candidate check no longer repeatedly traverses
the same 64 cells. Temporary storage is two 100-byte arrays; there is no
persistent state or save change. The host suite compares the result
against the former algorithm across 9,216 seeded searches, including
invalid suffix and duplicate-selection fixtures. The previous correct
overlong-target recovery remains unchanged. Full build verification is
pending.

## Follow-up: bent hidden bonus paths

Keep all six existing straight directions and their seeded search order.
Only if none can fit the requested bonus spelling, search adjacent free
cells for a bent route of at most five tiles. The fallback has a shared
256-node budget per placement, consumes no additional random values,
protects the main target and prior bonuses, and restores every temporary
reservation on failure. It is shared by all 21 Word Hunt language paths.
A five-tile corner fixture is checked across 256 seeds, with uniqueness,
adjacency, reservation preservation and disconnected-mask rollback tests.
The new compiled regression and final ROM verification are pending.

## Follow-up: restore original DS memory reserve

The first combined long inventory build selected exactly 640 new words
(64 in each non-English Latin locale; the English inventory was already
covered by curated words). Its packed table was 19,343 bytes, but linking
it into ARM9 left only 50,477 bytes of static reserve for Ukrainian,
below the unchanged 65,536-byte gate. The table is now split into
locale-only NitroFS images. A tiny generated size/checksum table remains
linked; the active Latin locale alone loads its image on demand, bounded
to 4,316 bytes, and the dictionary reset frees it before a language switch.
English has no new image in this pinned inventory. Missing, changed or
malformed files leave the original curated words usable. The ROM audit
checks every embedded file against the exact staging digest and the RAM
budget includes the optional active Latin image. All 640 selections are
retained, rather than relaxing the memory limit. New ROM verification is
pending; the previous bent-path host regression passed.

## Follow-up: remove full printf dependency from optional dictionary loader

Revision 6435068 passed its host and native staging checks, but the DS
budget report showed that the new snprintf calls linked _dtoa_r and
_svfprintf_r and reduced the Ukrainian reserve to 28,309 bytes. Move the
cold file loader into a separately size-optimized module and build paths
with bounded byte copies, not formatted I/O. All 640 selected additions
and the 64 KiB reserve gate remain unchanged. The host loader test opens
real temporary WLG1 files, checks locale switching, caching, missing and
corrupt file fallback, wrong-locale rejection, and reset. The ROM check
continues rejecting full float printf helpers. A new combined build must
confirm the linker reserve; no recovered byte count is claimed yet.

## Follow-up: native Grand Shelf raster and input readiness

The combined 4c51420 candidate passed its memory audit and five emulator
suites, but the normal-order native Hunt run failed a Grand selection
after Simplified Chinese. The prior Greek-first run passed. The exact
cause is not yet established. The large 12-pixel and log 10-pixel glyph
renderers now use fixed nearest-neighbor coordinate maps rather than
variable division inside every painted pixel. Each lower LCD bank keeps
its own tile/code/style cache: unchanged cells are not repainted on a
tap, and the panel is repainted only when its state changes. Full redraws
remain mandatory on invalidation, size or handedness changes. Cache
entries compare actual tile codes as well as style; no glyph pointer
survives a language change. The host raster regression covers every
16-bit row mask at both sizes and alternating bank updates. The native
emulator test waits for the completed frontend epoch on a size/next
transition, validates the target adjacency and identifies the exact lost
tile while retaining the original four-frame hold and two-frame release.
No claim of a fixed input regression or measured hardware FPS is made
until the new ROM finishes verification.

## Follow-up: shared changed-tile rendering across all Hunt languages

The native raster host regression passed 1,441,792 exact scaled pixel
comparisons and 1,413 changed-cell draws versus 39,936 full draws.
Move its two physical-bank caches into the main renderer and reuse them
for Latin, Cyrillic and CJK Hunt. Latin and Cyrillic now share their
existing geometry, colors, label handling and tile loop; only changed
cells and panel state repaint. Cache identity includes the locale,
handedness, size and exact palette values. Loading screens explicitly
invalidate both banks. The same two caches serve every language rather
than allocating separate copies; only small palette/locale metadata is
added. Existing native test coverage now checks shared theme identity.
All word, score, audio and save formats remain unchanged. The previous
combined build's emulator result and full validation of this extension
remain outstanding.

## Follow-up: prepared stylus tracing

The shared held-stroke input path now prepares its hit geometry once,
translates handed coordinates once, and walks the original Bresenham
line with direct cached row/column reads. Stationary input needs no
hit probe; movement whose endpoints lie inside the same rectangular
tile cannot cross another tile and skips the sweep. All other strokes
retain the original adjacency, gutter, backtracking and cancellation
rules. There is no new persistent runtime data; a probe counter exists
only in the host QA build. The regression compares complete VsGame
state against the old per-pixel implementation across 98,304 seeded
motions, including local jitter, distant sweeps, gutters, canceled
strokes and both hands. It retains the exhaustive existing pixel-map
and full-board selection checks. Build and emulator verification are
pending.

## Follow-up: partial top-screen invalidation

The prepared-stylus host run passed 98,304 exact strokes and 589,824
pixel-map cases (3,309,826 probes versus 3,750,806). Lower LCD banks
already repaint only changed tiles. The shared top HUD now separates
header/target, score, live word, definition and record/save signatures
instead of invalidating all four 48-row bands on every epoch. Native
status and definition text cross band boundaries, so both affected bands
remain dirty. The log still invalidates all bands, as do locale/palette
changes. The live word retains conservative epoch invalidation for
same-length selections. The new host regression covers the three HUD
layouts, target/prefix, record, status, theme and log transitions.
No save/content changes; compiled and emulator validation are pending.

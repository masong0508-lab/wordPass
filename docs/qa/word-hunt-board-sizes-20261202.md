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

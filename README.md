# wordPass

## Latest performance and gameplay pass

The full-vocabulary candidate now has a more effective bounded native-language
hint search, exact selected-word lookup caching, and a repaired original-DS
memory budget. The eight-language hint sample uses 64.1% fewer path visits,
while the combined build retains all 4,369,958 audited dictionary entries and
its separately inventoried long-word additions. See the
[December 13 upgrade record](docs/qa/wordpass-upgrades-20261213.md) for measured
results, regression coverage and the limits of those measurements.

## Current integrated build: 21 languages

Main now contains the complete pending tutorial and language-integration stack,
including both Indonesian and the recovered Greek branch. The combined DS build
is produced by the **WordPass integrated languages and sourced ROMs** workflow;
its artifact is `wordPass-21-language-main-candidate`. The workflow runs on main
pushes as well as relevant pull requests and manual runs.

The 21-language build retains language IDs 0–19 and adds Greek at 20. Its
eight native dictionaries now contain **137,672 playable entries** from pinned
CC-CEDICT, JMdict and English Wiktionary/Kaikki sources. This pass appends
**1,751 Greek** and **737 Turkish** source-attested noun/adjective forms.
All **135,184 entries from the preceding expansion** retain their original order,
readings and meanings, and its glyphs remain identical. Every one of the 1,539
originally released native records also keeps its
word order, reading, meaning and tile IDs. Released glyphs, UI strips and the
ASCII font are retained exactly. Historical Daily vocabulary stays unchanged
through November 29, 2026; Classic and later Daily dates use the expanded pools.

| Native dictionary | Entries |
|---|---:|
| Simplified Chinese | 25,000 |
| Traditional Chinese | 25,000 |
| Japanese | 25,000 |
| Korean | 25,000 |
| Hindi | 15,662 |
| Indonesian | 8,151 |
| Turkish | 7,832 |
| Greek | 6,027 |

The native-language board now follows quick stylus drags through crossed tiles,
including reverse drags that shorten the selected word. Crossing an empty hole
stops that gesture until the stylus is lifted; revealed diamonds remain playable.
Hint first searches for a word clearing every flame about to escape on the next
fire step, including flames above open-hole chimneys. The search has a fixed work
limit and retains the existing fallback if it cannot find a saving word within
that limit. Training and turns without imminent fire keep their previous hint
order. See the [playability pass record](docs/qa/wordpass-playability-20261129.md).

The next native gameplay pass screens impossible word candidates by visible glyph
multiplicity before searching adjacent paths. It preserves the work ceiling and
prevents absent letters from consuming the DFS budget. Press **SELECT** on a
native board to cycle useful published clues without spending a move or changing
your word selection. See the [hint and clue update](docs/qa/wordpass-hints-20261130.md).

The separate experimental Latin growth build adds 100,000 source-checked
rare word paths for each of nine languages using streamed manual Classic
validation. The default ROM, Daily, tutorial and automatic hint searches
retain the existing dictionaries. See the [growth integration report](docs/qa/wordpass-latin-growth-20261201.md)
for build instructions, source provenance and remaining limitations.

Readings retain Japanese kana and source accents. Longer English meanings are
stored in full, with wrapping and visible clipping on the DS screen. The new
indexed format keeps only the active language's tiles and lookup tables in
memory and reads definitions when the displayed word changes. The expanded
build uses a 32 MiB ROM-content budget; the original DS memory boundary and
64 KiB minimum static reserve remain required checks.

For a local combined build, generate assets with
`python3 experiments/cjk/gen_expanded.py --out native-packs`, and prepare the
real RU/UK packs following `docs/CYR-SOURCES.md`. Run `make clean` before
switching ROM flavors, then build with
`make WP_21_MAIN=1 CYR_EXTERNAL_DIR=sourced-preview CJK_ASSETS_DIR=native-packs`.
The checked-in selections are sufficient to generate the native packs; a build
does not fetch mutable dictionary URLs or require wordfreq. Python, Pillow with
RAQM and the Noto fonts are needed for raster generation. The original
11-language build, 13/16/20-language configurations and CJK1 generators remain
available. The older descriptions below explain those preserved configurations.

The [source notices](experiments/cjk/imported/NOTICES.md) describe licensing,
snapshot hashes, selection rules and mechanical-selection limits. The Japanese
name filter is deliberately conservative and can also omit valid capitalized
common terms. New vocabulary has not received comprehensive native-speaker
editorial review.

The [reconciliation record](docs/qa/wordpass-main-reconciliation.md) records the
pending PR heads and earlier integration. The [deeper recovery audit](docs/qa/wordpass-recovery-expansion.md)
accounts for the retained branches, old PRs, source copies and archived PR95
material. The staged fire ramp remains an [explicit experiment](docs/experiments/LOCKDOWN-RAMP.md).

**Bookworm × Minesweeper for the Nintendo DS.**
Find every letter of a hidden password to clear the shelf. Chain the visible
letter gems into words to score, put out flames and earn clues. Hold a shoulder
button to *peek*, read the clues, and peel chosen gems to uncover password
letters. The slots fill automatically in any discovery order; no password typing.

![build](https://github.com/masong0508-lab/wordPass/actions/workflows/build.yml/badge.svg)


## Get the ROM

- **Expanded 21-language game:** open the latest successful [integrated-language workflow](https://github.com/masong0508-lab/wordPass/actions/workflows/sourced-cyr-preview.yml) and download `wordPass-21-language-main-candidate`. It contains the unified ROM, matching ELF, source manifests, notices and audit evidence.
- **Original retail and preview ROM set:** open the latest successful **build** under [GitHub Actions](https://github.com/masong0508-lab/wordPass/actions/workflows/build.yml) and download the `wordPass-complete-ROM-set` artifact. Inside is `wordPass-ROM-set.zip` plus its `.sha256` checksum. The ZIP contains `wordPass.nds` (regular game), `wordPass-cyr-preview.nds` (**experimental Russian/Ukrainian DEMO only**), usage notes, a JSON manifest, ROM checksums, the full third-party attribution inventory and source/rights notices. New v2 manifests hash every accompanying notice as well as both ROMs; verification still accepts historical v1 archives. This improves provenance integrity but **does not certify outstanding data or music redistribution rights**. The two ROMs remain separate; use the retail ROM for normal play.
- **Single ROM:** the same workflow still uploads `wordPass` (regular ROM and matching ELF) and `wordPass-cyr-preview` (opt-in demo). Tagged versions (`v*`) currently attach the regular ROM to a release.
- **On your own machine:** install Docker and run `./build.sh`. The ROM appears as `wordPass.nds`. The Docker image is pinned so the ROM boots in DeSmuME, melonDS and on hardware.
- Play it in melonDS or DeSmuME, or copy it to a flashcart. The ten extra languages live in the ROM's own filesystem, so use a flashcart that runs the ROM normally.

## Earlier build configurations and roadmap

The sections below retain the development history of the earlier build flavors.
The current 21-language configuration is described at the top of this page.

The separate Russian/Ukrainian engineering ROM is still a **demo**, but it
now gives fair Minesweeper-style numbered clues instead of showing which
unopened tiles hide password letters. Russian and Ukrainian remain distinct
languages with separate alphabet/data packs, not a language named Cyrillic.

**[docs/ROADMAP.md](docs/ROADMAP.md)** tracks the remaining release work and
the staged expansion from the current 11 playable languages into Cyrillic,
Japanese, Korean and Chinese. The separate engineering ROM already lets you **play Russian and Ukrainian
demo shelves**, including themed passwords, word chaining, peels and numbered
clues. **Neither language is finished or available in the normal retail
Classic/Daily picker.** The optional source-backed variant includes much larger
unreviewed word lists; complete UI translations, native-speaker proofreading,
rights review, mode parity and physical-hardware performance validation remain
open. Chinese and Japanese now have a separate opt-in 16-language integration candidate; Korean is a future milestone.

## Russian and Ukrainian main-game integration (development candidate)

The source-backed 13-language candidate uses the same title, language picker
and save preference as the original eleven languages. Choose **Русский** or
**Українська** (marked BETA during integration), then use the regular
Classic, Daily or Tutorial button. The selected language survives reboot.
Both real 100,000-word packs and the themed password pools are included in
one ROM, while only one pack occupies the DS heap at a time.

Build with `make WP_CYR_MAIN=1 CYR_EXTERNAL_DIR=sourced-preview` after
generating the pinned source packs (see the sourced language workflow and
docs/CYR-SOURCES.md). The ordinary eleven-language build and separate
engineering preview remain available. This is a development candidate:
the Unicode board still uses its own progression rules and language-specific
checkpoints. Daily uses a date-seeded puzzle with a single scored attempt per
language and day. A verified FAT reservation is required before a scored
attempt; repeat days, earlier dates and no-card sessions are practice. Explicit
exit records the score so far, while a reset leaves the date consumed.
Daily results and streaks appear on the upper ledger screen. The shared title and options
screens are localized, and the Classic fire preference actually adjusts
Unicode shelf heat and burn cadence. Training and Daily ignore this preference.
The full Unicode dictionary is always active; common-only and English spelling
filters are visibly unavailable. The unified build stores the full Latin composite cache in otherwise-unused
LCDC VRAM bank D instead of competing for original-DS main RAM. The same
bank now caches all ordinary gem glyphs in the active Unicode alphabet,
plus the existing password-plaque sprite and heat-bar gradients. All use
aligned halfword/word access; the whole layout fits inside 128 KiB.
The Unicode atlas is regenerated on a language or theme change, not each frame.
The integrated Russian/Ukrainian tutorial also uses the regular four-button
touch panel: submit, clear, hint and open/cancel. After the first word,
tap Open and release on the indicated tile; dragging away cancels for free.
Every lesson is playable without a shoulder button, while L+touch and
controller shortcuts remain available. The localized Rules footer also opens
the full eight-page guide by touch from a live shelf or tutorial, preserving
the selected word and score. The separate engineering ROM
retains its original three-button tutorial.
In integrated Classic and Daily, the top LCD explains how to earn the first
clue, then displays the focused published clue as remaining password letters
over covered neighbors, with actionable + / - / compare guidance. A live word
selection takes precedence. The integrated word readout shows the minimum
three-letter length, the accepted-word score and added heat (including
overtime), with a warning color when the meter reaches its ignition threshold.
Hints first try a valid word crossing the lowest active flame, even if an
ordinary longer word exists. The extra search is bounded and falls back to
the previous solver when that flame cannot be reached.
After the normal hint is spent and at least one move has been made, clearing
the current chain offers a one-time recovery button. Two deliberate taps
confirm the existing paid recovery (one move and two base heat, plus any
overtime); touching elsewhere or using a key cancels the confirmation.
The action plants a playable word without awarding points or revealing
password letters, and keeps the same rules as L+R.
This uses the same public inference as training.
The integrated renderer uses one bounded word-selection mask and subtle
flame/valid-word edge animation. The shared
eight-page guide is localized in both languages and accessible from the title
or with L+Y during an active Unicode game. The integrated Classic and Daily
panels have touch buttons for submit, clear, hint and a one-shot peel.
A cancelled peel or free inspection of an open clue does not spend a turn;
the red exclamation mark warns about visible flame hazards. Physical
controller and stylus controls remain available.
Classic career totals (terminal shelf attempts, clears, words, peels,
revealed letters, highest score and shelf) are stored independently for
Russian and Ukrainian in the main ledger. Training, all Daily play and
abandoned Classic attempts do not enter these totals. Two checked alternating
8.3 FAT files per language and record type leave the existing Latin save and
checkpoints intact. Daily scores are local records, not online rankings.
Complete word-history and difficulty parity, native-speaker
editorial review and source redistribution review remain outstanding.

## Learn by playing

Start with **PLAY TUTORIAL** on the regular title screen (or hold L and press A).
It is a replayable practice shelf, not a scored Classic or Daily run.

1. Drag through the numbered gems, including the burning gem, and press A
   or SUBMIT. A real word puts out the flame, scores points and leaves a
   numbered clue at the endpoint. The practice flame stays still, and an
   unrelated word cannot skip the exercise.
2. Hold L (R in the left-hand layout) and tap the highlighted gem to peel it.
   The blank hole reveals a number: how many adjacent locations contain
   password letters, including already revealed diamonds.
3. Read the corner's 1: only one covered neighbor remains, so its real
   gold + marker guarantees a password letter. Peel it to reveal a diamond;
   the password tracker fills automatically.
4. Solve the remaining letters yourself from the open numbered clues.
   A gold + means every covered neighbor of the inspected clue is a
   password letter. Tap HINT (or press SELECT; R in Russian/Ukrainian
   preview) to focus another forced clue for free, not a hidden answer.
   In the preview, dedicated touch buttons also submit or clear a word. Explore any covered gem;
   blank peels reveal more clues. Tap an already opened number to inspect
   it without peeling or spending a turn. You do not type the password.
   The retail completion card has separate Classic and title buttons
   (A and B also work). Accepting the completed lesson remembers that
   onboarding is done, but never saves practice points or statistics.

Practice uses the selected language's real dictionary and scoring rules.
The stationary practice flame cannot spread or damage the shelf; no new
flames ignite and practice does not alter records.
In ordinary play, peeling costs a turn and adds heat, and short words also
add heat: use numbered clues to limit guesses and spell through flames.

For the experimental Russian/Ukrainian ROM, open the language picker and
choose Russian or Ukrainian separately. In that mode use the tutorial
button at the upper-right of the touch screen (or L+X), before starting
normal play. These lessons teach the same word, peel, clue and password
sequence and do not count toward ordinary progress.

## The guide

**[docs/GUIDE.md](docs/GUIDE.md) is the complete manual**: a five-minute quick start, every control, the hex board,
exact scoring with worked examples, how to read the peek numbers (with puzzles), the fire rules, all 40 pass themes,
Lockdown and the twists, the Daily Pass and the Ledger, strategy, and the file formats. Every number in it is checked
against the source and the data files by `tools/check_guide.py`, and every picture is taken from the running game by
`tools/emu/screens.py` (`make guide` redoes both).

<p>
<a href="docs/GUIDE.md"><img src="docs/img/chain_valid.png" alt="A valid chain on the play screen: STONE, with its value and heat on the panel" width="360"></a>
<a href="docs/GUIDE.md#6-peeking-the-heart-of-the-game"><img src="docs/img/peek_puzzles.png" alt="Three peek puzzles, as you see them and solved" width="360"></a>
</p>

## How it plays

- **The goal.** Uncover all the password letters beneath the gems. The front
  letters are for spelling words; they do not identify what is underneath.
  The top screen keeps the goal visible, and the panel shows **FOUND x/y**.
  Tap its password tracker to pause and open the goal explanation without
  spending a turn. Back returns to pause; START or B resumes.
- **Spell.** Drag the stylus across touching gems to chain a word (3+ gems),
  then tap **SUBMIT**, tap the last gem again, or press **A**. Scored tiles
  shatter and the column drops. Every word is a turn. The stylus is forgiving:
  a gem answers to a 12 px circle around its centre, a quick flick that skips a
  gem still picks it up when there is only one way through, and a drag never
  restarts the chain by accident (a gem it cannot reach flashes red instead).
  Tap an earlier gem to cut the chain back to it. Each accepted word also earns
  a **word clue at its last gem's location**, at no extra turn or heat cost.
- **Read the clue.** A small corner tab marks that location. In PEEK it becomes
  a numbered badge beside the front letter, and the latest clue's neighbours
  are outlined automatically. The number counts adjacent password locations,
  including found diamonds, and never counts the centre itself. The clue stays
  fixed when gems fall or refill. In PEEK, a small blue **-** on a covered
  neighbor means the displayed clue is already satisfied, so that neighbor
  does not hide a password letter; a gold **+** means all remaining covered
  neighbors must hide password letters. These are logical deductions from
  visible numbers, holes and found diamonds only, not automatic reveals.
  The **NEARBY** display also shows *hidden candidates / covered neighbors*
  when space allows (for example, **1/2** means one of two covered locations
  still hides a password letter). Fire warnings stay red: a safe deduction can still be dangerous to peel.
  A covered clue can still hide a password
  letter, even when its number is zero. Reusing an endpoint repeats its clue;
  ending a word elsewhere can add information.
- **Find a useful clue.** While holding **L or R**, press **SELECT** to move the
  d-pad cursor to a visible word clue or opened-hole number with an inspectable
  neighbor. It prioritizes clues that logically prove all or none of the
  neighboring covered cells contain password letters. Repeated presses cycle
  to further clues. This costs **no word hints, turns, peels, or heat**. A red
  fire hazard is never recommended as a safe peel. If there is no useful clue,
  release L/R and SELECT still offers the usual word hint.
- **Peek.** Hold **L** or **R** (or press **X**, or tap the **PEEK** button, to
  latch it for one peel), then touch a gem to arm it and lift the stylus to
  peel it off the board. Slide off the gem before lifting to change your mind.
  Touch an already open numbered hole in PEEK to inspect it freely; the
  clue stays selected after release and a latched PEEK remains available
  for the next actual peel. Behind a covered gem is either a **pass letter** (a diamond you can still chain through)
  or an empty **hole** with the same neighbour count as a word clue. The hole
  stays for the shelf; the gems below it still refill. Peeling is always
  available, without earning a token first. Every peel takes a turn and adds
  heat. Find the last password letter and the shelf clears automatically.
- **Fire.** Short words build **heat**: three letters add 3, four add 2, five
  or six add 1, seven and up are free; a peel adds 1 (2 in Lockdown). When the
  meter fills, the topmost gem of a column ignites. A new flame waits one turn
  before it starts to creep, then burns one row down per turn (every other
  turn on early shelves). Put it out by spelling a word through it. A flame
  hangs where it is when the gems under it are cleared. Holes are chimneys:
  fire falls straight through them. Diamonds are firebreaks.
- **Combo.** Words in a row without a peel each score 10% more than the one
  before, up to +50% from the sixth. A peel breaks the streak. The panel shows
  COMBO Xn and the third word of a streak calls it out.
- **Pass-letter streak.** Pass letters found by consecutive peels pay a bonus on
  top of the 100 x shelf each one pays: the second in a row +100 x shelf, the
  third +200 x shelf, the fourth and every later one +300 x shelf. A plain hole or
  a scorch ends the run; a word does not. The panel shows four pips under the
  score and STREAK Xn where the combo marker goes, and the second pass letter of a
  run calls it out. It is a score reward and nothing else: the clear rates are the
  same with and without it, a player who never peels earns none of it and one
  who peels at random almost none.
- **Word hint.** SELECT shows an accepted word on the board with the ghost drag,
  twice a shelf. It first searches common short words, prioritizing a flame,
  an unplayed word and then length. If none exists in that search, it tries
  longer paths and allowed rare words under LIBRARY FULL; diamonds can start
  a path too. A successful hint switches off latched PEEK so the next touch
  chains gems. Holding L/R with SELECT navigates existing numbered clues
  instead; it never spends a word hint.
  Ten idle seconds offer one for free. A word hint shows a path; submitting
  that word earns the neighbour clue.
- **Shuffle.** A board with no word left is re-dealt once a shelf (+3 heat)
  instead of ending the shelf.
- **Overtime.** Past turn 24 on a shelf (16 in Lockdown from shelf 10, later on
  shelves 6 to 9: 24, 22, 20, 18) every turn adds heat
  of its own (1, then 2 after twelve turns, then 3 ...), and in overtime the
  heat over the meter is kept and lights more gems, so a shelf you camp on
  burns instead of stalling. Words spelled in overtime score a tenth, so a burning shelf
  cannot be farmed for points.
- **Scorching.** Peel a burning gem, or the gem directly under one, and the
  flame hits the back layer. If a pass letter was hiding there, it is gone.

### Scoring

- **Words.** Letter values (Bookworm weights, Qu = 10) summed, times a length
  multiplier (x1 up to four letters, x2 for five and six, x3 for seven and
  eight, x4 beyond), times 10. Seven letters and up add a flat 200. A word
  through a burning gem adds 30 per letter. Each diamond (revealed pass
  letter) in the chain adds half again, up to two, so a word through two pass
  letters scores double. Spelling a word you already spelled on this shelf
  halves it (the shelf remembers its last eight words: the ledger on the top
  screen shows the last five). The panel previews exactly what the chain is
  worth before you submit, with its length multiplier and the heat it will add.
- **Pass letters.** Every pass letter found pays 100 x shelf on the spot, and more
  when they come in a row (the streak above).
- **Clearing a shelf.** Shelf bonus 1000 x shelf, a speed bonus of
  25 x shelf for every turn under 40, and a peel bonus: **PERFECT PASS**
  (+400 x shelf) when every peel found a pass letter, **CLEAN PASS**
  (+150 x shelf) with at most two wasted peels.

The curve pays roughly twice what earlier builds did, so best scores saved
by older versions will be overtaken quickly: they were set under the old
numbers.

### Fail states

| Screen | Cause |
| --- | --- |
| LIBRARY LOST | a flame was still on the bottom row when the fire advanced |
| PASS DESTROYED | you scorched a cell that held a pass letter |
| OUT OF WORDS | no accepted word remains after the shelf's rescue shuffle has been used or cannot produce one; longer words and diamond paths count too |

### Modes

- **Classic**: climb the shelves. Fire pressure and pass depth rise as you go,
  with a twist every third shelf from shelf 4 and three bookmarks per run.
- **Daily Pass**: one fixed shelf for everyone, seeded from the DS clock date.
  Same board, same pass. Pick it from the title screen or press SELECT there.
  See *Daily Pass* below.

### Daily Pass

- **One scored attempt a day.** The first Daily you start on a date is the
  scored one: starting it spends the attempt, even if you quit from the pause
  menu (the score so far stands). Every later start that day is **PRACTICE**:
  the same board, announced as PRACTICE RUN, and nothing from it is recorded
  (not the score, the streak, or the lifetime stats). The title button reads
  PRACTICE with your score. The pause menu has no RESTART row in Daily.
- **Modifier of the day.** The date picks one, and the title button names it:
  STANDARD (a meter of 6, the fire every other turn), EMBER (the meter holds 9
  and the fire moves every turn), DEEP (the pass is buried in the bottom three
  rows, the meter holds 9 and the fire moves every turn) or LONG (a
  seven-letter pass, or the nearest length the theme has, and a meter of 8).
  The four are balanced against each other (docs/BALANCE.md). Everyone still gets
  the same board.
- **Streak.** A scored Daily on the day after your last one adds to your
  streak; a missed day starts it over. The title shows STREAK n from 2 days.
- **The DS clock.** Daily needs a clock that reads 2025 or later. If it does
  not (a DS whose clock was never set), the button reads SET CLOCK and Daily
  will not start.

### The Ledger

Press **X** on the title, or tap the BEST line under OPTIONS, for **THE
LEDGER**: games played, shelves cleared, words spelled, perfect passes, rare
words, peek accuracy (peels that found a pass letter), the daily streak, the
best scored Daily and its date, and your longest word and best-scoring word. A Classic
run counts as a game when it ends on its last bookmark, a Daily when its
scored attempt ends. B, X or any tap closes it.

### Options

From the title (OPTIONS button or Y). Tap the left half of a row to step its
value back and the right half to step it forward, or use the d-pad (up and
down pick a row, left and right change it, A steps forward); the chevrons on
the row flash when they act. The top screen shows a sample board in the
current theme, accent and frame and a line about the lit row. The list always
sits in the same place, so flipping Hand never moves a row from under your
stylus.

| Setting | Values |
| --- | --- |
| Theme | Jewel, Ink (slate gems with a tinted edge), Candy (pastels), Ember (warm), Clear (colour-blind safe: yellow, blue, magenta, teal and grey, which differ in lightness as well as hue) |
| Frame | Gold, Silver, Accent |
| Accent | Auto (changes per shelf) or one of eight fixed colours |
| Hand | Right or Left: mirrors the grid and panel for left-handed stylus play |
| Fire | Relaxed, Normal, Fast |
| Music | On, Off |
| Library | Full (every dictionary word) or Common (rejects obscure words with TOO OBSCURE) |
| Spelling | Both (default), American only or British only. A word spelled one way only (color / colour, center / centre, traveled / travelled) is refused in the other setting with AMERICAN SPELLING or BRITISH SPELLING. Words spelled the same everywhere, and the -ize / -ise forms, always pass. In every language but English the row reads ENGLISH ONLY and does nothing. |
| Language | English (default), Espanol, Francais, Deutsch, Italiano, Portugues, Nederlands, Svenska, Polski, Dansk, Suomi: see *Languages* below. |

Settings, records, the Daily state and the ledger are saved to `wordPass.cfg`
on the card when a FAT filesystem is available (flashcarts with DLDI, DSi SD).
The file carries a checksum and still reads the older 28-byte format. A new
image is completed in `wordPass.cfg.tmp` before replacing the primary; on
cards that refuse replacing a name directly, the previous primary is kept in
`wordPass.cfg.bak` until promotion succeeds. Startup tries the primary, then
a valid temporary image, then the backup, falling back to defaults only when
none is usable. A recovered temporary image is protected before another save
can overwrite it. Without a card settings last for the session and the options
screen says so; if a write fails it says SAVE FAILED.

### Languages

The LANGUAGE option (the ninth row) and the language tag in the title's top left corner (tap it for the next
language) switch the whole game to one of ten languages: **Spanish, French, German, Italian, Portuguese,
Dutch, Swedish, Polish, Danish and Finnish**, besides English. The tiles come from that language's own
letter frequencies (each language has its own tile weights, letter values, vowels and rare letters, and the
Qu tile only where the language has one), the dictionary accepts that language's words, and every pass
word comes from a translated library of the same 40 themes, whose names the plaque and the shelf intro show
in that language. Library works in every language (Common keeps the 30,000 most frequent forms). The chosen
language is saved with the other options; one that is not on the ROM falls back to English.

The honest limits:

- **Letters are A to Z.** The board has 26 tile types, so words are normalised by stripping accents (a-acute
  is A, n-tilde is N, c-cedilla is C, umlauts and the ring lose their marks, o-slash is O, l-stroke is L,
  sharp s is SS, the ae and oe ligatures are AE and OE) and words that become the same collapse into one. You
  spell the stripped word. A letter a language hardly uses has no tile (no K or W in Spanish, no Q in Dutch
  and the Nordic languages), and words that need it are not in the dictionary.
- **The menus and prompts are translated too**: the title, options, panel, ledger, pause menu, results and fail
  cards, callouts, messages and the guide's animations are in the active language, in capitals and plain A to Z
  like the English text, shortened where a language needs more room. All of it lives in one file,
  `tools/lang/ui_strings.tsv` (id, scale, pixel budget, sample, then the eleven texts), which
  `python3 tools/lang/gen_ui.py` turns into `source/ui_strings.[ch]`; `make check` measures every string in every
  language against the width of the slot it is drawn in, so a long translation fails the build instead of being
  clipped. The eight in-game guide pages (HOW TO PLAY) come from the same file: each line is an id with colour codes
  and number slots, the numbers still computed from the rules, and every page in every language is checked
  for 38 characters a line and its 139 px of height. The guide's examples are the language's own: the letter
  values it lists and the numbers it works out come from that language's letter table, its example words (the
  board page's INK, the scoring page's QUIZ, the four words on the fire page) are words of that language's
  dictionary spelled with its tiles (`gen_ui.py` and `make check` verify it), and the theme names it quotes are
  that language's. The controller picture keeps START and SELECT as the console prints them and puts the
  language's word beside each where it differs and fits.
- **Daily boards are per language**: the Daily uses the active language's letter bag and pass pool, so a Daily
  in Spanish is a different board from the English one (and the same for everyone playing Spanish that day).
  Records (best scores, the streak) are shared across languages.
- **The first start shows a LANGUAGE chooser** (before the title; also from the title tag and A on the LANGUAGE row).
- **Spelling is English only** (it is about US and UK spellings); the option reads ENGLISH ONLY elsewhere.
- **The dictionaries are "every word a player is likely to type", not complete** (see `docs/LANGUAGES-DATA.md`:
  rare inflections are missing, and the Finnish list, cut at 220,000 forms, misses the rarest of a very inflected
  language; every theme of every language has the same pass-word standard as English, see below).
- Switching language is only possible on the title and the options screen; a shelf keeps the letters it was dealt.

Loading a language shows a short LOADING screen (about a quarter of a second in the emulator). English is
compiled into the program and always works; the other ten live in the ROM's filesystem (NitroFS, folder
`lang/<code>/`) and are read into heap memory when chosen, the previous language's buffers freed first. If the
filesystem is not there (a loader that strips it) only English is offered. Words and pass words are credited
in `tools/words/SOURCES.md`.

### Shelves

Every shelf draws its pass from a themed pool, and the plaque on the top
screen names it (PASSWORD - BINDERY). The **word library** holds about 17,700
pass words in 40 themes that cycle as you climb. The first eight shelves are
the bookish ones: **Bindery** (book, page, spine, jacket ...), **Ink** (nib,
font, quill, scribe ...), **Verse** (poem, rhyme, sonnet ...), **Tales**
(myth, fable, novel, chapter ...), **Atlas** (globe, compass, gazetteer ...),
**Archive** (codex, ledger, lexicon ...), **Lamp** (wick, candle, lantern
...) and **Study** (desk, shelf, lectern, bookmark ...). Then the library
opens out: **Beasts**, **Music**, **Herbal**, **Voyage**, **Cookery**,
**Myth**, **Anatomy**, **Play**, **Alchemy**, **Weather**, **Guild**,
**Smithy**, **Attire**, **House**, **Moods**, **Curses**, **Words**,
**Deeds**, **Motion**, **Traits**, **Clans**, **Minds**, **Folk**, **Times**,
**Making**, **Wares**, **Figures**, **Change**, **Trade**, **States**,
**Events** and **Lexicon**. Every pool runs from familiar words to obscure
ones, and a shelf only draws from the first 48 + 24 x shelf words of it, so
early shelves stay familiar and deep ones open the whole shelf. Daily Pass
sticks to the familiar end. The pass gets longer with the
shelf: four letters on shelves 1-2, five on 3-5, six on 6-8, seven on 9-12 and
eight from shelf 13 (a pool without that length lends its nearest), and the
last eight passes of the run are not repeated while the pool has a choice.
The words are checked against the dictionary, and the library never goes
rougher than a mild curse: the strongest words in it are *holy*, *damn*,
*crappola* and *moobs*.
The letters themselves come from a shuffled bag of 100 drawn without
replacement, so a shelf never starves of vowels or drowns in them, J, Q, X and
Z appear at most twice a bag, and a column that refills with nothing but
consonants gets a vowel at the bottom. Daily boards use a separate random
stream from the sparks and shakes, so two players on the same date see the
same board, the same refills and the same fire.

Shelves 1-2 are the gentlest **Classic** ones: the heat meter holds 10, fire
moves every other turn and the pass can sit anywhere but the top row. The meter
then shrinks a little every shelf or two (9, 8, 7, 7, 6, 6, 5, 5, 5) to 4 from
shelf 12; the fire moves every turn from shelf 4. From shelf 6 on it
is **Lockdown**: a heat pulse every six turns, a peel adds 2 heat (it eases in:
shelf 6 holds one meter step more, 8, and overtime starts later on shelves 6 to 9), the pass
buried low, and the music turns to one of the dark songs. Lockdown climbs in tiers
every three shelves (the panel reads LOCKDOWN, LOCKDOWN II, III, IV): the
pulse comes faster. From shelf 11 **twin ignitions** begin: one ignition in
eight lights two columns at once, one more in eight every two shelves, every
ignition from shelf 25. New flames go to a column that has no flame, so flames
do not stack up on a diamond. The ladder was tuned with the balance bot (see
`docs/BALANCE.md`) so a competent player's clear rate falls steadily with the
shelf instead of in cliffs.

From shelf 4, every third shelf (4, 7, 10 ...) has a **twist**, announced as
you arrive and never the same one twice running:

| Twist | Effect |
| --- | --- |
| INK SPILL | three cells are already holes when the shelf opens |
| DAMP | the fire creeps one turn slower but the meter is two shorter |
| BURIED | the pass is one letter longer and lies entirely in the bottom three rows |

A Classic run starts with three **bookmarks**, shown as small books on the
top screen. A failed shelf costs one and you retry the shelf; with none left
the run is over. Restarting a shelf from the pause menu also costs one (it is
refused on your last), and clearing a Lockdown shelf earns one back, up to
three. Daily Pass has no bookmarks: one attempt.

## Controls

| Input | Action |
| --- | --- |
| Stylus drag | chain letters (drag back onto the previous gem to undo one) |
| Tap the last gem again | submit a valid word (it wears a gold ring) |
| Tap an earlier gem | cut the chain back to it |
| Tap a gem away from the chain | start a new chain there |
| A / SUBMIT button | submit word (with the d-pad cursor shown: chain the gem under it) |
| B | step the chain back one gem; hold 20 frames to clear it |
| CLEAR button / Y | clear chain |
| D-pad | move the hex cursor (see below) |
| Hold L or R | peek mode: read earned clues; touch a gem to arm it, lift to peel it, slide away to cancel |
| SELECT | word hint (two a shelf); latches clear on a found word; hold L/R + SELECT to navigate visible clues free of charge |
| X / PEEK button | latch peek on for one peel (press again to cancel); with the cursor shown, A then peels the gem under it |
| Tap the password tracker / FOUND row | open the goal page without spending a turn; BACK returns to pause |
| START / the II button on the panel | pause menu: RESUME, RESTART SHELF (costs a bookmark), HOW TO PLAY and QUIT TO TITLE. Up and down move the highlight, A or a tap on the lit row picks it (a tap on another row lights it first); RESTART and QUIT ask for a second pick within 90 frames. START or B resumes |
| LEFT / RIGHT or L / R (title) | flip the tip cards on the top screen |
| Y (title) | options |
| X (title) | THE LEDGER |
| B (title) / the GUIDE button | HOW TO PLAY, the in-game guide (see *Guide* below) |
| SELECT (title) | Daily Pass |

### Guide

HOW TO PLAY is eight pages of the rules you need, on the device. Open it with
the **? GUIDE** button in the title's top corner (or **B** on the title), with the
HOW TO PLAY row of the pause menu, or by tapping the password tracker in play.
It opens with **THE GOAL**; opening it during play pauses the shelf. Until the first
guided shelf has actually been cleared the GUIDE button pulses and the title's tip card says
NEW HERE? TAP GUIDE; the guided first shelf is the short form of the same
lesson, the guide is the long one.

| Page | What it teaches |
| --- | --- |
| 1 THE GOAL | the hidden password, words earning clues, neighbouring letters, peeling in any order, slots filling automatically, all letters found to win |
| 2 THE BOARD | dragging a chain, the gold ring, tapping the last gem (or SUBMIT or A), undo and cut back, the clue at the word's endpoint, with INK worth +70 |
| 3 PEEKING | the shoulder buttons, X and PEEK, arm and lift, word clues and hole numbers, found diamonds still counting, covered centres and scorch warnings |
| 4 FIRE | the heat each word adds, what a peel adds, how a flame falls, chimneys and firebreaks, the three ways to lose a shelf |
| 5 SCORING | gem values, the length multiplier ladder, the flat +200 at seven letters, flames, diamonds, repeats, the combo, with Qu+I+Z worked out |
| 6 SHELVES | bookmarks, the three twists, Lockdown and its tiers, overtime |
| 7 MODES | Classic, the Daily Pass (one scored try, then practice, the modifiers, the streak), THE LEDGER |
| 8 CONTROLS | touch, d-pad, buttons, and the options that matter |

The touch screen holds the words (key terms in the accent colour, numbers in
gold, warnings in amber), typed in line by line over about a second (any key
or tap finishes them at once) with a big NEXT and PREV button in the bottom
corners (they pulse until the first time you use one), eight page dots (the
active one breathes and rings when you arrive; tap one to jump), a BACK box
and a page counter. The two corners at the top swap with HAND: BACK takes the
stylus side. The top screen is a looping story per page, a little over four
seconds long, drawn with the board's own gems, holes, flames, diamonds and
heat bar and with a drawn stylus that does what the page teaches, with a ripple
where it presses: gems drop in with the board's own fall and squash, a stylus
drags I, N, K and the rope grows behind it with a spark, then taps the gold ring
and the gems shatter; Qu, I and Z each float up their value, the sum meets the
multiplier and the total counts up; the stylus reads the numbers of a peeled
patch (worked out from two hidden letters) while L is held; the pass slots fill
for three themes; heat fills a meter, a flame slides down a column a tile at a
time with new gems dropping in behind it, and a diamond stops it; a bookmark is
lost and won back, a twist banner slides in, the Lockdown tiers take the
highlight in turn; the stylus taps the title's buttons and the Daily's
calendar tile changes its modifier; the DS has each control pressed in turn.
Changing page dips the brightness for a few frames and sparks from the new dot.
LEFT and RIGHT, L and R, A, the buttons and the dots all flip pages (they wrap;
A on the last page closes), and B, START or BACK returns to the title or the
pause menu. Every number on a page is printed from
the same tables the rules run on (the multiplier ladder, the heat table, the
bonus and shelf constants, the pass length ladder), and `make check` fails if a
page drifts from them or a line outruns its width.

### Playing with buttons only

The whole game plays without the stylus. Press the d-pad and a cursor appears
on the board (a white and accent rim with a notch above it); up and down move
it a row, left and right a column, and it steps half a gem when the column
changes parity. **A** chains the gem under the cursor (it must touch the tail:
a flash of red says it does not), and **A** on the tail of a chain of three or
more submits it. **B** takes the last gem back, hold it for 20 frames to clear
the lot, **Y** clears at once. **X** latches peek, and **A** on the cursor then
peels that gem straight away; under a flame the rim turns amber. Touch the
screen and the cursor goes away and the stylus takes over again.

![wordPass](screenshot.png) ![fire](screenshot-fire.png) ![results](screenshot-results.png)

## Interface

The visible letter gems are faceted and glossy, colour
coded by letter group (vowels ruby, common consonants sapphire, rare letters
amber). The frame and password plaque are gold. PEEK dims uncharted gems
and displays earned word clues on filled plates with a compact letter and
number badge. Empty hole numbers are larger and colour coded (0 grey,
1 accent, 2 gold, 3 amber, 4 and up white). The latest clue's neighbours are
outlined, and the panel identifies the nearby count. Gems directly under
a flame pulse red with a blinking `!`:
peeling one scorches the back layer (the panel says RED: SCORCH). The armed
gem gets a double rim and a PEEL label; its rim stays red when peeling would scorch.

Everything that happens gets juice: scored gems shatter into shards and the
score floats up from the chain, a found pass letter cracks open in a ring of
stars and pops into the plaque on the top screen, burning gems pulse with
flame tongues and shed sparks, callouts pop in at double size, shelves fade
in, and a failed run flashes and shakes the screen. The gold frames carry a
travelling shimmer and the submit gem breathes while a valid word is chained.
Shelves and the title open with an iris (a hardware window growing from the centre of both screens, nine frames, no CPU cost);
a word's gems each send a chip flying to the score on the panel, which glows when they land, and a found pass letter
sends two to its matching slot in the pass tracker; clearing a shelf rains confetti in the theme's colours (more for a perfect pass); the results
and fail cards slide up on a small spring; the chain rope is five pixels thick, brightens toward the tail and carries a
spark along its length; peek tints the board frame with the accent, and a flame on row 5 or lower makes the frame pulse
red on a 2.5 Hz triangle (never faster than 3 Hz), deeper the lower it gets; the title's logo gems twinkle in turn and the
board dots alternate between the accent and the theme's own tint.
The title is a gold-ruled band of logo gems over a slow rain of falling gems in
the theme's colours; the pause menu is a card with the highlighted row boxed (its four rows are
RESUME, RESTART SHELF, HOW TO PLAY and QUIT TO TITLE).
The title screen's top half turns three illustrated tip cards every seven
seconds (LEFT and RIGHT, or L and R, flip them; the dots show which), the
first Classic shelf is guided (see below), and a nudge appears if you haven't
peeked after three words once you know the ropes, rejected words shake red, the chain rope turns the shelf accent once the word is valid, and a red
glow creeps up from the floor as fire gets low. Columns fall under gravity and
squash when they land, each shelf has its own
accent colour, and clearing a shelf slides up a results card: the pass lights
up diamond by diamond, then the score on the panel counts up to its new value
while the shelf, speed and perfect/clean pass bonuses fill in with it (a tap
skips to the end), and the card shows your best word, words spelled (and how
many were unique), peels used and turns, with a blinking NEW BEST when the run
beat a record. A failed shelf gets the same card in red: why it failed, the
pass revealed letter by letter (the ones you found stay lit), the same stats,
what the retry costs, and how many bookmarks are left. Finding a pass letter
pops its reward over the gem, a word through a diamond calls out PASS LINK,
a repeat says AGAIN, and the top screen keeps a fading ledger of the last
five words.

Fire reads without colour: a burning gem carries a light plate under a dark
letter and a bright bar across its top, in every theme, so it stands out from
a plain gem however the palette is tuned (the Clear theme is built for it).

The first Classic shelf is guided until you have found the entire password: sticky
prompts on the top screen ask you to drag a word, read its clue in PEEK, interpret
the first peel and keep finding letters until all slots are filled. A
callout takes the line for its moment and the prompt comes back. A prompt slides
in from the right and settles. Each prompt also points at what to do on the
board itself: after three idle seconds a ghost stylus traces a real word on your
actual board, once; a valid chain gets a breathing ring and a bobbing stylus on
its tail gem; the PEEK button gets a ring until you start peeking; an armed gem
gets a stylus that lifts off it. A cue is gone the moment you act on it and
never shows while the stylus is down. Finding one letter or waiting out a message
does not finish the lesson. A failed or restarted first shelf begins it again on
the new board; only clearing that Classic shelf marks it complete (the card
remembers). Hints name the shoulder under your idle hand: HOLD L when you play
right-handed, HOLD R when left-handed.

The panel keeps the books for you. Under the score the pass is a row of
small slots that fill with diamonds as you find its letters, then FOUND x/y and
TURN. Tap the tracker or FOUND row for goal help. In PEEK, CLUE and NEARBY explain
the inspected number; the latest word endpoint is selected until you arm a gem
or use the d-pad cursor. A chained word shows what it is worth and its length multiplier (X2 to
X4), and the HEAT line previews what the word will add to the meter, Lockdown
pulse and overtime included (NO HEAT for a free word). Past the turn budget
the label reads OVERTIME. While a flame burns, a row of pips counts the turns
to the next fire step and the label blinks NEXT on the last one (the FIRE
label on the top screen blinks with it). The buttons sink when you press
them, and a rejected word flashes its chain red. The big callout that pops
over the middle of the board (GOOD!, PASS LINK!, NOT A WORD, PASS LETTER!,
SCORCHED) stays out of the way while you are peeking. The top screen names
the mode under the logo (CLASSIC, LOCKDOWN II, DAILY EMBER, PRACTICE) with
the shelf's twist beside it for the first two seconds, and shows what the
chained word is worth under the big letters.

## Music

No samples: the soundtrack is sequenced live on the DS PSG channels so stems
can be mixed by game state. It is **ten songs**, distilled from the songs of
the author's other game (bore-gba): `tools/music/analyze_xm.py` read the 24
songs of that game's jukebox, found each one's tempo, key and mode, lead motif,
bass riff and drum groove, and grouped them into ten families; each family
became one wordPass song built from its real material. `docs/MUSIC.md` is the
listening guide, the credits and the evidence.

- **The menu song** plays on the title, options, ledger, guide, language chooser
  and first-boot chooser (the guide opened from the pause menu keeps the shelf's song in the quiet pause mix): *Morning Music Box*, a slow (90 BPM), warm C
  mixolydian ditty built on Nursery Time's music-box tune: about five bell
  notes a bar, a soft pulse arpeggio, a quiet pad, one very soft hat and
  nothing else, at 70 percent of a game song's level so it sits behind the
  screens.
- **Classic** shelves rotate through five songs by shelf (`(shelf - 1) % 5`:
  Sunny Chips, Patio House, Meadow House, Stage Lights, Purdie Walk).
  **Lockdown** plays a dark song by tier (Desert Fire, Acid Alarm, Night Train,
  tiers 0 to 3), a Classic shelf on **FIRE: FAST** borrows the dark songs, and
  the **Daily Pass** has its own, Two Step Daily. Resetting a shelf keeps its song.
- Every song is the form **A A B A**: a four-bar **hook** twice, a four-bar
  answer phrase over a different chord walk, then the hook again, sixteen bars,
  with bar 4 never a copy of bar 1. Each has its own key and mode, tempo (5 to
  12 frames to a sixteenth step, 180 to 75 BPM), instruments (duty, vibrato,
  envelope per voice), bass riff, chord walk and three drum levels.
- **Pulse** arpeggio always on, plucked and ping-ponging between the speakers.
  **Bass** plays the song's riff while you keep spelling and fades after three
  quiet bars. **Pad** sits an octave under the lead and swells one chord tone
  per pass letter found.
- **Drums** layer up by word length and decay back, in the song's own groove.
  Level 1 is a closed hat; level 2 adds kick and snare (and a ghost kick before
  bars two and four); level 3 runs the full groove with accented hats, an open
  hat at the top of every loop and a snare fill into the last beat of the
  fourth bar.
- **Alarm**: a pulsed two-tone blip that comes faster and louder the lower the
  fire has burned. While a flame is on row 3 or lower the whole tune speeds up by
  one frame a step, and on row 5 or lower by two (never faster than 5 frames);
  it relaxes one bar after the shelf is fire-free.
- **Word chimes** climb the chord of the current song's scale with the length of
  the word: one note for three letters, two for four, three for five or six, four
  for seven (the last held with vibrato) and a six-note run for eight and up,
  which also lifts the pad for a moment. A word worth 500 or more rings louder,
  and a word that went through a flame hisses like steam.
- **Peek** ducks everything but the chimes and the alarm to a fifth and thins
  the pulse to a slow heartbeat an octave down; each reveal plays the next note
  of the current song's hook, so peeling a path plays the tune.
- **Pausing** pulls the music down to a quarter (the alarm to half) and drops
  the pulse an octave; resuming brings it back with a short swell.
- **Finishing a pass** lands a fanfare on the next beat (a rising chord run on
  the chime, the pad snapping up, the bass on the tonic, a snare fill), then
  the hook loops an octave up, bright and without drums, for as long as the
  results card is open.
- **Failing** has three endings. Library lost slides the alarm down over a
  crackle; a scorched pass cracks and stabs, then slides; running out of words
  lets the hook sigh down four notes with no alarm. All three settle into a
  quiet bed (one low pad note and a slow bass toll) that never restarts the
  tune.
- **A new shelf** fades the old song out over a quarter second and comes in on
  the new one with one bar of bass and pulse alone, so starting a shelf from the
  title is an audible change.
- Eight voices (six pulse waves and two noise channels), each with its own
  instrument. **Stereo**: hook, bass and pulse in the middle, the pad a little
  right, the drums a little left, the chimes right, the hiss and noise effects
  far right, and the alarm far left.
- **Sound effects** run on their own small sequencer with priorities, so a
  small sound never cuts a bigger one: a rising pentatonic tap for each gem you
  chain (it climbs with the chain length and tops out at ten gems; the
  five notes come from the playing song's own scale), a short step back when you drop one, a
  buzzing pair of notes for a refused word, a rush of air for a peel that finds
  nothing, a falling hiss and a sliding chime for a scorch, a rising flare when
  a flame is lit, a low crackle when the fire creeps, and a soft blip on every
  menu move.
- **MUSIC: OFF** mutes everything, sound effects included. Every value written
  to the sound hardware is change-guarded (no redundant writes), and noise and
  effect lengths are frame counted.
- **The songs are data.** `source/songs.c` is generated (`make songs`) from the
  analysis JSON in `tools/music/analysis/` and the readable per-song definitions
  in `tools/music/songs_src.py` by `tools/music/build_songs.py`; `music.c` plays
  whichever `Song` is current. `make music-render` (`tools/music/render.py`)
  writes a WAV and a MIDI file of every song to `docs/music/`, a software model
  of the PSG, so the music can be heard without a DS.

## Performance

**Input latency.** The loop waits (`gfxLateSample`) until the work it did over the last eight frames, plus a margin, just
fits before vblank, reads the pad, draws and flips, so the picture shows input that is 5 to 7 ms old instead of a frame
old (never before scanline 94, since libnds' ARM7 polls the stylus at line 80); a draw that ends inside vblank flips at
once. The top screen draws any 48-row slice whose content changed (a per-slice signature of the chain word, score,
plaque, message and ledger) in the same vblank, at most two slices a frame plus the 15 Hz rotation, and only slices the
beam cannot reach before they finish; a results or fail card remembers one tap made after its tenth frame and applies it
when it opens (24 and 36 frames). `tools/emu/latency.py` measures all of it; `docs/PERFORMANCE.md` has the numbers.

Both screens are software rendered straight into VRAM, with no RAM back
buffer and no per-frame copy. The touch screen uses banks A and B as a full
16-bit bitmap pair and the main background flips between them at vblank. The
top screen HUD has no back buffer, so it is drawn into bank C inside vblank,
one 48-row slice per frame: every primitive honours a vertical clip band, so
each region refreshes at 15 Hz without ever tearing or flickering, and a
change of layout (title/options to in-game or back) redraws all four slices
over two frames. Every state, including the results-card slide-in, the fail
shake and a pause pressed mid-cascade, runs at 60 fps: the title and options
screens skip the board entirely, and pause, results and fail screens render
the live board and let the 2D engine halve its brightness (a brightness-
decrease colour effect on the bitmap layer, windowed to the board strip with
the card cut out), so no CPU time goes into dimming or snapshotting. The hot
blitters (fills, gem blits, glyphs,
outlines, particles, backdrop, board, panel) live in ITCM and the gem sprite
cache, particles and popups in DTCM; every letter is pre-composited onto its
gem (and onto a diamond) once per theme, so a resting gem is twenty 48-byte
row moves, the backdrop is skipped under gems that are fully redrawn, glyphs
and gems are written directly after a single bounds test, and fills and blits
use word-aligned 32-bit stores (the left-hand layout starts the grid on an
even x for the same reason). The floor glow is painted into the backdrop and
only added over the three gems that reach into it, the note table is built
from one octave of integers (no libm), and the HUD counters use a local itoa
with the integer-only `siprintf` for the rest. Build
with `-DWP_PROFILE` to expose per-stage timings in `dbgT[]`.

## Building

Requires [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the
`nds-dev` group installed.

```bash
make
```

Produces `wordPass.nds`. Run it in melonDS or DeSmuME, or on hardware with a
flashcart.

Run `make clean` before switching ROM flavors or changing
`WP_EXPERIMENTAL_LOCKDOWN_RAMP` so every object uses the selected build flags.

Without a local toolchain, the devkitPro Docker image works:

```bash
docker run --rm -v "$PWD":/work -w /work devkitpro/devkitarm:20240511 make
```

The release ROM and CI use the `20240511` image (libnds 1.8). Current
devkitPro (libnds 2 with calico) builds the same source without changes, but
ROMs built with it do not boot in DeSmuME; use melonDS or real hardware.

### Word library

`data/pools.bin` (format `WPP1`, about 122 KB) holds the pass words: a theme count, then
per theme a name and six counts for lengths 4..9, then the words of each
length back to back. `tools/gen_pools.py` builds it from hand-written lists
and WordNet-derived lists in `tools/words/pools`, filters every word against
the dictionary and a blocklist, and orders each pool from familiar to
obscure. `make pools` rebuilds it, and `tools/words/SOURCES.md` lists the
sources and licences (WordNet, FrequencyWords, ENABLE and the profanity
lists behind the blocklist).

### Languages (data)

`data/lang/<code>/` holds a dictionary (`dict.bin`, 147k to 220k words), a themed pass-word library
(`pools.bin`, the same 40 themes translated) and a tile table (`letters.bin`, weights, values, the Qu flag)
for Spanish, French, German, Italian, Portuguese, Dutch, Swedish, Polish, Danish and Finnish, 15 MB in
all, built from open Hunspell dictionaries, wordnets and subtitle frequencies by `tools/lang`. Words are
normalised to A-Z (diacritics stripped, sharp s to ss). The Makefile copies them into `nitrofiles/lang`,
which becomes the ROM's filesystem (the copy is not committed; `make clean` removes it), and the game reads
them from there (see *Languages* above). `docs/LANGUAGES-DATA.md` has the pipeline, the limits and the exact file formats;
`make check` verifies them. Every theme of every language has at least 25 words, 8 at each of 4, 5 and 6 letters
and 5 at 7 letters (LEXICON 100), every language at least 13,000 pass words, and the Finnish dictionary is the
forms the Voikko morphology accepts.

### Dictionary

`data/dict.bin` holds 183,000 words of 3 to 20 letters: the public-domain ENABLE
list, plus about 11,000 additions (WordNet lemmas that are not names, inflected
forms of them that a second list confirms, British spellings and modern words).
It is in the `WPD3` format: a 4-byte magic, eighteen `u32` counts for lengths
3..20, then one sorted group of fixed-width records per length. Letters are
packed 5 bits each, big-endian and left aligned, so `memcmp()` order is
alphabetical; the record width follows the length (4 bytes for 3-6 letters,
growing to 13 for 19-20, 1.2 MB in all) and bit 0 of the last byte is the
**tier**: 0 common, 1 rare. The device binary-searches the group for the word's
length (one 32-bit compare per step for 3-6 letter words) and returns the
tier, which drives the RARE WORD callout and the Library option. A chain can
be 20 gems long; the chain preview drops from 3x to 2x letters past 13.

`data/variants.bin` (`WPV1`, 16 KB) lists the words spelled one way only, in
the same layout, with bit 0 telling American (0) from British (1). A word it
does not list is accepted under every Spelling setting. It is derived from the
US and GB Hunspell dictionaries plus a few spelling rules (`tools/derive_variants.py`),
and `make variants` rebuilds it. Rebuild the dictionary from any word lists
(comma separated, one word per line), plus an optional list of the words to
mark common:

```bash
make dict          # the shipped dictionary: WORDS defaults to tools/enable1.txt,tools/words/extra.txt,tools/words/more_open.txt
make dict WORDS=tools/enable1.txt,tools/words/extra.txt,tools/words/more_open.txt COMMON=tools/common_words.txt   # the same, spelled out
```

Giving `WORDS` fewer lists (ENABLE alone, say) builds a smaller dictionary than the shipped one (about 173,000 words
instead of 183,000), without the British spellings, modern words and mild curses of `extra.txt` or the WordNet
additions of `more_open.txt`.

`make dict` runs `gen_dict.py --verify` afterwards, which re-reads the binary
with a Python port of the device lookup and checks every input word (with its
tier) and 20 random non-words per length. `tools/common_words.txt` is the
ENABLE words that appear in the top 30,000 of the
[FrequencyWords](https://github.com/hermitdave/FrequencyWords) 2018 English
list (hermitdave, CC-BY-SA 4.0) or in
[google-10000-english](https://github.com/first20hours/google-10000-english)
(first20hours).

## Layout

```
source/main.c      state machine, input
source/board.c     hex grid, chaining, scoring, gravity, fire, peeling
source/dict.c      packed dictionary lookup
source/pools.c     the pass-word library (WPP1)
source/lang.c      the active language's letter tables (weights, values, vowels, Qu, rare letters)
source/langload.c  reads a language from the ROM filesystem (NitroFS, with a fast raw card path), LOADING
source/gfx.c       software renderer for both screens
source/ui.c        interface text: formatter, per-language lookup and fitting
source/ui_strings.c/.h  every interface string in eleven languages (generated: python3 tools/lang/gen_ui.py)
source/music.c     PSG sequencer and adaptive stems
source/songs.c     the ten songs as tables (generated: make songs); source/songs.h the Song struct
source/font.c      5x7 bitmap font
source/guide.c     the eight HOW TO PLAY pages, built from the rules' own tables
source/settings.c  options, records, stats, checksummed FAT save, Daily clock and streak
source/debug.c     fixed-layout state mirror and poke channel for the test harness
data/              English dictionary, pass-word library and spelling variants (dict.bin, pools.bin, variants.bin);
                   data/lang/<code>/ the ten other languages; NOTICE files give the licences of this derived data
tools/gen_dict.py  WPD3 dictionary builder and --verify round trip (also the spelling variants)
tools/gen_pools.py builds data/pools.bin from tools/words/pools
tools/derive_extra.py, derive_variants.py, unmunch.py   derive the extra word lists and spelling variants
tools/common_words.txt  the common tier (top of the FrequencyWords list, CC BY-SA 4.0, filtered to ENABLE words)
tools/enable1.txt  the ENABLE word list the dictionary starts from
tools/words/       word sources, blocklists and SOURCES.md (what each list is and its licence)
tools/lang/        ten-language data pipeline (Hunspell expander, word, letter and pool builders, fetch.sh,
                   ui_strings.tsv and gen_ui.py)
tools/music/       XM analysis, song building, the PSG model and MIDI export (docs/MUSIC.md, docs/music/)
tools/check/       native rule tests: make check (gcc, no toolchain)
tools/emu/         headless DeSmuME harness, smoke.py and test_rules.py (see TESTING.md)
tools/emu/screens.py   regenerates every picture of the written guide and the README (make guide)
tools/check_guide.py   checks docs/GUIDE.md against the source and the data files
docs/GUIDE.md      the complete written guide; docs/img/ its pictures
docs/THIRD-PARTY.md, NOTICE, LICENSES/   every third-party input, its licence and the notices that must travel with the data
```

## License

The code is MIT (`LICENSE`): `source/`, the scripts in `tools/`, the build files and the text of `docs/`.

**The files in `data/` (and the copies in `wordPass.nds`) are not MIT-only.** They are word lists compiled
from third-party sources and each carries the licences of its sources, among them Princeton WordNet (the
WordNet licence, text in `LICENSES/WordNet-3.0.txt`), the public-domain ENABLE list, hermitdave/FrequencyWords
(CC BY-SA 4.0), Hunspell dictionaries (GPL, LGPL, MPL and others), wordnets (CC BY, CC BY-SA), the Voikko
morphology and FreeDict dictionaries (GPL-2.0 or later) and bad-word lists (CC BY 4.0, MIT). `NOTICE`,
`data/NOTICE`, `data/lang/NOTICE` and `docs/THIRD-PARTY.md` list every input, what was derived from it, the
notices required and the licensing questions that are still open. `tools/words/SOURCES.md` has the details.

English data: ENABLE (public domain); Princeton WordNet 3.1 and dwyl/english-words (Unlicense) for
`more_open.txt` and the `wn_*.txt` pools; wooorm/dictionaries en and en-GB (SCOWL) for the spelling variants;
the common-word tier from hermitdave/FrequencyWords (CC BY-SA 4.0, filtered and truncated) and
first20hours/google-10000-english; blocklists from LDNOOBW (CC BY 4.0), google-profanity-words and
zacanger/profane-words (MIT). The music is derived from the author's other game, bore-gba; see `docs/MUSIC.md`
and `docs/THIRD-PARTY.md` for what is and is not stated about those songs.

Language data credits (details and licences in `tools/words/SOURCES.md`): Hunspell dictionaries from
wooorm/dictionaries (Spanish, French, German, Italian, Portuguese, Dutch, Swedish, Polish, Danish);
OpenSubtitles frequencies by hermitdave/FrequencyWords (CC BY-SA 4.0); the Open Multilingual Wordnet
(MCR, WOLF, MultiWordNet, OpenWN-PT, Open Dutch WordNet, SALDO, plWordNet, DanNet, the Norwegian
wordnet, FinnWordNet) and Princeton WordNet 3.0; the Wiktionary-derived wordnets of omwn/omw-data (CC BY-SA) and
the FreeDict dictionaries (GPL-2+) for extra senses; Open German WordNet (OdeNet, CC BY-SA 4.0) with the
Collaborative Interlingual Index; the Voikko Finnish morphology (corevoikko/voikko-fi, GPL-2+) and the Universal
Dependencies Finnish treebanks (CC BY-SA 4.0, FTB CC BY 4.0) for the Finnish dictionary; LDNOOBW bad-word lists
(CC BY 4.0).

### 16-language CJK integration candidate (opt-in)

Build with `make WP_CJK_MAIN=1 CYR_EXTERNAL_DIR=sourced-preview CJK_ASSETS_DIR=cjk-packs` after `python3 experiments/cjk/gen_assets.py --pack-dir cjk-packs`. The right-hand language-picker column launches Simplified Chinese, Traditional Chinese and Japanese through the shared title, with persistent language preference and the original 13 languages retained. Each CJK locale loads its own checked NitroFS resource on entry and releases it on exit. The selected CJK board has native-script controls, hints, clues, password reveals and pronunciation. CJK Classic now has turn-based heat, spreading flames, loss/retry, difficulty and score-carrying shelf progression. Training disables fire and does not affect records. Each CJK language now has independent Classic records and one ranked deterministic Daily attempt per valid date when FAT is available. Replay and no-card sessions are practice. Checked alternating save files preserve the previous valid record if the newest write is interrupted. Latin-style gravity and full shared-shell localization remain outstanding. Standalone preview remains available. The 64 KiB static reserve gate is unchanged; Thumb size optimization applies only to selected control modules in this build.

The CJK expansion now includes 756 curated vocabulary entries, contextual four-step training, numbered selection paths, indexed hint search and epoch-cached CJK rendering. Previously released Daily dates use their original 132-entry word list per locale; earlier records are unchanged. The vocabulary is a starter collection, not a comprehensive dictionary.

### Opt-in 20-language integration candidate

Adds Korean (Hangul syllables), Hindi (Devanagari orthographic clusters shaped via RAQM/HarfBuzz), Indonesian and Turkish (native Latin letters including Turkish dotless ı and dotted i). Generate packs with `python3 experiments/cjk/gen_extended.py --out twenty-packs` using Noto Sans CJK, Noto Sans Devanagari and Noto Sans with RAQM-enabled Pillow; build `make WP_20_MAIN=1 CYR_EXTERNAL_DIR=sourced-preview CJK_ASSETS_DIR=twenty-packs`. The seven script/extended locales share the Classic fire/heat, training, hints, recovery, score and Daily systems. Earlier IDs and checked save filenames remain intact. New words are curated starter vocabulary restricted to two through six playable units, not comprehensive dictionaries; full native-shell localization and native editorial review remain outstanding. The existing 16-language build remains a separate verified release. Font files are not shipped, only raster assets and notices.

The release audit now checks every packed WPD3 dictionary entry, every themed password, original WPD4/WPP2/WPL2 validation, and native tile/label glyph coverage for all 20 languages. A concrete audit of the 16-language ROM found four legitimate Italian words containing Q without U that cannot be spelled using the Qu-only tile. The staged WPD3 filter removes only unreachable game entries, retains all other bytes and tiers, refuses to delete a password, and leaves the original dictionaries intact. Word-list generators now enforce every Q's following U rather than merely searching for any QU in the word.

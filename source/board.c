// Board logic: hex-column grid, chaining, words, gravity, fire, peeling.
#include "game.h"
#include "prefix_cache.h"
#include <stdlib.h>
#include <string.h>

// Pass pools live in data/pools.bin (pools.c): 40 themes and about 18,000 words. Shelf n draws from
// theme (n - 1) % 40, the first eight being the original bookish shelves. Each pool runs from
// familiar to obscure, and the window of it a shelf may draw from widens as the shelves climb.
static const short TWIST_IDS[4] = { -1, UI_W_INK, UI_W_DAMP, UI_W_BURIED };

const char *boardPassTheme(const Game *g) { return poolName(g->passTheme); }
const char *boardTwistName(int twist) { return (twist > 0 && twist < 4) ? ui(TWIST_IDS[twist]) : ""; }

const char *boardFailName(int fail) { return ui(fail == FAIL_FIRE ? UI_F_LOST : fail == FAIL_SCORCH ? UI_F_DESTROYED : UI_F_OUTWORDS); }
const char *boardFailWhy(int fail)
{
    return ui(fail == FAIL_FIRE ? UI_F_WHY_FIRE : fail == FAIL_SCORCH ? UI_F_WHY_SCORCH : UI_F_WHY_WORDS);
}
const char *boardLockdownName(int tier)
{
    return ui(UI_LD1 + ((tier >= 0 && tier < 4) ? tier : 0));
}

// ---- board RNG: xorshift32, seeded per shelf (from the Daily date or libc rand()). Every
// board decision draws from it and nothing cosmetic does, so a Daily board, its refills and
// its fire are identical for everyone whatever the frame timing of sparks and shakes.
static u32 brng = 0x9E3779B9u;

u32 boardRand(void)
{
    u32 x = brng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    brng = x;
    return x;
}

void boardSeed(u32 seed) { brng = seed ? seed : 0x9E3779B9u; }

// ---- letter bag: a cycle of letters drawn without replacement, so a shelf's letter mix tracks the weights
// instead of drifting. The four rare letters of the language (English: J, Q, X, Z) share two slots per cycle
// in rotation (rareRot picks the pair), so a bag never holds more than two rare letters. The weights, values,
// vowels, Qu flag and rare letters are the active language's (lang.c); English is the Bookworm-style table
// (weights sum 102, so its bag is 100 letters; the other languages' are 98 to 100).
#define BAG_N 100
static u8 bag[BAG_N];
static int bagN = BAG_N;
static int bagPos = BAG_N;
static int rareRot;

static int rareIndex(int l)
{
    for (int k = 0; k < 4; k++) if (langRare(k) == l) return k;
    return -1;
}

static void refillBag(void)
{
    int n = 0;
    for (int l = 0; l < 26; l++) {
        int w = langWeight(l), k = rareIndex(l);
        if (k >= 0) w = (k == (rareRot & 3) || k == ((rareRot + 1) & 3)) ? 1 : 0;
        for (int i = 0; i < w && n < BAG_N; i++) bag[n++] = (u8)l;
    }
    bagN = n;
    rareRot = (rareRot + 2) & 3;
    for (int i = bagN - 1; i > 0; i--) {       // Fisher-Yates
        int j = (int)(boardRand() % (u32)(i + 1));
        u8 t = bag[i]; bag[i] = bag[j]; bag[j] = t;
    }
    bagPos = 0;
}

static int randomLetter(void)
{
    if (bagPos >= bagN) refillBag();
    return bag[bagPos++];
}

void boardBagReset(void) { bagN = BAG_N; bagPos = BAG_N; }
void boardBagRotation(int r) { rareRot = r & 3; }
int  boardRandomLetter(void) { return randomLetter(); }

int boardNeighbors(int c, int r, int outC[6], int outR[6])
{
    // odd columns are shifted down
    static const s8 evenD[6][2] = {{0,-1},{0,1},{-1,-1},{-1,0},{1,-1},{1,0}};
    static const s8 oddD[6][2]  = {{0,-1},{0,1},{-1,0},{-1,1},{1,0},{1,1}};
    const s8 (*d)[2] = (c & 1) ? oddD : evenD;
    int n = 0;
    for (int i = 0; i < 6; i++) {
        int nc = c + d[i][0], nr = r + d[i][1];
        if (nc < 0 || nc >= COLS || nr < 0 || nr >= ROWS) continue;
        outC[n] = nc; outR[n] = nr; n++;
    }
    return n;
}

static bool adjacent(int c1, int r1, int c2, int r2)
{
    int nc[6], nr[6];
    int n = boardNeighbors(c1, r1, nc, nr);
    for (int i = 0; i < n; i++) if (nc[i] == c2 && nr[i] == r2) return true;
    return false;
}

bool boardIsChainable(const Game *g, int c, int r)
{
    int s = g->cell[c][r].state;
    return s == CELL_TILE || s == CELL_BURN || s == CELL_SECRET;
}

int boardBackNumber(const Game *g, int c, int r)
{
    int nc[6], nr[6], n = boardNeighbors(c, r, nc, nr), k = 0;
    for (int i = 0; i < n; i++) if (g->back[nc[i]][nr[i]]) k++;
    return k;
}

// Read only evidence the player can inspect: word clues surveyed by a
// successful chain, or the number displayed on an opened hole. A diamond
// already revealed counts toward the clue but is no longer a covered choice.
// A flame or empty front cell still covers an unknown back location. This
// helper never consults the unrevealed back map and never changes the board.
int boardClueInference(const Game *g, int c, int r, int *remaining, int *covered)
{
    if (remaining) *remaining = 0;
    if (covered) *covered = 0;
    if (c < 0 || c >= COLS || r < 0 || r >= ROWS) return CLUE_NO_DATA;
    int total = -1;
    if (g->cell[c][r].state == CELL_HOLE) total = boardBackNumber(g, c, r);
    else if (g->wordClue[c][r]) total = g->wordClue[c][r] - 1;
    if (total < 0 || total > 6) return CLUE_NO_DATA;

    int nc[6], nr[6], n = boardNeighbors(c, r, nc, nr);
    int known = 0, unknown = 0;
    for (int i = 0; i < n; i++) {
        int state = g->cell[nc[i]][nr[i]].state;
        if (state == CELL_SECRET) known++;
        else if (state != CELL_HOLE) unknown++;
    }
    int left = total - known;
    if (remaining) *remaining = left;
    if (covered) *covered = unknown;
    // A contradictory/fully-explored clue cannot promise a safe peel or pass.
    if (left < 0 || left > unknown || unknown == 0) return CLUE_UNDECIDED;
    if (left == 0) return CLUE_SAFE;
    if (left == unknown) return CLUE_PASS;
    return CLUE_UNDECIDED;
}

// Explicit PEEK navigation: scan at most one board from the next location,
// wrapping exactly once. Prefer clues that force a decision (all/no nearby
// hidden pass cells), otherwise visit the first unresolved numbered clue.
// All input is on-screen information. A clue with no non-burning plain gem
// to inspect is not actionable, so never suggest a destructive scorch peel.
// This runs only for a SELECT press with a held shoulder, not per frame.
int boardNextUsefulClue(const Game *g, int afterC, int afterR, int *outC, int *outR)
{
    if (outC) *outC = -1;
    if (outR) *outR = -1;
    bool havePrevious = afterC >= 0 && afterC < COLS && afterR >= 0 && afterR < ROWS;
    int start = havePrevious ? afterC * ROWS + afterR : COLS * ROWS - 1;
    int fallback = -1, current = -1, currentKind = CLUE_NO_DATA;
    for (int step = 1; step <= COLS * ROWS; step++) {
        int idx = (start + step) % (COLS * ROWS), c = idx / ROWS, r = idx % ROWS;
        int left = 0, covered = 0;
        int inference = boardClueInference(g, c, r, &left, &covered);
        if (inference == CLUE_NO_DATA || covered == 0 || left < 0 || left > covered)
            continue;
        int nc[6], nr[6], n = boardNeighbors(c, r, nc, nr);
        bool canInspect = false;
        for (int i = 0; i < n; i++) {
            int cc = nc[i], rr = nr[i];
            if (g->cell[cc][rr].state == CELL_TILE &&
                (rr == 0 || g->cell[cc][rr - 1].state != CELL_BURN)) {
                canInspect = true;
                break;
            }
        }
        if (!canInspect) continue;
        // Visit the current clue last, and only if nothing else qualifies.
        // Otherwise a single forced clue would trap repeated SELECT presses
        // even when other informative (but not decisive) clues are available.
        if (havePrevious && idx == start) {
            current = idx; currentKind = inference;
            continue;
        }
        if (inference == CLUE_PASS || inference == CLUE_SAFE) {
            if (outC) *outC = c;
            if (outR) *outR = r;
            return inference;
        }
        if (fallback < 0) fallback = idx;
    }
    if (fallback >= 0) {
        if (outC) *outC = fallback / ROWS;
        if (outR) *outR = fallback % ROWS;
        return CLUE_UNDECIDED;
    }
    if (current >= 0) {
        if (outC) *outC = current / ROWS;
        if (outR) *outR = current % ROWS;
        return currentKind;
    }
    return CLUE_NO_DATA;
}

// Bury the pass: a random walk that starts at or below minRow and never climbs above it,
// so the whole pass sits in rows minRow..ROWS-1 (the fallback for a stuck walk keeps to
// the same rows).
static void placeSecrets(Game *g, int minRow)
{
    memset(g->back, 0, sizeof(g->back));
    int placed = 0, guard = 0;
    int c = boardRand() % COLS, r = minRow + boardRand() % (ROWS - minRow);
    while (placed < g->passLen && guard++ < 2000) {
        if (!g->back[c][r]) {
            g->back[c][r] = placed + 1;
            placed++;
        }
        int nc[6], nr[6], n = boardNeighbors(c, r, nc, nr);
        int pick = boardRand() % n;
        if (nr[pick] < minRow) continue;
        c = nc[pick]; r = nr[pick];
    }
    for (int i = placed; i < g->passLen; i++) {
        for (int t = 0; t < 500; t++) {
            int cc = boardRand() % COLS, rr = minRow + boardRand() % (ROWS - minRow);
            if (!g->back[cc][rr]) { g->back[cc][rr] = i + 1; break; }
        }
    }
}

// The Daily modifier: a hash of the date, so every player gets the same one. STANDARD changes
// nothing; EMBER lights the fire sooner and keeps it moving every turn, DEEP buries the pass
// in the bottom rows, LONG asks for a seven-letter pass.
// Every choice the date makes is its own draw: the date goes through a 32-bit finalizer (an avalanche mix, so
// neighbouring dates share nothing) with a different offset per choice. k: 0 modifier, 1 theme, 2 pass length, 3 word.
static u32 dailyDraw(int seed, u32 k)
{
    u32 x = (u32)seed + k * 0x9E3779B9u;
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

int boardDailyMod(int seed)
{
    return (int)(dailyDraw(seed, 0) >> 30);
}

const char *boardDailyModName(int mod)
{
    static const short ids[DAILYMOD_COUNT] = { UI_D_STANDARD, UI_D_EMBER, UI_D_DEEP, UI_D_LONG };
    return (mod >= 0 && mod < DAILYMOD_COUNT) ? ui(ids[mod]) : "";
}

// Pick the shelf's pass from its theme pool. Classic: the target length climbs with the
// shelf (4, 5, 6, 7, 8), the pool's nearest length stands in when a pool lacks it (the
// longer neighbour on ties), and the last eight passes are avoided while that leaves a
// choice. Daily: theme and length come from a hash of the date, no RNG draws.
int boardPassLenFor(int shelf)
{
    return shelf <= 2 ? 4 : shelf <= 5 ? 5 : shelf <= 8 ? 6 : shelf <= 12 ? 7 : 8;
}

bool boardTwistShelf(int shelf) { return shelf >= 4 && shelf % 3 == 1; }

// What a Classic shelf is on FIRE NORMAL with no twist, and what a Daily modifier makes of it. boardNewShelf
// starts from these and then applies the FIRE setting and the twist; the guide prints them.
int boardTwinEighths(int shelf)
{
    if (shelf < TWIN_FIRE_FROM_SHELF) return 0;
    int k = (shelf - (TWIN_FIRE_FROM_SHELF - TWIN_FIRE_STEP)) / TWIN_FIRE_STEP;
#if WP_EXPERIMENTAL_LOCKDOWN_RAMP
    // The PR #30 ladder remains an explicit experiment; normal builds retain
    // the published difficulty curve until playability evidence supports it.
    // Ease into LOCKDOWN IV without sending the shelf-15 cliff to shelf 16:
    // 15-16: 2/8, 17-18: 3/8, 19-20: 4/8, 21: 5/8.
    // Shelves 22 onward catch up with the normal monotone ladder.
    if (shelf >= 15 && shelf <= 20) k = 2 + (shelf - 15) / 2;
    else if (shelf == 21) k = 5;
#endif
    return k > 8 ? 8 : k;
}

// The meter by shelf: it shrinks by one every one or two shelves until it holds 4 from shelf 12 on. The first Lockdown
// shelf holds LOCKDOWN_FIRST_METER more than its place on the ladder, and Lockdown's overtime starts later on its first
// shelves (boardOvertimeFor): a peel starts to cost 2 heat on shelf 6, and without the ramp a player who peels a lot (the
// weak bot: 61% on shelf 5, 25% on shelf 6) fell off a ledge (docs/BALANCE.md, "The Lockdown ramp").
static const u8 METER[12] = { 10, 10, 9, 8, 7, 7, 6, 6, 5, 5, 5, 4 };

void boardShelfRules(int shelf, ShelfRules *out)
{
    out->lockdown = shelf >= LOCKDOWN_FROM_SHELF;
    // Lockdown tiers: shelves 6-8, 9-11, 12-14, 15+ tighten the pulse
    out->tier = out->lockdown ? (shelf - LOCKDOWN_FROM_SHELF) / 3 : 0;
    if (out->tier > 3) out->tier = 3;
    out->threshold = METER[(shelf < 1 ? 1 : shelf > 12 ? 12 : shelf) - 1] + (shelf == LOCKDOWN_FROM_SHELF ? LOCKDOWN_FIRST_METER : 0);
    out->burnEvery = (shelf <= 3) ? 2 : 1;
    out->pulseEvery = 6 - out->tier;
    if (out->pulseEvery < 3) out->pulseEvery = 3;
#if WP_EXPERIMENTAL_LOCKDOWN_RAMP
    // One new pressure at a time: shelf 15 holds steady, shelf 16 has its
    // existing twist, shelf 17 raises twin fire, shelf 18 tightens the pulse,
    // then shelf 19 raises twin fire. Three-turn pulses still apply at 18+.
    if (shelf >= 15 && shelf <= 17) out->pulseEvery = 4;
#endif
    // deeper shelves bury the pass lower in the board
    out->minRow = (shelf <= 2) ? 1 : (shelf <= 5) ? 3 : (shelf <= 11) ? 4 : 5;
    out->twinEighths = boardTwinEighths(shelf);
}

// One fixed shelf for everyone today: medium pressure, pass buried mid-board. The four modifiers are balanced to be
// about as hard as each other (tools/check/bot.c, docs/BALANCE.md): STANDARD a meter of 6 with the fire every other
// turn; EMBER a meter of 9 with the fire every turn; DEEP a meter of 9 and the fire every turn with the pass buried in
// the bottom three rows; LONG a meter of 8 and a seven-letter pass.
void boardDailyRules(int mod, ShelfRules *out)
{
    out->lockdown = false; out->tier = 0; out->pulseEvery = 6; out->twinEighths = 0;
    out->threshold = mod == DAILYMOD_STANDARD ? 6 : mod == DAILYMOD_LONG ? 8 : 9;
    out->burnEvery = (mod == DAILYMOD_EMBER || mod == DAILYMOD_DEEP) ? 1 : 2;
    out->minRow = mod == DAILYMOD_DEEP ? 5 : 3;
}

int boardPeelHeat(bool lockdown) { return lockdown ? 2 : 1; }
int boardOvertimeTurns(bool lockdown) { return lockdown ? OVERTIME_TURNS_LOCKDOWN : OVERTIME_TURNS; }
// Overtime in Lockdown starts at turn 16, but not on its first shelves: 24 on shelf 6 (as in Classic), then two turns earlier
// every shelf (22, 20, 18) until it reaches 16 on shelf 10. The strong bot spends 15 to 18 turns on a shelf and the weak one 24,
// so this lifts the weak bot's clear rate without touching the strong one's.
int boardOvertimeFor(int shelf, bool lockdown)
{
    if (!lockdown) return OVERTIME_TURNS;
    if (shelf < LOCKDOWN_FROM_SHELF) return OVERTIME_TURNS_LOCKDOWN;      // a hand-made Lockdown state (tests): the plain Lockdown limit
    int t = OVERTIME_TURNS - OVERTIME_EASE_STEP * (shelf - LOCKDOWN_FROM_SHELF);
    return t < OVERTIME_TURNS_LOCKDOWN ? OVERTIME_TURNS_LOCKDOWN : t;
}
int boardStreakBonus(int shelf, int streak)
{
    int steps = streak - 1;
    if (steps < 0) steps = 0;
    if (steps > STREAK_CAP) steps = STREAK_CAP;
    return STREAK_PER_SHELF * shelf * steps;
}
int boardPassLetterReward(int shelf) { return PASS_LETTER_PER_SHELF * shelf; }
int boardShelfBonus(int shelf) { return SHELF_BONUS_PER_SHELF * shelf; }
int boardSpeedBonus(int shelf, int turn) { int left = SPEED_TURNS - turn; return SPEED_PER_SHELF_TURN * shelf * (left > 0 ? left : 0); }
int boardPeelBonus(int shelf, int peels, int passLen, int *kind)
{
    int k = 0, b = 0;
    if (peels == passLen) { k = 2; b = PERFECT_PER_SHELF * shelf; }
    else if (peels <= passLen + CLEAN_EXTRA_PEELS) { k = 1; b = CLEAN_PER_SHELF * shelf; }
    if (kind) *kind = k;
    return b;
}

// The scoring curve: the letter values added up (`base`) x the length multiplier x SCORE_UNIT, a flat bonus for
// a long word, so much per letter for a word through a flame, half again per diamond (DIAMOND_CAP at most), and
// half of it all for a word already in this shelf's ledger.
int boardWordPoints(int base, int len, bool burn, int diamonds, bool repeat)
{
    if (diamonds > DIAMOND_CAP) diamonds = DIAMOND_CAP;
    int gained = base * boardLenMult(len) * SCORE_UNIT + (len >= LONG_WORD_LEN ? LONG_WORD_BONUS : 0) + (burn ? BURN_BONUS_PER_LETTER * len : 0);
    gained += gained * diamonds / 2;
    return repeat ? gained / 2 : gained;
}

// How many words from the front of a pool (the familiar end) a shelf may pick from.
static int passWindow(int shelf) { return 48 + 24 * shelf; }

static int nearestPoolLen(int theme, int want)
{
    int best = -1;
    for (int len = POOL_MIN_LEN; len <= POOL_MAX_LEN; len++) {
        if (!poolCount(theme, len)) continue;
        if (len == want) return want;
        int d = len > want ? len - want : want - len, bd = best > want ? best - want : want - best;
        if (best < 0 || d < bd || (d == bd && len > best)) best = len;
    }
    return best;
}

static bool recentHas(const Game *g, int theme, int len, int idx)
{
    u32 key = PASS_KEY(theme, len, idx);
    for (int i = 0; i < 8; i++) if (g->recentPass[i] == key) return true;
    return false;
}

static void pickPass(Game *g, int extraLen)
{
    const int themes = poolThemeCount();
    int theme, idx, len, n;
    if (g->mode == MODE_DAILY) {
        theme = dailyDraw(g->dailySeed, 1) % themes;
        len = nearestPoolLen(theme, g->dailyMod == DAILYMOD_LONG ? DAILY_LONG_LEN : (dailyDraw(g->dailySeed, 2) >> 31) ? 6 : 5);
        n = poolCount(theme, len);
        if (n > 200) n = 200;      // Daily stays on familiar words
        idx = dailyDraw(g->dailySeed, 3) % n;
    } else {
        theme = (g->shelf - 1) % themes;
        len = nearestPoolLen(theme, boardPassLenFor(g->shelf) + extraLen);
        n = poolCount(theme, len);
        if (n > passWindow(g->shelf)) n = passWindow(g->shelf);
        int fresh = 0;
        for (int i = 0; i < n; i++) if (!recentHas(g, theme, len, i)) fresh++;
        bool any = fresh > 0;    // every word of this length was used lately: length wins over variety
        int pick = boardRand() % (any ? fresh : n);
        idx = 0;
        for (int i = 0; i < n; i++) {
            if (any && recentHas(g, theme, len, i)) continue;
            if (pick-- == 0) { idx = i; break; }
        }
        g->recentPass[g->recentHead & 7] = PASS_KEY(theme, len, idx);
        g->recentHead = (g->recentHead + 1) & 7;
    }
    g->passTheme = theme;
    poolWord(theme, len, idx, g->pass);
    g->passLen = len;
}

// INK SPILL: three holes in rows 2..6 over empty back cells, as if peeled before you came.
static void spillInk(Game *g)
{
    for (int k = 0, guard = 0; k < INK_SPILL_HOLES && guard < 200; guard++) {
        int c = boardRand() % COLS, r = 2 + boardRand() % 5;
        if (g->back[c][r] || g->cell[c][r].state == CELL_HOLE) continue;
        g->cell[c][r].state = CELL_HOLE;
        g->cell[c][r].yoff = 0; g->cell[c][r].yv = 0;
        k++;
    }
}

// The corner clue has two neighbors. A pre-opened blank (5,0) leaves
// exactly one covered neighbor (6,1), so its 1 is a logical proof rather
// than a pointer to a guessed answer. Ordinary shelves never use this layout.
int boardTrainingStage(const Game *g)
{
    if (!g->training) return 0;
    if (boardPassComplete(g)) return 5;
    if (!g->wordsThisShelf) return 1;
    if (g->cell[6][0].state != CELL_HOLE) return 2;
    if (!g->found[0]) return 3;
    return 4;
}
bool boardTrainingTarget(const Game *g, int *c, int *r)
{
    int stage = boardTrainingStage(g);
    if (!c || !r) return false;
    if (stage == 2) { *c = 6; *r = 0; return true; }
    if (stage == 3) { *c = 6; *r = 1; return true; }
    return false; // the final stage has no hidden target or required order
}
// Optional final-stage coaching selects a PUBLIC numbered clue, not a
// hidden answer. The four pre-opened centers cover the entire puzzle island.
bool boardTrainingClue(const Game *g, int afterC, int afterR, int *c, int *r)
{
    if (boardTrainingStage(g) != 4 || !c || !r) return false;
    static const u8 cc[4] = {3,4,6,6}, rr[4] = {5,6,5,6};
    int start = -1;
    for (int i=0; i<4; ++i)
        if (cc[i]==afterC && rr[i]==afterR) start=i;
    for (int i=1; i<=4; ++i) {
        int k=(start+i)%4;
        if (boardClueInference(g,cc[k],rr[k],NULL,NULL)==CLUE_PASS) {
            *c=cc[k]; *r=rr[k]; return true;
        }
    }
    return false;
}
static void trainingHole(Game *g, int c, int r)
{
    Cell *cl=&g->cell[c][r];
    cl->state=CELL_HOLE; cl->yoff=0; cl->yv=0;
}
static void prepareTraining(Game *g)
{
    static const u8 cols[9] = {6,3,4,5,6,3,4,6,5};
    static const u8 rows[9] = {1,4,5,6,7,6,7,4,4};
    memset(g->back, 0, sizeof g->back);
    for (int i = 0; i < g->passLen && i < 9; ++i)
        g->back[cols[i]][rows[i]] = (u8)(i + 1);
    // Four ordinary open clues in the lower-right island have no
    // covered blank neighbors. Shorter passwords open unused slots too.
    // This guarantees a solution using public inference for lengths 4..9.
    static const u8 hc[7] = {3,4,6,6,5,2,2}, hr[7] = {5,6,5,6,5,5,6};
    trainingHole(g,5,0);
    for (int i=0; i<7; ++i) trainingHole(g,hc[i],hr[i]);
    for (int i=g->passLen; i<9; ++i) trainingHole(g,cols[i],rows[i]);

    // The guide's real dictionary-verified three-letter example is a
    // predictable first task in each active locale, not a made-up word.
    // If the player's library/spelling filter excludes it, use a genuine
    // board hint instead. Both paths use normal scoring and adjacency.
    const char *example = ui(UI_EX_WORD);
    char word[4] = {0};
    if (strlen(example) == 3)
        for (int i = 0; i < 3; ++i) word[i] = example[i] + ('a' - 'A');
    if (word[0] && boardWordOk(word, 3) &&
        word[0] != 'q' && word[1] != 'q' && word[2] != 'q') {
        for (int i = 0; i < 3; ++i) {
            g->cell[0][i].letter = (u8)(word[i] - 'a');
            g->hintC[i] = 0; g->hintR[i] = (u8)i;
        }
        g->hintLen = 3;
    } else g->hintLen = boardHintChain(g, g->hintC, g->hintR, MAX_CHAIN);
    // A real, stationary practice flame on the accepted numbered word.
    // Prefer a topmost route cell; do not add to random ignition stats.
    if (g->hintLen > 0) {
        int first = 0;
        for (int i = 1; i < g->hintLen; ++i)
            if (g->hintR[i] < g->hintR[first]) first = i;
        g->cell[g->hintC[first]][g->hintR[first]].state = CELL_BURN;
    }
    g->practice = true; // all board-level lifetime statistics are disabled
}

void boardNewShelf(Game *g)
{
    if (g->training) {
        memset(g->recentPass, 0, sizeof g->recentPass);
        g->recentHead = 0;
    }
    boardSeed(g->training ? 0x7475746fu :
              g->mode == MODE_DAILY ? (u32)g->dailySeed : (u32)rand());
    if (g->mode == MODE_DAILY) g->dailyMod = boardDailyMod(g->dailySeed);   // before any boardRand() draw
    // twists: Classic shelves 4, 7, 10 ... get one of three, never the same one twice running
    g->twist = TWIST_NONE;
    if (g->mode == MODE_CLASSIC && boardTwistShelf(g->shelf)) {
        g->twist = 1 + boardRand() % 3;
        if (g->twist == g->lastTwist) g->twist = 1 + boardRand() % 3;
        g->lastTwist = g->twist;
    }
    pickPass(g, g->twist == TWIST_BURIED ? TWIST_BURIED_EXTRA : 0);
    ShelfRules rules;
    if (g->mode == MODE_DAILY) boardDailyRules(g->dailyMod, &rules); else boardShelfRules(g->shelf, &rules);
    memset(g->found, 0, sizeof(g->found));
    memset(g->scorched, 0, sizeof(g->scorched));
    memset(g->wordClue, 0, sizeof(g->wordClue));
    g->wordClueC = 0; g->wordClueR = 0;
    int minRow = rules.minRow;
    if (g->twist == TWIST_BURIED) minRow = TWIST_BURIED_ROW;
    rareRot = boardRand() & 3;
    for (int attempt = 0; attempt < 10; attempt++) {
        boardBagReset();
        for (int c = 0; c < COLS; c++)
            for (int r = 0; r < ROWS; r++) {
                g->cell[c][r].letter = randomLetter();
                g->cell[c][r].state = CELL_TILE;
                g->cell[c][r].yoff = (-(ROWS - r) * TILE_H - 20 - (int)(boardRand() % 30) - c * 6) * 16;
                g->cell[c][r].yv = 0;
                g->cell[c][r].squash = 0;
                g->cell[c][r].flash = 0;
            }
        placeSecrets(g, minRow);
        if (g->twist != TWIST_INK) break;
        spillInk(g);
        if (boardHasWords(g)) break;      // the spill left a word: keep this board
    }
    g->chainLen = 0;
    g->turn = 0;
    g->heat = 0;
    g->overtime = false;
    g->fireN = 0;
    g->lockdown = rules.lockdown;
    g->lockTier = rules.tier;
    g->heatThreshold = rules.threshold;
    g->burnEvery = rules.burnEvery;
    g->pulseEvery = rules.pulseEvery;
    g->twinEighths = rules.twinEighths;
    g->ignitions = 0;
    g->shuffles = SHUFFLES_PER_SHELF; g->shuffled = 0;
    g->hitStreak = 0; g->bestHitStreak = 0; g->lastStreakBonus = 0;
    g->combo = 0; g->bestCombo = 0; g->hints = HINTS_PER_SHELF; g->hintReq = 0; g->hintIdle = 0; g->hintOffered = 0;
    g->burnTimer = 0;
    g->fail = FAIL_NONE;
    g->wordsThisShelf = 0;
    g->shelfStartScore = g->score;
    g->lastWord[0] = 0;
    g->msg[0] = 0;
    g->bestWord[0] = 0;
    g->bestWordScore = 0;
    g->peels = 0;
    g->lastWordTier = 0;
    g->rareWords = 0;
    g->ledgerN = 0; g->ledgerHead = 0; g->uniqueWords = 0;
    g->lastWordDiamonds = 0; g->lastWordRepeat = 0; g->lastWordBurn = 0;
    g->speedBonus = 0; g->peelBonus = 0; g->passBonusKind = 0;
    if (g->mode == MODE_DAILY) {
        // one fixed shelf for everyone today: the Daily rules above stand, whatever FIRE says
    } else if (S.fire == FIRE_RELAXED) {
        g->burnEvery += 1;
        g->heatThreshold += 3;
    } else if (S.fire == FIRE_FAST) {
        g->burnEvery = 1;
        g->heatThreshold -= 2;
        if (g->heatThreshold < 4) g->heatThreshold = 4;
    }
    if (g->twist == TWIST_DAMP) {   // a damp shelf: the fire creeps slower but catches sooner
        g->burnEvery += TWIST_DAMP_SLOWER;
        g->heatThreshold -= TWIST_DAMP_METER;
        if (g->heatThreshold < 3) g->heatThreshold = 3;
    }
    if (g->training) prepareTraining(g);
}

static int chainIndexOf(const Game *g, int c, int r)
{
    for (int i = 0; i < g->chainLen; i++)
        if (g->chainC[i] == c && g->chainR[i] == r) return i;
    return -1;
}

// The one cell adjacent to both the chain's tail and (c, r) that a skipped step would have crossed:
// chainable and not already in the chain. Returns false unless there is exactly one.
static bool bridgeCell(const Game *g, int c, int r, int *bc, int *br)
{
    int tc = g->chainC[g->chainLen - 1], tr = g->chainR[g->chainLen - 1];
    int nc[6], nr[6], n = boardNeighbors(tc, tr, nc, nr), found = 0;
    for (int i = 0; i < n; i++) {
        if (!boardIsChainable(g, nc[i], nr[i]) || chainIndexOf(g, nc[i], nr[i]) >= 0) continue;
        if (!adjacent(nc[i], nr[i], c, r)) continue;
        *bc = nc[i]; *br = nr[i]; found++;
    }
    return found == 1;
}

// One touch sample on gem (c, r). `fresh` is a new stylus-down (a tap), false while dragging:
// a tap may cut the chain back, restart it or submit it; a drag never restarts mid-stroke.
// Long spellings have no verified US/UK variant table yet. Admit them
// only in manual Classic Full library play (both spellings for English).
static bool longClassic(const Game *g)
{
#ifdef WP_LONG_CLASSIC
    return g->mode==MODE_CLASSIC && !g->training && S.library==LIB_FULL &&
           (langCur()!=LANG_EN || S.spelling==SPELL_BOTH);
#else
    (void)g;
    return false;
#endif
}
static int liveChainLimit(const Game *g)
{
    return longClassic(g) ? LIVE_CHAIN_MAX : MAX_CHAIN;
}

static enum ChainTouch chainTouch(Game *g, int c, int r, bool fresh, bool bridge)
{
    if (!boardIsChainable(g, c, r)) return CT_IGNORED;
    if (g->chainLen == 0) {
        g->chainC[0] = c; g->chainR[0] = r; g->chainLen = 1;
        return CT_ADDED;
    }
    int lc = g->chainC[g->chainLen - 1], lr = g->chainR[g->chainLen - 1];
    if (lc == c && lr == r) return (fresh && g->chainLen >= 3) ? CT_SUBMIT_TAP : CT_IGNORED;
    // backtrack onto the previous tile
    if (g->chainLen >= 2 && g->chainC[g->chainLen - 2] == c && g->chainR[g->chainLen - 2] == r) {
        g->chainLen--;
        return CT_BACKTRACKED;
    }
    int at = chainIndexOf(g, c, r);
    if (at >= 0) {                      // an earlier gem: a tap cuts the chain back to it
        if (!fresh) return CT_IGNORED;
        g->chainLen = at + 1;
        return CT_TRUNCATED;
    }
    if (adjacent(lc, lr, c, r)) {
        if (g->chainLen >= liveChainLimit(g)) return CT_IGNORED;
        g->chainC[g->chainLen] = c; g->chainR[g->chainLen] = r; g->chainLen++;
        return CT_ADDED;
    }
    int bc, br;
    if (bridge && g->chainLen + 2 <= liveChainLimit(g) && bridgeCell(g, c, r, &bc, &br)) {   // a fast stylus skipped one gem
        g->chainC[g->chainLen] = bc; g->chainR[g->chainLen] = br;
        g->chainC[g->chainLen + 1] = c; g->chainR[g->chainLen + 1] = r;
        g->chainLen += 2;
        return CT_BRIDGED;
    }
    if (fresh) {                        // a tap elsewhere starts a new chain
        g->chainC[0] = c; g->chainR[0] = r; g->chainLen = 1;
        return CT_RESTARTED;
    }
    return CT_NOT_ADJACENT;
}

// A stylus sample. Only a drag (not a fresh tap) forgives a skipped gem: a tap on a gem two steps away starts a new chain.
enum ChainTouch boardChainTouch(Game *g, int c, int r, bool fresh)
{
    return chainTouch(g, c, r, fresh, !fresh);
}

// The d-pad's A on the cursor gem: a deliberate step, so it never bridges (a gem that does not touch the tail is
// refused), and with an empty chain it starts one.
enum ChainTouch boardChainCursor(Game *g, int c, int r)
{
    return chainTouch(g, c, r, g->chainLen == 0, false);
}

// A drag sample: true if the gem was added, backtracked or bridged (the older rule-test entry point).
bool boardTryAddToChain(Game *g, int c, int r)
{
    enum ChainTouch t = boardChainTouch(g, c, r, false);
    return t == CT_ADDED || t == CT_BACKTRACKED || t == CT_BRIDGED;
}

void boardClearChain(Game *g) { g->chainLen = 0; }

// A Qu gem spells two letters. A found pass letter Q (a diamond) is the plain letter: the pass's own U diamond follows it.
static inline bool quGem(const Cell *cl) { return cl->letter == 'q' - 'a' && cl->state != CELL_SECRET && langQuTile(); }

void boardChainWord(const Game *g, char *out)
{
    int n = 0;
    for (int i = 0; i < g->chainLen; i++) {
        const Cell *cl = &g->cell[g->chainC[i]][g->chainR[i]];
        out[n++] = 'a' + cl->letter;
        if (quGem(cl)) out[n++] = 'u';
    }
    out[n] = 0;
}

bool boardPassComplete(const Game *g)
{
    for (int i = 0; i < g->passLen; i++) if (!g->found[i]) return false;
    return true;
}

// Gravity with separators: holes, diamonds and burning gems are floors that split a
// column into segments. Gems compact within their segment and every segment refills
// from its top, so the gems under a hole come back too (they drop in from behind the
// separator: the renderer clips them to their segment). A flame hangs where it is, so
// clearing the gems beneath it only refills them: fire moves one row per fire step and
// never rides your own word down.
static bool gravityFloor(int s) { return s == CELL_HOLE || s == CELL_SECRET || s == CELL_BURN; }

static int applyGravity(Game *g)
{
    int spawned = 0;
    for (int c = 0; c < COLS; c++) {
        int w = ROWS - 1;
        for (int r = ROWS - 1; r >= 0; r--) {
            int s = g->cell[c][r].state;
            if (gravityFloor(s)) { w = r - 1; continue; }
            if (s == CELL_EMPTY) continue;
            if (w != r) {
                Cell moved = g->cell[c][r];
                moved.yoff -= (w - r) * TILE_H * 16;
                g->cell[c][w] = moved;
                g->cell[c][r].state = CELL_EMPTY;
            }
            w--;
        }
        // refill every segment: after compaction the empties sit at each segment's top
        int segStart = 0, colSpawned = 0, lowest = -1;
        bool vowel = false;
        for (int r = 0; r <= ROWS; r++) {
            if (r < ROWS && !gravityFloor(g->cell[c][r].state)) continue;
            int k = 0;
            for (int rr = r - 1; rr >= segStart; rr--) {
                if (g->cell[c][rr].state != CELL_EMPTY) continue;
                g->cell[c][rr].letter = randomLetter();
                g->cell[c][rr].state = CELL_TILE;
                g->cell[c][rr].yoff = (-(k + 1) * TILE_H - 12 - (rr == 0 ? 0 : 4)) * 16;
                g->cell[c][rr].yv = 0;
                g->cell[c][rr].squash = 0;
                g->cell[c][rr].flash = 0;
                if (langIsVowel(g->cell[c][rr].letter)) vowel = true;
                if (rr > lowest) lowest = rr;
                k++; spawned++; colSpawned++;
            }
            segStart = r + 1;
        }
        // vowel floor: a column refilled with three or more consonants and nothing else gets
        // a vowel in its lowest new gem, swapped with the next vowel in the bag so the
        // cycle's letter mix is unchanged (an empty bag tail leaves the column as it fell)
        if (colSpawned >= 3 && !vowel && lowest >= 0) {
            for (int i = bagPos; i < bagN; i++) {
                if (!langIsVowel(bag[i])) continue;
                u8 t = bag[i]; bag[i] = g->cell[c][lowest].letter; g->cell[c][lowest].letter = t;
                break;
            }
        }
    }
    return spawned;
}

static bool columnHasFlame(const Game *g, int c)
{
    for (int r = 0; r < ROWS; r++) if (g->cell[c][r].state == CELL_BURN) return true;
    return false;
}

// Ignite the topmost gem of a random column (holes and diamonds above it are skipped), trying every column from a
// random start. Columns with no flame in them are lit first, so flames do not stack up in one column (a stack parked
// on a firebreak can sit on top of an unfound pass letter for good); only when every column burns does a second flame
// join a column. Returns false when no gem is left to light.
static bool igniteColumn(Game *g, int avoid, int *litColumn)
{
    int start = boardRand() % COLS;
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < COLS; k++) {
            int c = (start + k) % COLS;
            if (c == avoid) continue;
            if (pass == 0 && columnHasFlame(g, c)) continue;
            for (int r = 0; r < ROWS; r++) {
                if (g->cell[c][r].state != CELL_TILE) continue;
                g->cell[c][r].state = CELL_BURN;
                g->cell[c][r].yoff = 0;
                g->cell[c][r].yv = 0;
                if (g->fireN < 2) { g->fireC[g->fireN] = c; g->fireR[g->fireN] = r; g->fireN++; }
                if (litColumn) *litColumn = c;
                return true;
            }
        }
    return false;
}

// One new flame, or two on the ignitions the shelf's twin share picks (twinEighths of every eight, counted from the
// first). The ignition cells are left in fireC/fireR for main.c's burst. Returns whether anything caught fire.
static bool spawnFire(Game *g)
{
    int c0 = -1;
    if (!igniteColumn(g, -1, &c0)) return false;
    bool twin = (g->ignitions % 8) < g->twinEighths;
    g->ignitions++;
    if (twin) igniteColumn(g, c0, NULL);
    musicSfx(SFX_IGNITE, 0);
    return true;
}

// Each burning tile destroys the tile beneath and takes its place.
// Empty cells and holes are chimneys: fire drops straight through.
// Secrets are firebreaks. A flame already on the bottom row ends the game.
//
// Invariant: HOLE and SECRET cells are immutable except via boardPeel. Fire never
// assigns a whole Cell over one of them: a flame that is blocked (by a SECRET or another
// flame) or that falls out the bottom settles on the lowest EMPTY row between its own
// row and the blocker, and stays where it is when there is none. scorched[] therefore
// stays tied to holes that boardPeel made.
static void fireStep(Game *g)
{
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++)
            if (g->cell[c][r].state == CELL_BURN && r == ROWS - 1) { g->fail = FAIL_FIRE; return; }

    bool moved[COLS][ROWS] = {{false}};
    bool anyMoved = false;
    for (int c = 0; c < COLS; c++) {
        for (int r = ROWS - 1; r >= 0; r--) {
            if (g->cell[c][r].state != CELL_BURN || moved[c][r]) continue;
            int rr = r + 1;
            while (rr < ROWS && (g->cell[c][rr].state == CELL_EMPTY || g->cell[c][rr].state == CELL_HOLE)) rr++;
            if (rr < ROWS && g->cell[c][rr].state == CELL_TILE) {
                // TILE: burn it, move down onto it
                Cell f = g->cell[c][r];
                g->cell[c][r].state = CELL_EMPTY;
                f.letter = g->cell[c][rr].letter;
                g->cell[c][rr] = f;
                g->cell[c][rr].yoff = 0;
                moved[c][rr] = true; anyMoved = true;
                continue;
            }
            // blocked at rr (SECRET or BURN), or fell out the bottom (rr == ROWS): walk back up
            // to the nearest EMPTY row below r and settle there; holes are skipped, never overwritten
            int dest = -1;
            for (int k = rr - 1; k > r; k--)
                if (g->cell[c][k].state == CELL_EMPTY) { dest = k; break; }
            if (dest < 0) {
                if (rr >= ROWS) g->fail = FAIL_FIRE;   // nothing left to burn beneath it
                continue;                              // flame stays put
            }
            Cell f = g->cell[c][r];
            g->cell[c][r].state = CELL_EMPTY;
            g->cell[c][dest] = f;
            g->cell[c][dest].yoff = 0;
            moved[c][dest] = true; anyMoved = true;
        }
    }
    if (anyMoved) musicSfx(SFX_FIRESTEP, 0);
}

// Test channel (debug.c poke 5): one fire advance and the gravity that follows it, with
// no turn, heat or word check, so rule tests can step the fire deterministically.
void boardDebugFireStep(Game *g)
{
    fireStep(g);
    applyGravity(g);
}

// Heat a word adds: short words feed the fire, seven letters and up are free.
int boardHeatFor(int len)
{
    return len <= 3 ? 3 : len == 4 ? 2 : len <= 6 ? 1 : 0;
}

// The heat the next turn adds in all: the move's own (`baseHeat`, boardHeatFor(len) for a word),
// the Lockdown pulse when this turn lands on one, and the overtime heat once the shelf is past
// its turn budget. endTurn books exactly this, and the panel previews it.
int boardTurnHeat(const Game *g, int baseHeat)
{
    int turn = g->turn + 1, heat = baseHeat;
    if (g->lockdown && g->pulseEvery > 0 && (turn % g->pulseEvery) == 0) heat += 2;   // Lockdown pulse
    int over = turn - boardOvertimeFor(g->shelf, g->lockdown);                                // shelf overtime
    if (over > 0) heat += 1 + over / OVERTIME_HEAT_STEP;
    return heat;
}

// When the heat reaches the meter a gem (two, on a twin ignition) lights and the meter empties. Heat over the line is
// lost, except in overtime, where it is kept and lights as many more gems as it fills the meter again (so a shelf that
// is camped on cannot stall: it burns).
static void meterCheck(Game *g)
{
    if (g->fail != FAIL_NONE || g->heat < g->heatThreshold) return;
    bool lit = spawnFire(g);
    if (lit) g->heat = g->overtime ? g->heat - g->heatThreshold : 0;
    while (lit && g->overtime && g->heat >= g->heatThreshold) {
        lit = spawnFire(g);
        if (lit) g->heat -= g->heatThreshold;
    }
    if (!lit) g->heat = g->heatThreshold - 1;   // nothing left to light: stay on the brink
}

// A board with no 3- to 5-letter word left is re-dealt once a shelf (SHUFFLES_PER_SHELF) instead of ending the shelf:
// every plain gem and flame gets a new letter from the bag (diamonds, holes and flame positions stay), it is tried up to
// ten times until a word exists, and the re-deal costs SHUFFLE_HEAT like a short word. A second dead board loses the shelf.
static void reshuffle(Game *g)
{
    for (int attempt = 0; attempt < 10; attempt++) {
        for (int c = 0; c < COLS; c++)
            for (int r = 0; r < ROWS; r++)
                if (g->cell[c][r].state == CELL_TILE || g->cell[c][r].state == CELL_BURN) { g->cell[c][r].letter = randomLetter(); g->cell[c][r].flash = 8; }
        if (boardHasWords(g)) break;
    }
    g->shuffles--;
    g->shuffled = 1;
    g->chainLen = 0;
    g->heat += SHUFFLE_HEAT;
    meterCheck(g);
}

// Every word and every peel is a turn. Order matters: the cells the turn vacated are
// refilled before the fire moves (no chimney through your own word), and a new flame is
// lit after the fire step, so it sits on its spawn row for a full burnEvery before it
// starts to creep.
static void endTurn(Game *g, int heatAdd)
{
    if (g->training) {
        // Teach that real actions generate heat, but hold the meter below
        // ignition and allow unlimited time to read a clue. Real gravity
        // and refill still happen; normal modes keep their full fire rules.
        ++g->turn;
        g->heat += heatAdd;
        if (g->heat >= g->heatThreshold) g->heat = g->heatThreshold - 1;
        int spawned = applyGravity(g);
        if (spawned >= 4) musicCascade(spawned);
        return;
    }
    int add = boardTurnHeat(g, heatAdd);
    g->turn++;
    g->heat += add;
    g->overtime = g->turn > boardOvertimeFor(g->shelf, g->lockdown);

    int spawned = applyGravity(g);
    g->burnTimer++;
    if (g->burnTimer >= g->burnEvery) {
        g->burnTimer = 0;
        fireStep(g);
        spawned += applyGravity(g);
    }
    meterCheck(g);
    if (spawned >= 4) musicCascade(spawned);
    if (g->fail == FAIL_NONE && !boardHasWords(g)) {
        if (g->shuffles > 0) { reshuffle(g); if (g->fail == FAIL_NONE && !boardHasWords(g)) g->fail = FAIL_WORDS; }
        else g->fail = FAIL_WORDS;
    }
}

// A word counts if the dictionary knows it, the LIBRARY setting allows its tier and the
// SPELLING setting allows its spelling (a word spelled the same everywhere always passes).
static int acceptedTier(const char *w,int len,int t,bool selected)
{
    if (!t) return 0;
    if (S.library == LIB_COMMON && t == 2) return 0;
    if (S.spelling != SPELL_BOTH && langCur() == LANG_EN) {      // SPELLING is for English only
        int v = selected?dictSpellingCached(w,len):dictSpelling(w,len);
        if (v && v != S.spelling) return 0;
    }
    return t;
}
static int wordAccepted(const char *w,int len){
    return acceptedTier(w,len,dictLookup(w,len),false);
}

// Which dialect rejected a dictionary word: 1 = American-only spelling under BRITISH, 2 = the
// other way round, 0 = the spelling is not the reason.
int boardWordSpelling(const char *w, int len)
{
    if (S.spelling == SPELL_BOTH || langCur() != LANG_EN || !dictLookupCached(w, len)) return 0;
    int v = dictSpellingCached(w, len);
    return (v && v != S.spelling) ? v : 0;
}

bool boardWordOk(const char *w, int len) { return wordAccepted(w, len) != 0; }
int  boardWordTier(const char *w, int len) { return dictLookupCached(w, len); }

// Case-insensitive compare of a chain word against a ledger entry (entries are stored
// lowercase; the compare tolerates either case so a poked or uppercase word still matches).
static bool sameWordCI(const char *a, const char *b)
{
    for (;; a++, b++) {
        int ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        if (!ca) return true;
    }
}

int ledgerIndex(const Game *g, int age)
{
    return (g->ledgerHead - 1 - age + 2 * LEDGER_N) % LEDGER_N;
}

static bool ledgerHas(const Game *g, const char *w)
{
    for (int i = 0; i < g->ledgerN; i++) if (sameWordCI(g->ledger[i], w)) return true;
    return false;
}

// ---- the results tally: the HUD score chases the final one, and the card's bonus rows count up with it

// The next value of the counting score: a sixth of the way there, never less than 10 a frame, never past the target.
int boardTallyNext(int shown, int target)
{
    int step = (target - shown) / 6;
    if (step < 10) step = 10;
    shown += step;
    return shown > target ? target : shown;
}

// Split what has been counted so far (`tally` points above the score the shelf ended on) over the three bonus
// rows in order: the shelf bonus fills first, then the speed bonus, then the peel bonus.
void boardTallySplit(int tally, int shelfBonus, int speedBonus, int peelBonus, int out[3])
{
    if (tally < 0) tally = 0;
    out[0] = tally < shelfBonus ? tally : shelfBonus; tally -= out[0];
    out[1] = tally < speedBonus ? tally : speedBonus; tally -= out[1];
    out[2] = tally < peelBonus ? tally : peelBonus;
}

// The length multiplier of a word: x1 up to four letters, x2 for five and six, x3 for seven and
// eight, x4 beyond.
int boardComboPct(int combo)
{
    int p = combo * COMBO_PCT_PER_WORD;
    return p < 0 ? 0 : p > COMBO_CAP_PCT ? COMBO_CAP_PCT : p;
}

int boardLenMult(int len)
{
    return (len <= 4) ? 1 : (len <= 6) ? 2 : (len <= 8) ? 3 : 4;
}

// The score a chain is worth, with the parts the callouts and the ledger need. Returns 0
// when the chain is not an accepted word. Curve: letter values x length multiplier x 10,
// +200 for seven letters and up, +30 per letter for a word through a flame, +50% per
// diamond in the chain (two at most), and half for a word already in this shelf's ledger.
static int chainScoreDetail(const Game *g, char *w, int *lenOut, int *tierOut, int *diamondsOut, int *burnOut, int *repeatOut)
{
    *lenOut = 0; *tierOut = 0; *diamondsOut = 0; *burnOut = 0; *repeatOut = 0;
    if (g->chainLen < 3 || g->chainLen > liveChainLimit(g)) return 0;
    boardChainWord(g, w);
    int len = strlen(w);
    // Dictionary recognition alone does not imply a safe playable record.
    if (len > LIVE_WORD_MAX || (len > MAX_WORD && !longClassic(g))) return 0;
    int tier = acceptedTier(w,len,dictLookupCached(w,len),true);
#ifdef WP_LATIN_GROWTH
    // Manual Classic validation only. Keep historical Daily, tutorials,
    // automatic opening generation and hot hint/search behavior unchanged.
    if (!tier && g->mode == MODE_CLASSIC && !g->training && S.library == LIB_FULL &&
        (langCur()!=LANG_EN||S.spelling==SPELL_BOTH))
        tier = dictExtraLookup(w, len);
#endif
    if (!tier) return 0;
    int base = 0, diamonds = 0, usedBurn = 0;
    for (int i = 0; i < g->chainLen; i++) {
        const Cell *cl = &g->cell[g->chainC[i]][g->chainR[i]];
        base += letterValue(cl->letter);
        if (cl->state == CELL_BURN) usedBurn = 1;
        if (cl->state == CELL_SECRET) diamonds++;
    }
    // Stage one is a fire exercise, not merely any valid word. Keep
    // the numbered route intact if a player tries an unrelated word.
    if (g->training && !g->wordsThisShelf && g->hintLen > 0 && !usedBurn)
        return 0;
    if (diamonds > DIAMOND_CAP) diamonds = DIAMOND_CAP;
    int repeat = ledgerHas(g, w) ? 1 : 0;
    int gained = boardWordPoints(base, len, usedBurn != 0, diamonds, repeat != 0);
    gained += gained * boardComboPct(g->combo) / 100;      // a streak of words without a peel pays more
    if (g->turn + 1 > boardOvertimeFor(g->shelf, g->lockdown)) { gained /= OVERTIME_SCORE_DIV; if (gained < 1) gained = 1; }   // past the limit a word pays a tenth
    *lenOut = len; *tierOut = tier; *diamondsOut = diamonds; *burnOut = usedBurn; *repeatOut = repeat;
    return gained;
}

int boardChainScore(const Game *g)
{
    char w[WORD_BUF]; int len, tier, diamonds, burn, repeat;
    return chainScoreDetail(g, w, &len, &tier, &diamonds, &burn, &repeat);
}

int boardSubmit(Game *g)
{
    char w[WORD_BUF]; int len, tier, diamonds, burn, repeat;
    int gained = chainScoreDetail(g, w, &len, &tier, &diamonds, &burn, &repeat);
    if (!tier) return 0;

    // A submitted word surveys its final board location. The back layer
    // stays fixed when the front gems fall or refill, so this clue stays
    // useful without uncovering the cell or changing the turn's cost.
    // Store n + 1 so a known zero differs from an uncharted location.
    int tail = g->chainLen - 1;
    int clueC = g->chainC[tail], clueR = g->chainR[tail];
    g->wordClue[clueC][clueR] = (u8)(boardBackNumber(g, clueC, clueR) + 1);
    g->wordClueC = (u8)clueC; g->wordClueR = (u8)clueR;

    for (int i = 0; i < g->chainLen; i++) {
        Cell *cl = &g->cell[g->chainC[i]][g->chainR[i]];
        if (cl->state == CELL_TILE || cl->state == CELL_BURN) {
            cl->state = CELL_EMPTY;
            cl->flash = 8;
        }
    }
    memset(g->lastWord, 0, sizeof g->lastWord);
    memcpy(g->lastWord, w, (size_t)len + 1);
    g->lastWordLen = len;
    g->lastWordScore = gained;
    g->lastWordTier = tier;
    g->lastWordDiamonds = diamonds;
    g->lastWordBurn = burn;
    g->lastWordRepeat = repeat;
    if (tier == 2) g->rareWords++;
    if (gained > g->bestWordScore) { g->bestWordScore = gained; strcpy(g->bestWord, g->lastWord); }
    // ledger ring: newest at ledgerHead - 1
    memcpy(g->ledger[g->ledgerHead], w, len); g->ledger[g->ledgerHead][len] = 0;   // len <= LIVE_WORD_MAX: the word was accepted
    g->ledgerPts[g->ledgerHead] = gained;
    g->ledgerHead = (g->ledgerHead + 1) % LEDGER_N;
    if (g->ledgerN < LEDGER_N) g->ledgerN++;
    if (!repeat) g->uniqueWords++;
    g->score += gained;
    g->wordsThisShelf++;
    g->combo++;
    if (g->combo > g->bestCombo) g->bestCombo = g->combo;
    if (!g->practice) {            // lifetime stats: a Daily replay leaves no trace
        S.wordsSpelled++;
        if (tier == 2) S.rareWords++;
        // Keep the WPS2 record and all existing saves byte-compatible.
        // Full extended words remain in the live shelf ledger/results.
        if (len <= MAX_WORD) {
            if (len > S.longestLen) { S.longestLen = len; strcpy(S.longestWord, w); }
            if (gained > S.bestWordPts) { S.bestWordPts = gained; strcpy(S.bestWordTxt, w); }
        }
    }
    g->chainLen = 0;
    endTurn(g, boardHeatFor(len));
    return gained;
}

int boardPeel(Game *g, int c, int r)
{
    if (g->training && boardTrainingStage(g) != 4) {
        int targetC, targetR;
        if (!boardTrainingTarget(g, &targetC, &targetR) ||
            c != targetC || r != targetR) return 0;
    }
    Cell *cl = &g->cell[c][r];
    if (cl->state != CELL_TILE && cl->state != CELL_BURN) return 0;
    bool scorch = (cl->state == CELL_BURN) || (r > 0 && g->cell[c][r - 1].state == CELL_BURN);
    g->peels++;
    g->combo = 0;                    // a peel breaks the streak of words
    g->lastStreakBonus = 0;
    if (!g->practice) S.peels++;
    // drop a chained tile from the chain
    g->chainLen = 0;
    int secret = g->back[c][r];
    if (!secret || scorch) g->hitStreak = 0;        // a plain hole or a scorch ends the run of pass letters (words do not)
    int peelHeat = boardPeelHeat(g->lockdown);      // a peel is a turn and warms the shelf
    if (scorch) {
        g->scorched[c][r] = 1;
        cl->state = CELL_HOLE;
        cl->flash = 10;
        if (secret) { g->fail = FAIL_SCORCH; g->turn++; return -1; }   // the fatal peel is a turn too (endTurn would advance the fire on a lost shelf)
        endTurn(g, peelHeat);
        return 3;
    }
    if (secret) {
        cl->state = CELL_SECRET;
        cl->letter = g->pass[secret - 1] - 'a';
        cl->flash = 14;
        g->found[secret - 1] = 1;
        g->hitStreak++;                                       // a pass letter right after another: the streak grows and pays
        if (g->hitStreak > g->bestHitStreak) g->bestHitStreak = g->hitStreak;
        g->lastStreakBonus = boardStreakBonus(g->shelf, g->hitStreak);
        if (!g->practice) S.peelsHit++;
        endTurn(g, peelHeat);
        return 2;
    }
    cl->state = CELL_HOLE;
    cl->flash = 6;
    endTurn(g, peelHeat);
    return 1;
}

// Gravity-driven fall with a squash on landing. yoff and yv are in 1/16 px.
void boardAnimate(Game *g)
{
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++) {
            Cell *cl = &g->cell[c][r];
            if (cl->yoff < 0) {
                cl->yv += 10;                       // gravity
                if (cl->yv > 160) cl->yv = 160;     // terminal velocity, 10 px/frame
                cl->yoff += cl->yv;
                if (cl->yoff >= 0) {
                    cl->yoff = 0;
                    cl->squash = (cl->yv > 60) ? SQUASH_MAX : (cl->yv > 30 ? 3 : 0);
                    cl->yv = 0;
                }
            } else if (cl->squash) {
                cl->squash--;
            }
            if (cl->flash) cl->flash--;
        }
}

bool boardFireAbove(const Game *g, int c, int r)
{
    for (int rr = 0; rr < r; rr++) if (g->cell[c][rr].state == CELL_BURN) return true;
    return false;
}

int boardLowestFireRow(const Game *g)
{
    int low = -1;
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++)
            if (g->cell[c][r].state == CELL_BURN && r > low) low = r;
    return low;
}

// Repetitive boards revisit the same prefix through many geometric paths.
// Keep one exact answer per prefix length for this public search call only:
// no heap, cross-language lifetime, or change to traversal/node accounting.
typedef struct {
    char word[MAX_WORD][MAX_WORD];
    u8 min[MAX_WORD], max[MAX_WORD], state[MAX_WORD]; // 0 empty, 1 false, 2 true
    WpShortPrefixCache shortKeys;
} PrefixCache;

static bool searchHasPrefix(PrefixCache *cache, const char *word, int length,
                            int minLength, int maxLength)
{
    if (length < 1 || length > MAX_WORD) return false;
    if (minLength < 3) minLength = 3;
    if (minLength < length) minLength = length;
    if (maxLength > MAX_WORD) maxLength = MAX_WORD;
    if (minLength > maxLength) return false;
    uint32_t shortKey=wpShortPrefixKey(word,length,minLength,maxLength);
    if(shortKey){
        int cached=wpShortPrefixGet(&cache->shortKeys,shortKey);
        if(cached>=0)return cached!=0;
    }
    int slot = length - 1;
    if (cache->state[slot] && cache->min[slot] == minLength && cache->max[slot] == maxLength &&
        !memcmp(cache->word[slot], word, (size_t)length)) return cache->state[slot] == 2;
    bool found = dictHasPrefix(word, length, minLength, maxLength);
    if(shortKey)wpShortPrefixPut(&cache->shortKeys,shortKey,found);
    memcpy(cache->word[slot], word, (size_t)length);
    cache->min[slot] = (u8)minLength;
    cache->max[slot] = (u8)maxLength;
    cache->state[slot] = found ? 2 : 1;
    return found;
}

// Fast path for the usual 3- to 5-letter word.
// (a chain needs three GEMS: a Qu gem is two letters, so QUE alone is not spellable)
static bool dfsWords(const Game *g, int c, int r, char *w, int n, int gems,
                     bool used[COLS][ROWS], PrefixCache *cache)
{
    w[n++] = 'a' + g->cell[c][r].letter;
    if (quGem(&g->cell[c][r])) w[n++] = 'u';
    gems++;
    if (gems >= 3 && wordAccepted(w, n)) return true;
    if (n >= 5) return false;
    // A final Qu tile can take a four-letter prefix to six letters. Include
    // that existing edge case while pruning only impossible continuations.
    if (n >= 3 && !searchHasPrefix(cache, w, n, n + 1, 6)) return false;
    used[c][r] = true;
    int nc[6], nr[6], k = boardNeighbors(c, r, nc, nr);
    for (int i = 0; i < k; i++) {
        if (used[nc[i]][nr[i]] || !boardIsChainable(g, nc[i], nr[i])) continue;
        if (dfsWords(g, nc[i], nr[i], w, n, gems, used, cache)) { used[c][r] = false; return true; }
    }
    used[c][r] = false;
    return false;
}

// The short search cannot prove that a shelf is dead: RHYTHM, for example,
// has no playable short fragment. Search the remaining dictionary prefixes,
// with an explicit node limit as well as the chain/letter limits. Exhausting
// this budget must never end a shelf that may still contain a valid word.
// A hint retains the first allowed rare word while looking for a common one.
#define WORD_SEARCH_NODES 4096
typedef struct {
    int left, max, length;
    bool preferCommon;
    PrefixCache *cache;
    u8 pathC[MAX_CHAIN], pathR[MAX_CHAIN];
    u8 resultC[MAX_CHAIN], resultR[MAX_CHAIN];
} WordSearch;

static bool extendedDfs(const Game *g, int c, int r, char *w, int n, int depth,
                        bool used[COLS][ROWS], WordSearch *search)
{
    if (!search->left) return false;
    search->left--;
    int letters = quGem(&g->cell[c][r]) ? 2 : 1;
    if (n + letters > MAX_WORD) return false;
    w[n++] = 'a' + g->cell[c][r].letter;
    if (letters == 2) w[n++] = 'u';
    search->pathC[depth] = (u8)c; search->pathR[depth] = (u8)r;
    depth++;
    int tier = depth >= 3 ? wordAccepted(w, n) : 0;
    if (tier && (!search->length || !search->preferCommon || tier == 1)) {
        search->length = depth;
        memcpy(search->resultC, search->pathC, (size_t)depth);
        memcpy(search->resultR, search->pathR, (size_t)depth);
        if (!search->preferCommon || tier == 1) return true;
    }
    if (depth >= search->max || n >= MAX_WORD) return false;
    int remaining = search->max - depth;
    int longest = n + remaining * (langQuTile() ? 2 : 1);
    if (!searchHasPrefix(search->cache, w, n, n + 1, longest)) return false;
    used[c][r] = true;
    int nc[6], nr[6], k = boardNeighbors(c, r, nc, nr);
    for (int i = 0; i < k && search->left; i++) {
        if (used[nc[i]][nr[i]] || !boardIsChainable(g, nc[i], nr[i])) continue;
        if (extendedDfs(g, nc[i], nr[i], w, n, depth, used, search)) {
            used[c][r] = false;
            return true;
        }
    }
    used[c][r] = false;
    return false;
}

static void extendedWords(const Game *g, WordSearch *search)
{
    char w[WORD_BUF];
    bool used[COLS][ROWS] = {{false}};
    for (int c = 0; c < COLS && search->left; c++)
        for (int r = 0; r < ROWS && search->left; r++)
            if (boardIsChainable(g, c, r) && extendedDfs(g, c, r, w, 0, 0, used, search)) return;
}

// A common-word route for the tutorial ghost and SELECT hint. Prefer unplayed words; a repeated
// ledger word still works when there is no alternative. The preferred short path uses at most five gems.
// needBurn requests a route that actually extinguishes a flame.
static bool hintDfs(const Game *g, int c, int r, char *w, int n, int maxLen, int depth, u8 *pc, u8 *pr,
                    bool used[COLS][ROWS], bool needBurn, bool burnSeen, bool freshOnly, PrefixCache *cache)
{
    w[n++] = 'a' + g->cell[c][r].letter;
    if (quGem(&g->cell[c][r])) w[n++] = 'u';
    pc[depth] = (u8)c; pr[depth] = (u8)r;
    depth++;
    if (g->cell[c][r].state == CELL_BURN) burnSeen = true;
    if (depth >= 3 && depth == maxLen && (!needBurn || burnSeen) && wordAccepted(w, n) == 1) {
        w[n] = 0;             // ledgerHas compares NUL-terminated words
        if (!freshOnly || !ledgerHas(g, w)) return true;
    }
    if (depth >= maxLen) return false;
    // The target is measured in gems; Qu contributes two letters. Restrict
    // the prefix search to every letter length still reachable by this path,
    // preserving the old traversal and first eligible hint exactly.
    int remaining = maxLen - depth;
    if (n >= 2 && !searchHasPrefix(cache, w, n, n + remaining,
                                n + remaining * (langQuTile() ? 2 : 1))) return false;
    used[c][r] = true;
    int nc[6], nr[6], k = boardNeighbors(c, r, nc, nr);
    for (int i = 0; i < k; i++) {
        if (used[nc[i]][nr[i]] || !boardIsChainable(g, nc[i], nr[i])) continue;
        if (hintDfs(g, nc[i], nr[i], w, n, maxLen, depth, pc, pr, used, needBurn, burnSeen, freshOnly, cache)) { used[c][r] = false; return true; }
    }
    used[c][r] = false;
    return false;
}

// A SELECT hint should *help* the player, not push them into a 3-letter heat spike.
// Priority: put out a flame, choose an unplayed word, then prefer longer (less heat).
// Still falls back to a repeated/short word if that's the only spellable route.
// Bounded depth, stack-only state, and no added work in the per-frame renderer.
int boardHintChain(const Game *g, u8 *outC, u8 *outR, int max)
{
    if (max < 3) return 0;
    if (max > MAX_CHAIN) max = MAX_CHAIN;
    PrefixCache cache = {0};
    char w[WORD_BUF];
    u8 pc[MAX_CHAIN], pr[MAX_CHAIN];
    bool anyFlame = false;
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (g->cell[c][r].state == CELL_BURN) anyFlame = true;
    for (int pass = anyFlame ? 0 : 1; pass < 2; pass++)
        for (int fresh = 1; fresh >= 0; fresh--)
            for (int len = max < 5 ? max : 5; len >= 3; len--) {
                bool used[COLS][ROWS] = {{false}};
                for (int c = 0; c < COLS; c++)
                    for (int r = 0; r < ROWS; r++)
                        if (boardIsChainable(g, c, r) &&
                            hintDfs(g, c, r, w, 0, len, 0, pc, pr, used, pass == 0, false, fresh != 0, &cache)) {
                            for (int i = 0; i < len; i++) { outC[i] = pc[i]; outR[i] = pr[i]; }
                            return len;
                        }
            }
    // Preserve every existing short common-word preference before considering
    // longer paths or an allowed rare word. One budget covers the whole fallback.
    WordSearch search = { .left = WORD_SEARCH_NODES, .max = max, .preferCommon = true, .cache = &cache };
    extendedWords(g, &search);
    if (search.length) {
        memcpy(outC, search.resultC, (size_t)search.length);
        memcpy(outR, search.resultR, (size_t)search.length);
    }
    return search.length;
}

#ifdef WP_LONG_CLASSIC
// Only reached when the legacy search did not prove a word exists.
// Exact target spellings plus a shared node budget avoid a 56-tile
// unrestricted DFS. An exhausted budget means unknown, not a false loss.
static bool longTargetDfs(const Game *g,int c,int r,const char *suffix,u64 used,unsigned *budget)
{
    if(!*budget)return false;
    --*budget;
    u64 bit=(u64)1 << (c*ROWS+r);
    if((used&bit)||!boardIsChainable(g,c,r))return false;
    const Cell *cl=&g->cell[c][r];
    if(*suffix!='a'+cl->letter)return false;
    suffix++;
    if(quGem(cl)){
        if(*suffix!='u')return false;
        suffix++;
    }
    if(!*suffix)return true;
    used|=bit;
    int nc[6],nr[6],n=boardNeighbors(c,r,nc,nr);
    for(int i=0;i<n&&*budget;i++)
        if(longTargetDfs(g,nc[i],nr[i],suffix,used,budget))return true;
    return false;
}
static bool longShelfHasWord(const Game *g)
{
    if(!longClassic(g))return false;
    unsigned available[26]={0};
    for(int c=0;c<COLS;c++)for(int r=0;r<ROWS;r++)if(boardIsChainable(g,c,r)){
        const Cell *cl=&g->cell[c][r];
        if(cl->letter<26)available[cl->letter]++;
        if(quGem(cl))available['u'-'a']++;
    }
    unsigned budget=4096;
    for(unsigned i=0;;i++){
        const char *word=dictLongEntry(i);
        if(!word)break;
        if(!*word)continue;
        size_t len=strlen(word);
        if(len<=MAX_WORD||len>LIVE_WORD_MAX)continue;
        unsigned need[26]={0};bool fits=true;
        for(const char *p=word;*p;p++){
            unsigned ch=(unsigned)(*p-'a');
            if(ch>=26||++need[ch]>available[ch]){fits=false;break;}
        }
        if(!fits)continue;
        for(int c=0;c<COLS&&budget;c++)for(int r=0;r<ROWS&&budget;r++)
            if(longTargetDfs(g,c,r,word,0,&budget))return true;
        if(!budget)return true;
    }
    return false;
}
#endif

bool boardHasWords(const Game *g)
{
    PrefixCache cache = {0};
    char w[12];
    bool used[COLS][ROWS] = {{false}};
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++)
            if (boardIsChainable(g, c, r) && dfsWords(g, c, r, w, 0, 0, used, &cache)) return true;
    WordSearch search = { .left = WORD_SEARCH_NODES, .max = MAX_CHAIN, .cache = &cache };
    extendedWords(g, &search);
    if(search.length || !search.left)return true;
#ifdef WP_LONG_CLASSIC
    return longShelfHasWord(g);
#else
    return false;
#endif
}

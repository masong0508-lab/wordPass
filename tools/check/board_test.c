// Native rule tests: board.c, dict.c and music.c compiled with gcc against the stubs in
// tools/check/stub. Run with `make check` from the repo root (loads data/dict.bin).
// Each scenario prints PASS or FAIL; the exit status is the number of failures.
#include "game.h"
#include "songs.h"
#include "dict_bin.h"
#include "pools_bin.h"
#include "variants_bin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

static int fails;
#define CHECK(name, cond) do { if (cond) printf("PASS %s\n", name); else { printf("FAIL %s (%s) at %s:%d\n", name, #cond, __FILE__, __LINE__); fails++; } } while (0)

static bool quietOk = true;
#define CHECK_QUIET(cond) do { if (!(cond)) quietOk = false; } while (0)

static Game g;

// a board of plain tiles, every one the given letter, no pass, calm fire
static void boardOf(char letter)
{
    memset(&g, 0, sizeof(g));
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++) { g.cell[c][r].state = CELL_TILE; g.cell[c][r].letter = letter - 'a'; }
    strcpy(g.pass, "book"); g.passLen = 4;
    g.heatThreshold = 99; g.burnEvery = 99; g.shelf = 1; g.state = ST_PLAY;
}
static void set(int c, int r, int state, char letter)
{
    g.cell[c][r].state = state; g.cell[c][r].letter = letter ? letter - 'a' : 0;
    g.cell[c][r].yoff = 0; g.cell[c][r].yv = 0; g.cell[c][r].squash = 0; g.cell[c][r].flash = 0;
}
static int st(int c, int r) { return g.cell[c][r].state; }
// "bed" down column 6 so a turn's OUT OF WORDS check has something to find
static void plantWord(void) { set(6, 5, CELL_TILE, 'b'); set(6, 6, CELL_TILE, 'e'); set(6, 7, CELL_TILE, 'd'); }
static int countState(int state)
{
    int n = 0;
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (st(c, r) == state) n++;
    return n;
}

static u8 *loadFile(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s (run from the repo root)\n", path); return NULL; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *buf = malloc(n);
    if (fread(buf, 1, n, f) != (size_t)n) { fclose(f); return NULL; }
    fclose(f);
    return buf;
}

static u8 *slurpFile(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *buf = malloc((size_t)len);
    if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(buf); return NULL; }
    fclose(f);
    *n = (size_t)len;
    return buf;
}

static bool loadDict(const char *path, const char *poolPath, const char *variantPath)
{
    u8 *d = loadFile(path), *p = loadFile(poolPath), *v = loadFile(variantPath);
    if (!d || !p || !v) return false;
    dict_bin = d; variants_bin = v; dictInit();
    pools_bin = p; poolsInit();
    return true;
}

static void holes(void)
{
    boardOf('x');
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) set(c, r, CELL_HOLE, 0);
}

// One sorted WPD3 entry isolates search boundaries from incidental fragments
// in the full dictionary. The caller keeps image alive until dictInit().
static void oneWordImage(u8 image[96], const char *word, int tier)
{
    static const int widths[21] = {0,0,0,4,4,4,4,5,6,7,7,8,8,9,9,10,11,11,12,13,13};
    int length = (int)strlen(word);
    memset(image, 0, 96); memcpy(image, "WPD3", 4);
    image[4 + (length - 3) * 4] = 1;
    for (int bit = 0; bit < length * 5; bit++) {
        unsigned one = ((unsigned)(word[bit / 5] - 'a') >> (4 - bit % 5)) & 1u;
        image[76 + bit / 8] |= (u8)(one << (7 - bit % 8));
    }
    image[76 + widths[length] - 1] |= (u8)(tier - 1);
    CHECK("isolated search dictionary loads", dictSet(image, (size_t)76 + widths[length]));
}

static void cohesionSearchTests(void)
{
    S.library = LIB_FULL; S.spelling = SPELL_BOTH;
    u8 hc[MAX_CHAIN], hr[MAX_CHAIN];
    holes();
    set(0, 0, CELL_SECRET, 'c'); set(0, 1, CELL_TILE, 'a'); set(0, 2, CELL_TILE, 't');
    Game before = g;
    int n = boardHintChain(&g, hc, hr, MAX_CHAIN);
    CHECK("a revealed diamond can begin the CAT hint", n == 3 && hc[0] == 0 && hr[0] == 0 && hr[2] == 2 && boardHasWords(&g));
    CHECK("diamond hint lookup does not alter the shelf", !memcmp(&g, &before, sizeof g));
    for (int i = 0; i < n; i++) boardTryAddToChain(&g, hc[i], hr[i]);
    CHECK("the diamond hint submits for points and keeps its diamond", boardSubmit(&g) > 0 && st(0, 0) == CELL_SECRET);

    holes();
    for (int r = 0; r < 6; r++) set(0, r, CELL_TILE, "rhythm"[r]);
    set(6, 7, CELL_TILE, 'x');
    before = g;
    n = boardHintChain(&g, hc, hr, MAX_CHAIN);
    CHECK("RHYTHM-only shelf has a usable six-gem hint", boardHasWords(&g) && n == 6 && hc[0] == 0 && hr[0] == 0 && hr[5] == 5);
    CHECK("a short hint buffer cannot receive a longer path", boardHintChain(&g, hc, hr, 5) == 0 && !memcmp(&g, &before, sizeof g));
    g.shuffles = 1;
    CHECK("an unrelated peel does not lose or reshuffle a RHYTHM-only shelf", boardPeel(&g, 6, 7) == 1 && g.fail == FAIL_NONE && g.shuffles == 1 && !g.shuffled && g.cell[0][0].letter == 'r' - 'a');

    // The fallback must still honor the library setting, even when the only
    // playable word is rare and too short to exercise a long common path.
    holes();
    for (int r = 0; r < 3; r++) set(0, r, CELL_TILE, "zax"[r]);
    n = boardHintChain(&g, hc, hr, MAX_CHAIN);
    CHECK("FULL offers the only accepted rare word", dictLookup("zax", 3) == 2 && n == 3 && boardHasWords(&g));
    for (int r = 0; r < 6; r++) set(6, r, CELL_TILE, "rhythm"[r]);
    n = boardHintChain(&g, hc, hr, MAX_CHAIN);
    CHECK("long common hint wins over an earlier rare fallback", n == 6 && hc[0] == 6 && hr[5] == 5);
    for (int r = 0; r < 6; r++) set(6, r, CELL_HOLE, 0);
    S.library = LIB_COMMON;
    CHECK("COMMON neither hints nor keeps a rare-only shelf alive", boardHintChain(&g, hc, hr, MAX_CHAIN) == 0 && !boardHasWords(&g));
    S.library = LIB_FULL;

    u8 image[96];
    const char *longWord = "abcdefghijklmnopqrst";
    oneWordImage(image, longWord, 1);
    holes();
    for (int i = 0; i < MAX_CHAIN; i++) {
        int c = i / ROWS, r = c & 1 ? ROWS - 1 - i % ROWS : i % ROWS;
        // Q as a revealed pass letter is one letter, unlike an ordinary Qu.
        set(c, r, longWord[i] == 'q' ? CELL_SECRET : CELL_TILE, longWord[i]);
    }
    before = g;
    n = boardHintChain(&g, hc, hr, MAX_CHAIN + 5);
    bool valid = n == MAX_CHAIN;
    for (int i = 0; i < n; i++) valid = valid && g.cell[hc[i]][hr[i]].letter == (u8)(longWord[i] - 'a');
    CHECK("fallback reaches MAX_CHAIN/MAX_WORD without truncation or mutation", valid && boardHasWords(&g) && !memcmp(&g, &before, sizeof g));
    set(2, 0, CELL_TILE, 'q');
    CHECK("ordinary Qu cannot overflow the twenty-letter dictionary bound", !boardHasWords(&g) && boardHintChain(&g, hc, hr, MAX_CHAIN) == 0);

    // Every A prefix is plausible, but no B exists. A complete unbounded DFS
    // would explode; budget exhaustion must conservatively preserve the shelf
    // and must never manufacture a hint. Searches also consume no board RNG.
    oneWordImage(image, "aaaaaaaaaaaaaaaaaaab", 1);
    boardOf('a'); before = g;
    boardSeed(123); boardBagReset(); int next = boardRandomLetter();
    boardSeed(123); boardBagReset();
    CHECK("adversarial prefix search is bounded without declaring a false loss", boardHasWords(&g) && boardHintChain(&g, hc, hr, MAX_CHAIN) == 0);
    CHECK("bounded fallback preserves the board and random stream", !memcmp(&g, &before, sizeof g) && boardRandomLetter() == next);
    dictInit();
}

static void clueInferenceTests(void)
{
    boardOf('x'); plantWord();
    int nc[6], nr[6], n = boardNeighbors(2, 3, nc, nr);
    for (int i = 0; i < n; i++) set(nc[i], nr[i], CELL_HOLE, 0);
    set(1, 2, CELL_SECRET, 'b'); g.found[0] = 1;
    set(2, 2, CELL_TILE, 'a'); set(2, 4, CELL_TILE, 't');
    int remaining = -1, covered = -1;
    CHECK("an unsurveyed gem has no deduction", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_NO_DATA);
    CHECK("invalid clue coordinates are rejected safely", boardClueInference(&g, -1, 3, &remaining, &covered) == CLUE_NO_DATA && remaining == 0 && covered == 0);

    g.wordClue[2][3] = 2; // visible one; the neighboring revealed diamond already satisfies it
    Game before = g;
    CHECK("satisfied clue marks two remaining neighbors safe", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_SAFE && remaining == 0 && covered == 2);
    CHECK("deduction does not mutate the board", !memcmp(&g, &before, sizeof g));
    g.wordClue[2][3] = 3; // two nearby, one found; one of two covered remains
    CHECK("partly resolved clue makes no unsupported promise", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_UNDECIDED && remaining == 1 && covered == 2);
    g.wordClue[2][3] = 4; // three nearby, one found; both covered must be letters
    CHECK("fully forced clue marks both covered neighbors as password letters", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_PASS && remaining == 2 && covered == 2);
    g.back[2][2] = 6; g.back[2][4] = 5; // deliberately contradict the visible clue
    CHECK("covered back-layer secrets never influence word-clue deductions", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_PASS && remaining == 2 && covered == 2);
    set(2, 2, CELL_BURN, 'a');
    CHECK("a burning covered neighbor still counts as unknown, not as a found letter", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_PASS && remaining == 2 && covered == 2);
    g.wordClue[2][3] = 8;
    CHECK("a corrupt or impossible clue cannot create false certainty", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_NO_DATA);

    // An exposed hole publishes its own number; it must work without a word clue.
    set(2, 3, CELL_HOLE, 0); g.wordClue[2][3] = 0;
    g.back[1][2] = 1; g.back[2][2] = 0; g.back[2][4] = 2;
    CHECK("an opened hole offers the same visible deduction rule", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_UNDECIDED && remaining == 1 && covered == 2);
    set(2, 2, CELL_HOLE, 0); set(2, 4, CELL_HOLE, 0); g.back[2][4] = 0;
    CHECK("an already explored ring has no action to mark", boardClueInference(&g, 2, 3, &remaining, &covered) == CLUE_UNDECIDED && remaining == 0 && covered == 0);
}

// A SELECT scan must use only the numbered evidence a human can see, and
// must never alter heat, moves, word-hint stock or the hidden back layer.
static void clueNavigationTests(void)
{
    boardOf('x'); plantWord();
    int c = -2, r = -2;
    CHECK("clue navigation has nothing to target before words or peels",
          boardNextUsefulClue(&g, 0, 0, &c, &r) == CLUE_NO_DATA && c == -1 && r == -1);

    g.wordClue[2][2] = 7;  // a visible six: all six still-covered neighbors hide a pass letter
    g.wordClue[5][4] = 1;  // a visible zero: all covered neighbors are password-safe
    Game before = g;
    CHECK("PEEK SELECT moves to next safe, still-covered clue",
          boardNextUsefulClue(&g, 2, 2, &c, &r) == CLUE_SAFE && c == 5 && r == 4);
    CHECK("PEEK SELECT wraps from safe to forced-pass clue",
          boardNextUsefulClue(&g, 5, 4, &c, &r) == CLUE_PASS && c == 2 && r == 2);
    CHECK("invalid prior coordinate starts a deterministic board scan",
          boardNextUsefulClue(&g, -3, ROWS + 2, &c, &r) == CLUE_PASS && c == 2 && r == 2);
    CHECK("clue navigation makes no mutation or resource charge", !memcmp(&g, &before, sizeof g));
    g.wordClue[5][4] = 0;
    g.wordClue[4][4] = 4; // one uncertain clue after the single forced one
    CHECK("one decisive clue cannot trap repeated SELECT away from other evidence",
          boardNextUsefulClue(&g, 2, 2, &c, &r) == CLUE_UNDECIDED && c == 4 && r == 4);
    CHECK("after an unresolved clue, navigation cycles back to the forced clue",
          boardNextUsefulClue(&g, 4, 4, &c, &r) == CLUE_PASS && c == 2 && r == 2);
    g.wordClue[4][4] = 0;
    CHECK("a single actionable clue can still be reselected",
          boardNextUsefulClue(&g, 2, 2, &c, &r) == CLUE_PASS && c == 2 && r == 2);
    g.wordClue[5][4] = 1;

    // An unopened back cell cannot influence a published word clue.
    g.back[2][3] = 4;
    CHECK("clue locator never reads a hidden pass position",
          boardNextUsefulClue(&g, 5, 4, &c, &r) == CLUE_PASS && c == 2 && r == 2);
    g.back[2][3] = 0;
    g.wordClue[2][2] = 8; // corrupt (more than six adjacent locations)
    CHECK("invalid clue cannot be suggested as certain",
          boardNextUsefulClue(&g, 5, 4, &c, &r) == CLUE_SAFE && c == 5 && r == 4);
    g.wordClue[5][4] = 0;
    g.wordClue[2][2] = 4; // three among six: information, but no forced peel
    CHECK("when no forced clue exists, PEEK SELECT still finds a useful number",
          boardNextUsefulClue(&g, 5, 4, &c, &r) == CLUE_UNDECIDED && c == 2 && r == 2);
    g.wordClue[2][2] = 0;
    CHECK("without visible clues no cursor target can be manufactured",
          boardNextUsefulClue(&g, 2, 2, &c, &r) == CLUE_NO_DATA && c == -1 && r == -1);

    // A nearby burning tile is never presented as an actionable safe peel.
    g.wordClue[2][2] = 1;
    int nc[6], nr[6], n = boardNeighbors(2, 2, nc, nr);
    for (int i = 0; i < n; i++) set(nc[i], nr[i], CELL_BURN, 'x');
    CHECK("clue scan skips rings with no peelable non-burning tile",
          boardNextUsefulClue(&g, 0, 0, &c, &r) == CLUE_NO_DATA && c == -1 && r == -1);
}

static void wordClueTests(void)
{
    boardOf('x'); plantWord();
    strcpy(g.pass, "books"); g.passLen = 5;
    set(2, 1, CELL_TILE, 'c'); set(2, 2, CELL_TILE, 'a'); set(2, 3, CELL_TILE, 't');
    g.back[1][2] = 1; set(1, 2, CELL_SECRET, 'b'); g.found[0] = 1;
    g.back[2][4] = 2; g.back[3][3] = 3;
    g.back[3][4] = 4;                // not a neighbor in this even column
    g.back[2][3] = 5;                // the surveyed center is excluded
    u8 back[COLS][ROWS]; memcpy(back, g.back, sizeof back);
    for (int r = 1; r <= 3; r++) boardTryAddToChain(&g, 2, r);
    int points = boardChainScore(&g), gained = boardSubmit(&g), known = 0;
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (g.wordClue[c][r]) known++;
    CHECK("accepted word surveys only its tail and counts fixed hex neighbors", gained == points && points > 0 && known == 1 && g.wordClue[2][3] == 4 && g.wordClueC == 2 && g.wordClueR == 3);
    CHECK("survey includes a found diamond, excludes its center, and does not reveal letters", boardBackNumber(&g, 2, 3) == 3 && !memcmp(back, g.back, sizeof back) && g.found[0] && !g.found[4] && st(2, 3) == CELL_TILE);
    CHECK("word clue adds no turn, heat, peel, or score charge", g.turn == 1 && g.heat == boardHeatFor(3) && g.peels == 0 && g.score == points && g.fail == FAIL_NONE);
    CHECK("refill and a later peel keep the clue at its surveyed coordinate", boardPeel(&g, 4, 7) == 1 && g.wordClue[2][3] == 4 && !g.wordClue[2][2] && !g.wordClue[2][4] && !memcmp(back, g.back, sizeof back));

    // Same word, a new endpoint, and a diamond tail. A known zero must be
    // distinguishable from no survey, and repeating still updates the focus.
    strcpy(g.pass, "bookst"); g.passLen = 6; g.back[5][2] = 6; g.found[5] = 1;
    set(5, 0, CELL_TILE, 'c'); set(5, 1, CELL_TILE, 'a'); set(5, 2, CELL_SECRET, 't');
    for (int r = 0; r < 3; r++) boardTryAddToChain(&g, 5, r);
    CHECK("repeat word with a diamond tail earns a known-zero clue and new focus", boardSubmit(&g) > 0 && g.lastWordRepeat && g.wordClue[5][2] == 1 && g.wordClueC == 5 && g.wordClueR == 2 && g.wordClue[2][3] == 4 && st(5, 2) == CELL_SECRET);
    set(4, 0, CELL_TILE, 'x'); set(4, 1, CELL_TILE, 'x'); set(4, 2, CELL_TILE, 'x');
    for (int r = 0; r < 3; r++) boardTryAddToChain(&g, 4, r);
    Game before = g;
    CHECK("rejected word changes neither clues, focus, nor resources", boardSubmit(&g) == 0 && !memcmp(&g, &before, sizeof g));
    boardClearChain(&g); boardTryAddToChain(&g, 4, 0); boardTryAddToChain(&g, 4, 1); before = g;
    CHECK("a two-gem rejection cannot earn a clue", boardSubmit(&g) == 0 && !memcmp(&g, &before, sizeof g));
    boardNewShelf(&g); known = 0;
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) known += g.wordClue[c][r];
    CHECK("new shelf clears surveyed clues and focus", known == 0 && !g.wordClueC && !g.wordClueR);
}

// Independent bit-at-a-time WPD3 fixtures exercise the prefix masks across
// every record width. Each total length has its own first letter, so a prefix
// in one group must not accidentally match a different length's table.
static void prefixTests(void)
{
    static const int widths[21] = {0,0,0,4,4,4,4,5,6,7,7,8,8,9,9,10,11,11,12,13,13};
    u8 image[1024] = {0};
    char words[21][4][WORD_BUF];
    memcpy(image, "WPD3", 4);
    size_t offset = 76;
    for (int length = 3; length <= MAX_WORD; length++) {
        image[4 + (length - 3) * 4] = 4;
        for (int w = 0; w < 4; w++) {
            char *word = words[length][w];
            memset(word, 'a', (size_t)length); word[length] = 0;
            word[0] = (char)('a' + length - 3);
            if (w == 1) word[length - 1] = 'z';
            if (w == 2) word[1] = 'z';
            if (w == 3) memset(word + 1, 'z', (size_t)length - 1);
            for (int bit = 0; bit < length * 5; bit++) {
                unsigned one = ((unsigned)(word[bit / 5] - 'a') >> (4 - bit % 5)) & 1u;
                image[offset + (size_t)bit / 8] |= (u8)(one << (7 - bit % 8));
            }
            image[offset + widths[length] - 1] |= (u8)(w & 1);
            offset += widths[length];
        }
    }
    CHECK("prefix fixture loads all 18 WPD3 record lengths", dictSet(image, offset));
    bool all = true, bounds = true, tiers = true;
    for (int length = 3; length <= MAX_WORD; length++) {
        for (int w = 0; w < 4; w++) {
            const char *word = words[length][w];
            tiers = tiers && dictLookup(word, length) == 1 + (w & 1);
            for (int prefix = 1; prefix <= length; prefix++) {
                all = all && dictHasPrefix(word, prefix, length, length) &&
                      dictHasPrefix(word, prefix, 3, MAX_WORD);
            }
            char upper[WORD_BUF];
            for (int i = 0; i <= length; i++) upper[i] = word[i] ? (char)(word[i] - 'a' + 'A') : 0;
            all = all && dictHasPrefix(upper, length, length, length);
        }
        int other = length == MAX_WORD ? length - 1 : length + 1;
        char absent[3] = {words[length][0][0], 'b', 0};
        bounds = bounds && !dictHasPrefix(words[length][0], 1, other, other) &&
                 !dictHasPrefix(absent, 2, 3, MAX_WORD) &&
                 !dictHasPrefix(words[length][0], length, 3, length - 1);
    }
    CHECK("WPD3 prefixes preserve every bit boundary, full word, case and tier", all && tiers);
    CHECK("WPD3 prefix search excludes absent prefixes and unreachable lengths", bounds);
    // Independently repack each fixture into the minimal width. Compare all
    // lookups, prefix lengths, tiers and sampled keys with the canonical table.
    u8 compact[1024]={0};memcpy(compact,image,76);memcpy(compact,"WPC3",4);
    size_t src=76,dst=76;
    for(int length=3;length<=MAX_WORD;length++){
        size_t width=(size_t)widths[length],tight=(size_t)(5*length+8)/8;
        for(int w=0;w<4;w++){
            memcpy(compact+dst,image+src,tight);
            compact[dst+tight-1]=(compact[dst+tight-1]&0xfeu)|(image[src+width-1]&1u);
            src+=width;dst+=tight;
        }
    }
    CHECK("compact fixture uses fewer bytes and rejects truncation",
          dst<offset&&!dictSet(compact,dst-1)&&dictSet(compact,dst));
    all=tiers=bounds=true;
    for(int length=3;length<=MAX_WORD;length++){
        for(int w=0;w<4;w++){
            const char *word=words[length][w];char sampled[MAX_WORD+1];
            tiers=tiers&&dictLookup(word,length)==1+(w&1);
            all=all&&dictSampleWord(length,(u32)w,sampled)&&!strcmp(sampled,word);
            for(int prefix=1;prefix<=length;prefix++)
                all=all&&dictHasPrefix(word,prefix,length,length)&&dictHasPrefix(word,prefix,3,MAX_WORD);
        }
        char absent[3]={words[length][0][0],'b',0};
        bounds=bounds&&!dictHasPrefix(absent,2,3,MAX_WORD);
    }
    CHECK("WPC3 preserves exact tiers, full keys, prefix pruning and target sampling",all&&tiers&&bounds);
    CHECK("prefix arguments clamp valid ranges and reject invalid inputs",
          dictHasPrefix(words[3][0], 1, -10, 99) &&
          !dictHasPrefix(NULL, 1, 3, 5) && !dictHasPrefix("a", 0, 3, 5) &&
          !dictHasPrefix("a", -1, 3, 5) && !dictHasPrefix("a", MAX_WORD + 1, 3, MAX_WORD) &&
          !dictHasPrefix("?", 1, 3, 5) && !dictHasPrefix("a", 1, 9, 5));
    // The historical dead-board search may reach six letters when its last
    // tile is Qu. A dictionary containing only this synthetic word isolates
    // that edge from unrelated short words on a normal English board.
    memset(image, 0, sizeof image); memcpy(image, "WPD3", 4);
    image[4 + (6 - 3) * 4] = 1;
    const char *quWord = "abbbqu";
    for (int bit = 0; bit < 30; bit++) {
        unsigned one = ((unsigned)(quWord[bit / 5] - 'a') >> (4 - bit % 5)) & 1u;
        image[76 + bit / 8] |= (u8)(one << (7 - bit % 8));
    }
    CHECK("isolated six-letter Qu fixture loads", dictSet(image, 80));
    boardOf('x');
    for (int r = 0; r < 5; r++) set(3, r, CELL_TILE, "abbbq"[r]);
    u8 cols[5], rows[5];
    Game before = g;
    int found = boardHintChain(&g, cols, rows, 5);
    CHECK("prefix pruning retains the final-Qu six-letter path in five gems",
          boardHasWords(&g) && found == 5 && cols[0] == 3 && rows[0] == 0 && rows[4] == 4);
    CHECK("word and hint searches leave the board unchanged", !memcmp(&g, &before, sizeof g));
    CHECK("a closed dictionary has no prefixes", !dictSet(NULL, 0) && !dictHasPrefix("a", 1, 3, 20));
    dictInit();
    CHECK("restoring the built-in dictionary restores prefixes and tiers",
          dictHasPrefix("book", 4, 4, 4) && dictLookup("zax", 3) == 2);
}

// ---- music: the sequencer is compiled in and the stubs keep what it sent to each channel
extern int stubHz[32], stubVol[32], stubDuty[32], stubPan[32], stubWrites, stubRedundant;
static MusicDbg mdbg(void) { MusicDbg d; musicDebug(&d); return d; }
static void mrun(int n) { for (int i = 0; i < n; i++) musicTick(&g); }

// One recorded sequencer step: what had been sent to the hardware on the frame the step was sequenced
typedef struct { int hz[8], vol[8], duty[8], pulsePan, tempo, section, step; } Snap;
// Run the sequencer until n more steps were sequenced and record each one. word = 1 keeps the words coming
// (musicWord before every bar line, so bass and drums stay in); word = 2 puts out the flame on row 5 after step 16.
static void capture(Snap *out, int n, int word)
{
    int got = 0, prev = mdbg().step;
    for (int f = 0; got < n && f < n * 16 + 400; f++) {
        musicTick(&g);
        MusicDbg d = mdbg();
        if (d.step == prev) continue;
        prev = d.step;
        Snap *s = &out[got];
        for (int v = 0; v < 8; v++) { s->hz[v] = d.hz[v]; s->vol[v] = d.vol[v]; s->duty[v] = d.duty[v]; }
        s->pulsePan = stubPan[1]; s->tempo = d.tempo; s->section = d.section; s->step = d.step;
        if (word == 1 && got % 16 == 15) musicWord(7, 0, false);
        if (word == 2 && got == 16) g.cell[3][5].state = CELL_TILE;
        got++;
    }
}


// ---- the reference tune: the sequencer's original fixed tune expressed as a Song. The engine tests below
// (envelopes, drum levels, the mixes, effects, fanfare, fail stingers) run on it, so a refactor of the engine cannot
// slip through; the real songs get their own tests (songTests). LEGACY_MIN is the same tune in minor with the
// harmonic-minor V chord.
#define LH(a) a
static const Song LEGACY = {
    "legacy", SR_CLASSIC, 60, MODE_MAJOR, 0,
    8, 1, 100, 0,
    60, 50, 36,
    54, 46, 30, 24,
    2400, 7000, 16000, 12000,
    40, { 2, 4 },
    { 0, 2, 4, 7 },
    { 1, 6, 4, 5 }, { 6, 4, 1, 5 },
    { { 0, BASS_REST, 0, BASS_REST, 7, BASS_REST, 0, BASS_REST, 0, BASS_REST, 12, BASS_REST, 7, BASS_REST, 0, BASS_REST },
      { 0, BASS_REST, 0, BASS_REST, 7, BASS_REST, 0, BASS_REST, 0, BASS_REST, 12, BASS_REST, 10, BASS_REST, 7, BASS_REST } },
    0x0101,
    { 1,0,3,0, 5,0,3,0, 6,0,5,0, 0,0,3,0,
      1,0,3,0, 5,0,8,0, 7,0,5,0, 0,0,99,0,
      6,0,8,0, 9,0,8,0, 6,0,5,0, 4,0,5,0,
      3,0,2,0, 7,0,0,0, 5,0,2,0, 7,0,99,0 },
    { 6,0,8,0, 10,0,8,0, 6,0,5,0, 0,0,3,0,
      4,0,6,0, 8,0,9,0, 8,0,6,0, 0,0,99,0,
      5,0,3,0, 1,0,3,0, 5,0,6,0, 8,0,6,0,
      5,0,4,0, 2,0,0,0, 7,0,0,0, 9,0,99,0 },
    {
        { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
          { 0,0,16,0, 0,0,16,0, 0,0,16,0, 0,0,16,0 }, 0 },
        { { 0x0101, 0x0101, 0x0101, 0x0101 }, { 0x1010, 0x1010, 0x1010, 0x1010 }, { 0, 0x4000, 0, 0x4000 }, { 0, 0, 0, 0 },
          { 0,0,16,0, 0,0,16,0, 0,0,16,0, 0,0,16,0 }, 0 },
        { { 0x0101, 0x0101, 0x0101, 0x0101 }, { 0x1010, 0x1010, 0x1010, 0x1010 }, { 0, 0x4000, 0, 0x4000 }, { 1, 0, 0, 0 },
          { 16,8,12,8, 16,8,12,8, 16,8,12,8, 16,8,12,8 }, 1 },
    },
    { { 12, 50, 3, 64, 44, 3, 10, 96, 8 }, { 12, 12, 0, 26, 14, 2, 0, 0, 8 }, { 25, 25, 0, 64, 48, 4, 0, 0, 6 }, { 37, 50, 0, 0, 0, 0, 0, 0, 2 } },
};
static Song LEGACY_MIN;

static void musicTests(void)
{
    u16 nhz[128];
    musicBuildNotes(nhz);
    boardOf('a'); g.passLen = 0;
    memset(&S, 0, sizeof(S)); S.music = 1;
    LEGACY_MIN = LEGACY; LEGACY_MIN.mode = MODE_MINOR; LEGACY_MIN.harm = 1;
    musicInit();
    CHECK("the title boots on the menu song", mdbg().song == musicSongFor(1, false, 0, false, FIRE_NORMAL) || mdbg().role == SR_MENU);
    musicForceSong(&LEGACY);

    // the voices sit where the spec puts them in the stereo field
    static const int PAN[8] = { 64, 64, 64, 72, 24, 70, 60, 92 };
    bool pans = true;
    for (int v = 0; v < 8; v++) if (stubPan[v] != PAN[v]) pans = false;
    CHECK("stereo: hook 64 pulse 64 bass 64 pad 72 alarm 24 chime 70 drum 60 noise2 92", pans);
    CHECK("no sequenced step yet reads 255", mdbg().step == 255);

    // the hook's envelope: instant onset at 64 on a 12.5% pulse, 50% after three frames, settles at 44, vibrato after ten
    {
        musicNewShelf(1, false);
        int f = 0;
        while (mdbg().step != 16 && f++ < 400) musicTick(&g);
        MusicDbg d = mdbg();
        CHECK("the hook enters on step 16, visible on the frame its note is sent (C5, vol 64, 12.5% duty)", f < 400 && d.hz[0] == nhz[72] && d.vol[0] == 64 && d.duty[0] == DutyCycle_12);
        int base = d.hz[0], vol3 = 0, duty3 = -1, vol7 = 0, vibMin = 9999, vibMax = 0, early = 1;
        for (int i = 1; i <= 15; i++) {
            musicTick(&g); d = mdbg();
            if (i == 3) { vol3 = d.vol[0]; duty3 = d.duty[0]; }
            if (i == 7) vol7 = d.vol[0];
            if (i < 10 && d.hz[0] != base) early = 0;
            if (i >= 10) { if (d.hz[0] < vibMin) vibMin = d.hz[0]; if (d.hz[0] > vibMax) vibMax = d.hz[0]; }
        }
        CHECK("hook decays 3 per frame and settles at 44", vol3 == 55 && vol7 == 44);
        CHECK("hook duty goes 12.5% -> 50% after three frames", duty3 == DutyCycle_50);
        CHECK("hook vibrato starts after ten frames and stays within 1/96 of the note", early && vibMin < base && vibMax > base && vibMax <= base + base / 96 && vibMin >= base - base / 96);
    }

    // sound effects: priorities, pitch rules, the mirror
    {
        musicNewShelf(1, false);
        mrun(200);
        int c0 = mdbg().sfxCount;
        musicSfx(SFX_SCORCH, 0);
        musicSfx(SFX_TAP, 3);
        MusicDbg d = mdbg();
        CHECK("a priority 1 tap does not cut a running scorch (prio 3)", d.sfxCount == c0 + 1 && d.lastSfx == SFX_SCORCH);
        mrun(1); d = mdbg();
        CHECK("scorch: noise burst at vol 72 and the chime on C5+18 duty 50", d.vol[7] == 72 && d.hz[5] == nhz[60 + 18] && d.duty[5] == DutyCycle_50);
        mrun(40);
        d = mdbg();
        CHECK("scorch ends: both effect voices fall silent", d.vol[7] == 0 && d.vol[5] == 0);
        int pitch[4] = { 1, 5, 12, 0 }, want[4] = { 72, 81, 93, 72 };
        bool tap = true;
        for (int i = 0; i < 4; i++) {
            musicSfx(SFX_TAP, pitch[i]); mrun(1);
            if (mdbg().hz[5] != nhz[want[i]] || mdbg().vol[5] != 36) tap = false;
            mrun(30);
        }
        CHECK("TAP climbs the pentatonic by chain length and clamps at ten", tap);
        musicSfx(SFX_UNTAP, 0); mrun(1);
        CHECK("UNTAP uses the same rule (minimum 1), softer and shorter", mdbg().hz[5] == nhz[72] && mdbg().vol[5] == 26);
        mrun(30);
        c0 = mdbg().sfxCount;
        musicSfx(SFX_INVALID, 0); mrun(1);
        CHECK("INVALID: C#5 pair at 60", mdbg().hz[5] == nhz[73] && mdbg().vol[5] == 60);
        musicSfx(SFX_PEEL, 0);
        CHECK("an equal priority replaces a running effect", mdbg().sfxCount == c0 + 2 && mdbg().lastSfx == SFX_PEEL);
        mrun(1);
        CHECK("PEEL: 3 frame noise rush from 32000 Hz and a one frame click", mdbg().hz[7] == 32000 && mdbg().vol[7] == 56 && mdbg().hz[5] == nhz[96] && mdbg().vol[5] == 40);
        mrun(1);
        CHECK("PEEL noise falls 6000 Hz per frame with a tapered tail", mdbg().hz[7] == 26000 && mdbg().vol[7] == 42);
        mrun(30);
        musicSfx(SFX_IGNITE, 0); musicSfx(SFX_FIRESTEP, 0);
        CHECK("a firestep (prio 2) does not cut an ignite (prio 3)", mdbg().lastSfx == SFX_IGNITE);
        mrun(1);
        CHECK("IGNITE: 1500 Hz rising 1300 per frame at vol 50", mdbg().hz[7] == 1500 && mdbg().vol[7] == 50);
        mrun(1);
        CHECK("IGNITE keeps rising with a controlled decay", mdbg().hz[7] == 2800 && mdbg().vol[7] == 46);
        mrun(30);
        c0 = mdbg().sfxCount;
        musicSfx(-1, 0); musicSfx(SFX_COUNT, 0);
        CHECK("an out-of-range effect id is ignored", mdbg().sfxCount == c0);
    }

    // composition: A A B A form, the harmonic-minor fifth, the groove, the bass riff, the pad, the pulse, the alarm, the tempo
    {
        Snap sn[64 * 8];
        musicNewShelf(1, false);
        capture(sn, 64 * 8, 0);
        bool form = true;
        static const int want[8] = { 0, 0, 1, 0, 0, 0, 1, 0 };
        for (int l = 0; l < 8; l++) if (sn[l * 64].section != want[l] || sn[l * 64].step != 0) form = false;
        CHECK("the tune is A A B A: the B section is the third of every four loops", form);
        CHECK("section A's hook: bar 3 climbs to degree 9 and bar 4 ends on the tonic (C5 at step 48 is degree 3)", sn[32].hz[0] == nhz[81] && sn[36].hz[0] == nhz[60 + 14 + 12] && sn[48].hz[0] == nhz[76]);
        CHECK("section B opens on degree 6 and reaches degree 10", sn[64 * 2].hz[0] == nhz[81] && sn[64 * 2 + 4].hz[0] == nhz[88]);

        musicForceSong(&LEGACY_MIN);                              // the minor key, harmonic on the fifth chord
        musicNewShelf(1, true);
        capture(sn, 64 * 3, 0);
        CHECK("minor: degree 7 over the vi chord is the natural 7th (Bb5), over the V chord the raised one (B5)",
              sn[24].hz[0] == nhz[60 + 10 + 12] && sn[52].hz[0] == nhz[60 + 11 + 12]);
        CHECK("minor: the B section's last bar also raises its degree 7 (step 56 of loop 2)", sn[64 * 2 + 56].hz[0] == nhz[60 + 11 + 12]);
        CHECK("the pulse arpeggio over the V chord uses the raised 7th (G, B, D, G in minor)", sn[49].hz[1] == nhz[71]);

        musicForceSong(&LEGACY);
        musicNewShelf(1, false);
        capture(sn, 128, 0);
        CHECK("pulse: a plucked arpeggio C E G C that ping-pongs 44 / 84", sn[0].hz[1] == nhz[60] && sn[1].hz[1] == nhz[64] && sn[2].hz[1] == nhz[67] && sn[3].hz[1] == nhz[72] &&
              sn[0].pulsePan == 44 && sn[1].pulsePan == 84 && sn[2].pulsePan == 44 && sn[0].vol[1] == 26 && sn[0].duty[1] == DutyCycle_12);
        CHECK("pad: an octave under the lead, a third above the chord root (C5 over the vi chord at step 16), duty 37.5% then 50% every four steps", sn[16].hz[3] == nhz[72] && sn[16].duty[3] == DutyCycle_37 && sn[20].duty[3] == DutyCycle_50 && sn[24].duty[3] == DutyCycle_37);
        {
            bool lone = true;                      // the first bar of a shelf is bass and pulse only
            for (int i = 0; i < 16; i++) if (sn[i].vol[0] || sn[i].vol[3] || sn[i].vol[6] || sn[i].vol[7] || sn[i].vol[4]) lone = false;
            CHECK("pickup bar: only the bass riff and the pulse play in the first bar of a shelf", lone && sn[0].vol[2] == 64 && sn[0].vol[1] == 26 && sn[16].vol[0] == 64);
        }

        // drums by level (the second loop: the first one opens with the pickup bar)
        Snap *q = sn + 64;
        musicNewShelf(1, false); musicWord(3, 0, false);
        capture(sn, 128, 0);
        bool l1 = true, l1noise = true;
        for (int i = 0; i < 64; i++) {
            if (q[i].vol[6] != 0) l1 = false;
            bool wantHat = (i % 16) % 4 == 2;
            if ((q[i].vol[7] == 16 && q[i].hz[7] == 16000) != wantHat || (q[i].vol[7] && !wantHat)) l1noise = false;
        }
        CHECK("drum level 1: closed hats on steps 2, 6, 10, 14 (vol 16, 16000 Hz), no kick or snare", l1 && l1noise);
        musicNewShelf(1, false); musicWord(5, 0, false);
        capture(sn, 128, 0);
        CHECK("drum level 2: kick on 0 and 8 (2400 Hz, vol 54), snare on 4 and 12 (7000 Hz, vol 46), ghost kick vol 30 on step 14 of bars 2 and 4",
              q[0].vol[6] == 54 && q[0].hz[6] == 2400 && q[8].vol[6] == 54 && q[4].vol[6] == 46 && q[4].hz[6] == 7000 && q[12].vol[6] == 46 &&
              q[14].vol[6] == 0 && q[16 + 14].vol[6] == 30 && q[32 + 14].vol[6] == 0 && q[48 + 14].vol[6] == 30 && q[2].vol[6] == 0);
        musicNewShelf(1, false); musicWord(7, 0, false);
        capture(sn, 128, 0);
        bool acc = true, fill = true, quiet = true;
        for (int i = 1; i < 64; i++) {
            static const int A[4] = { 16, 8, 12, 8 };
            if (q[i].vol[7] != A[i & 3] || q[i].hz[7] != 16000) acc = false;
            if (q[i].vol[7] > 16) quiet = false;
        }
        static const int F[4] = { 30, 36, 42, 50 };
        for (int i = 60; i < 64; i++) if (q[i].vol[6] != F[i - 60] || q[i].hz[6] != 7000) fill = false;
        CHECK("drum level 3: sixteenth hats with accents 16 8 12 8, an open hat (12000 Hz, vol 24) on step 0, closed hats never above 16", acc && quiet && q[0].vol[7] == 24 && q[0].hz[7] == 12000);
        CHECK("drum level 3: the bar-4 fill is a snare on every sixteenth at 30, 36, 42, 50", fill && q[56].vol[6] == 54 && q[52].vol[6] == 46);

        // bass riff (words keep arriving so the bass stays in)
        musicNewShelf(1, false); musicWord(7, 0, false);
        capture(sn, 128, 1);
        CHECK("bass riff: root, root, fifth, root / root, octave, fifth on the 8ths; 64 on beats 1 and 3, softer between",
              q[0].hz[2] == nhz[48] && q[0].vol[2] == 64 && q[2].hz[2] == nhz[48] && q[2].vol[2] == 49 && q[4].hz[2] == nhz[55] && q[10].hz[2] == nhz[60] && q[8].vol[2] == 64 && q[12].hz[2] == nhz[55]);
        CHECK("bass riff: bar 4 (over the V chord) ends 0, 12, 10, 7 above the root", q[48 + 10].hz[2] == nhz[55 + 12] && q[48 + 12].hz[2] == nhz[55 + 10] && q[48 + 14].hz[2] == nhz[55 + 7]);

        // the alarm
        static const int lows[6] = { 1, 3, 5, 6, 4, 7 }, blips[6] = { 8, 16, 32, 64, 32, 64 }, vols[6] = { 33, 43, 53, 58, 48, 60 };
        bool alarm = true;
        for (int k = 0; k < 6; k++) {
            g.cell[3][lows[k]].state = CELL_BURN;
            musicNewShelf(1, false);
            capture(sn, 128, 0);
            int n = 0;
            for (int i = 0; i < 64; i++) if (q[i].vol[4]) { n++; if (q[i].vol[4] != vols[k] || q[i].duty[4] != DutyCycle_12) alarm = false; }
            if (n != blips[k]) alarm = false;
            g.cell[3][lows[k]].state = CELL_TILE;
        }
        CHECK("alarm: a blip every 8 / 4 / 2 / 1 steps by the lowest flame, louder as it falls, 12.5% duty (vol min(60, 28 + 5 * row))", alarm);
        g.cell[3][1].state = CELL_BURN;
        musicNewShelf(1, false);
        capture(sn, 25, 0);
        CHECK("alarm: the first blip (step 16, after the pickup bar) is rootNote+13+2*row and the next is six semitones higher", sn[16].hz[4] == nhz[60 + 13 + 2] && sn[24].hz[4] == nhz[60 + 13 + 2 + 6]);
        {   // a blip lasts four frames
            musicNewShelf(1, false);
            int f = 0; while (mdbg().step != 16 && f++ < 400) musicTick(&g);
            int on = 0;
            for (int i = 0; i < 7; i++) { if (mdbg().vol[4]) on++; musicTick(&g); }
            CHECK("alarm: each blip sounds for four frames", on == 4);
        }
        g.cell[3][1].state = CELL_TILE;
        musicNewShelf(1, false);
        capture(sn, 128, 0);
        bool silent = true;
        for (int i = 0; i < 64; i++) if (q[i].vol[4]) silent = false;
        CHECK("alarm: silent on a fire-free board", silent);

        // tempo
        musicNewShelf(1, false);
        g.cell[3][5].state = CELL_BURN;
        capture(sn, 49, 2);
        CHECK("tempo: 6 frames a step with a flame on row 5, kept for one bar after it is out, then back to 8",
              sn[0].tempo == 6 && sn[16].tempo == 6 && sn[32].tempo == 6 && sn[47].tempo == 6 && sn[48].tempo == 8);
        musicNewShelf(1, false);
        g.cell[3][3].state = CELL_BURN; capture(sn, 2, 0); g.cell[3][3].state = CELL_TILE;
        int t3 = sn[0].tempo;
        musicNewShelf(1, false);
        g.cell[3][2].state = CELL_BURN; capture(sn, 2, 0); g.cell[3][2].state = CELL_TILE;
        CHECK("tempo: 7 frames a step with the lowest flame on row 3, 8 on row 2", t3 == 7 && sn[0].tempo == 8);
        {   // the floor: no song is ever pushed faster than 5 frames a step under fire (a base of 6 or 5 is what lands on it)
            Song fastS = LEGACY; int floorOk = 1;
            for (int base = 8; base >= 5; base--) {
                fastS.stepFrames = (u8)base; musicForceSong(&fastS);
                musicNewShelf(1, false);
                g.cell[3][5].state = CELL_BURN; capture(sn, 2, 0); g.cell[3][5].state = CELL_TILE;
                int wantT = base - 2 < 5 ? 5 : base - 2;
                if (sn[0].tempo != wantT) floorOk = 0;
            }
            CHECK("tempo: under fire the step is never shorter than 5 frames (bases 8, 7, 6 and 5 give 6, 5, 5 and 5)", floorOk);
            musicForceSong(&LEGACY);
        }
        {   // the real spacing between steps follows the tempo
            musicNewShelf(1, false);
            g.cell[3][5].state = CELL_BURN;
            int f = 0, first = -1, second = -1;
            for (int i = 0; i < 60; i++) {
                musicTick(&g); f++;
                if (mdbg().step == 0 && first < 0) first = f;
                if (mdbg().step == 1 && second < 0) second = f;
            }
            CHECK("tempo: steps come 6 frames apart at tempo 6", second - first == 6);
            g.cell[3][5].state = CELL_TILE;
        }
        musicNewShelf(1, false);
    }

    // cross-fade into a new shelf
    {
        g.state = ST_PLAY;
        musicNewShelf(1, false); mrun(16 + 8 * 17 + 7);
        int before = mdbg().vol[0];
        musicNewShelf(2, false);
        MusicDbg d = mdbg();
        CHECK("a new shelf starts a 16 frame cross-fade, the step reads 255 until it is over", d.fade == 16 && d.step == 255 && d.pickup == 0);
        mrun(1); int v1 = mdbg().vol[0];
        mrun(1); int v2 = mdbg().vol[0];
        CHECK("the music voices release 8 a frame through the fade", before > 0 && v1 == (before > 8 ? before - 8 : 0) && v2 == (v1 > 8 ? v1 - 8 : 0));
        mrun(14); d = mdbg();
        CHECK("the fade ends silent, then step 0 comes in the new key with one pickup bar", d.fade == 0 && d.vol[0] == 0 && d.vol[2] == 0 && d.vol[3] == 0 && d.pickup == 1 && d.step == 255);
        while (mdbg().step != 0) mrun(1);
        CHECK("the pickup bar opens on step 0 (the bass is on the tonic below)", mdbg().hz[2] == nhz[48] && mdbg().vol[2] == 64);
    }

    // word chimes by length, a steam hiss through fire, the pad accent of a long word
    {
        static const struct { int len, n, frames, vol; } W[] = {
            { 3, 1, 6, 56 }, { 4, 2, 5, 60 }, { 5, 3, 5, 64 }, { 6, 3, 5, 64 }, { 7, 4, 4, 72 },
            { 8, 6, 4, 76 }, { 12, 6, 4, 76 }, { 20, 6, 4, 76 }, { 25, 6, 4, 76 }, { 0, 1, 6, 56 },
        };
        static const int NOTE[6] = { 72, 76, 79, 84, 88, 91 };
        bool chimes = true, plus = true;
        for (int i = 0; i < 10; i++)
            for (int sc = 0; sc < 2; sc++) {
                musicNewShelf(1, false); mrun(40);
                musicWord(W[i].len, sc * 600, false);
                int vol = W[i].vol + (sc ? 8 : 0);
                for (int f = 0; f < W[i].n * W[i].frames; f++) {
                    mrun(1);
                    if (f % W[i].frames == 0 && (mdbg().hz[5] != nhz[NOTE[f / W[i].frames]] || mdbg().vol[5] != vol || mdbg().duty[5] != DutyCycle_50)) chimes = false;
                }
                if (sc && mdbg().vol[5] != vol) plus = false;
            }
        CHECK("word chimes: 3 letters one note, 4 two, 5-6 three, 7 four, 8 and up six (clamped for any length), at the right pitches and levels", chimes);
        CHECK("a word worth 500 or more rings 8 louder", plus);

        musicNewShelf(1, false); mrun(40);
        musicWord(7, 0, false); mrun(16);
        int base = mdbg().hz[5], vmin = 99999, vmax = 0;
        for (int f = 0; f < 16; f++) { mrun(1); int h = mdbg().hz[5]; if (h < vmin) vmin = h; if (h > vmax) vmax = h; }
        CHECK("a seven-letter word holds its last note for 16 frames with vibrato", base == nhz[84] && vmin < base && vmax > base && vmax <= base + base / 96);
        musicNewShelf(1, false); mrun(40);
        musicWord(5, 0, false); mrun(16);
        base = mdbg().hz[5]; bool still = true;
        for (int f = 0; f < 4; f++) { mrun(1); if (mdbg().hz[5] != base) still = false; }
        CHECK("a five-letter word has no vibrato", still);

        int padMax = 0;
        musicNewShelf(1, false); mrun(40); musicWord(8, 0, false);
        for (int f = 0; f < 90; f++) { mrun(1); if (mdbg().vol[3] > padMax) padMax = mdbg().vol[3]; }
        int padMax6 = 0;
        musicNewShelf(1, false); mrun(40); musicWord(6, 0, false);
        for (int f = 0; f < 90; f++) { mrun(1); if (mdbg().vol[3] > padMax6) padMax6 = mdbg().vol[3]; }
        CHECK("a word of eight letters or more lifts the pad (about +24) for a moment, a shorter one does not", padMax >= 22 && padMax <= 26 && padMax6 == 0);

        musicNewShelf(1, false); mrun(40);
        musicWord(5, 0, true); mrun(1);
        int hz0 = mdbg().hz[7], v0 = mdbg().vol[7];
        mrun(1);
        CHECK("a word through a flame hisses: 20 frames of noise from 12000 Hz falling 500 a frame at 44", hz0 == 12000 && v0 == 44 && mdbg().hz[7] == 11500);
        mrun(30);
        musicWord(5, 0, false); mrun(1);
        CHECK("a word that missed the fire does not", mdbg().vol[7] != 44);
        mrun(40);
    }

    // the three fail stingers and the bed
    {
        g.state = ST_FAIL;
        musicNewShelf(1, false); mrun(80);
        int stepAt = mdbg().step;
        musicFail(FAIL_FIRE); mrun(1);
        MusicDbg d = mdbg();
        CHECK("FAIL_FIRE: the alarm starts its slide at 734 Hz at vol 70 with a crackle under it", d.failPhase == 1 && d.hz[4] == 734 && d.vol[4] == 70 && d.vol[7] == 40 && d.hz[7] >= 3000 && d.hz[7] <= 9000 && d.mix == 4);
        mrun(10);
        int h10 = mdbg().hz[4]; mrun(1);
        CHECK("FAIL_FIRE: the slide falls 6 Hz a frame, the crackle decays one a frame", mdbg().hz[4] == h10 - 6 && mdbg().vol[7] == 29);
        mrun(30);
        d = mdbg();
        CHECK("FAIL_FIRE: everything else is silent", d.vol[0] == 0 && d.vol[1] == 0 && d.vol[2] == 0 && d.vol[3] == 0 && d.vol[6] == 0 && d.vol[4] == 70);
        mrun(40);
        CHECK("FAIL_FIRE: the slide ends 10 frames early and the bed follows at 90 frames", mdbg().vol[4] == 0 && mdbg().failPhase == 1);
        while (mdbg().failPhase != 2) mrun(1);
        CHECK("FAIL_FIRE: after 90 frames the bed starts", true);
        int tolls = 0, tollFrames = 0, prevVol = 0, first = -1, second = -1, padVol = 0;
        for (int f = 0; f < 200; f++) {
            mrun(1); d = mdbg();
            if (d.vol[2] == 40 && d.hz[2] == nhz[48]) { tollFrames++; if (prevVol != 40) { tolls++; if (first < 0) first = f; else if (second < 0) second = f; } }
            prevVol = d.vol[2];
            if (d.vol[3] > padVol) padVol = d.vol[3];
        }
        d = mdbg();
        CHECK("the bed: the pad holds C4+3 at 22 on a 50% pulse, a bass toll (C3, vol 40) every 48 frames for 6 frames",
              padVol == 22 && d.hz[3] == nhz[63] && d.vol[3] == 22 && d.duty[3] == DutyCycle_50 && tolls == 5 && second - first == 48 && tollFrames == tolls * 6);
        CHECK("the bed is quiet apart from the pad and the toll, and the step sequencer stays stopped", d.vol[0] == 0 && d.vol[1] == 0 && d.vol[4] == 0 && d.vol[6] == 0 && d.step == stepAt);
        S.music = 0; mrun(2);
        CHECK("the bed respects the MUSIC option", mdbg().vol[3] == 0 && mdbg().vol[2] == 0);
        S.music = 1;
        musicNewShelf(1, false);
        CHECK("a new shelf ends the bed and fades out", mdbg().failPhase == 0 && mdbg().fade == 16);

        musicNewShelf(1, false); mrun(80);
        musicFail(FAIL_SCORCH); mrun(1); d = mdbg();
        CHECK("FAIL_SCORCH: a 110 crack, a square stab (hook C5, chime F#5, vol 80, duty 50) and a slide that starts at 464 Hz",
              d.vol[7] == 110 && d.hz[0] == nhz[72] && d.vol[0] == 80 && d.duty[0] == DutyCycle_50 && d.hz[5] == nhz[78] && d.vol[5] == 80 && d.hz[4] == 464 && d.vol[4] == 70);
        mrun(3);
        CHECK("FAIL_SCORCH: the crack lasts three frames", mdbg().vol[7] == 0);
        mrun(3);
        CHECK("FAIL_SCORCH: the stab holds for eight frames, then is gone", mdbg().vol[0] == 80);
        mrun(2);
        CHECK("FAIL_SCORCH: the stab has ended", mdbg().vol[0] == 0);
        mrun(35);
        CHECK("FAIL_SCORCH: the slide is 45 frames long", mdbg().failPhase == 1 && mdbg().vol[4] == 0);
        mrun(8);
        CHECK("FAIL_SCORCH: the bed follows", mdbg().failPhase == 2);

        musicNewShelf(1, false); mrun(80);
        musicFail(FAIL_WORDS);
        static const int down[4] = { 79, 77, 75, 72 };
        bool words = true;
        for (int i = 0; i < 4; i++) {
            mrun(1); d = mdbg();
            if (d.hz[0] != nhz[down[i]] || d.vol[0] != 50 || d.duty[0] != DutyCycle_25 || d.vol[4] != 0) words = false;
            mrun(19);
        }
        CHECK("FAIL_WORDS: no alarm, the hook sighs down 7, 5, 3, 0 over C5 at 20 frames each (vol 50, 25% duty)", words && mdbg().failPhase == 2);
        musicNewShelf(1, false);
    }

    // the pass fanfare
    {
        g.state = ST_PLAY;
        musicNewShelf(1, false); mrun(200);
        g.state = ST_PASSED; musicPassComplete();
        CHECK("a completed pass waits for the next beat", mdbg().fanfare == 0 || mdbg().fanfare == 1);
        int f = 0;
        while (mdbg().fanfare != 2 && f++ < 60) mrun(1);
        MusicDbg d = mdbg();
        CHECK("the fanfare starts on a beat (a step divisible by four)", f < 60 && d.fanfare == 2 && d.step % 4 == 0 && d.mix == 3);
        CHECK("on the fanfare's first frame: chime C5 at 80 (25% duty), the pad snaps to 60, the bass holds the tonic at 70, a snare",
              d.hz[5] == nhz[72] && d.vol[5] == 80 && d.duty[5] == DutyCycle_25 && d.vol[3] == 60 && d.hz[2] == nhz[48] && d.vol[2] == 70 && d.vol[6] == 30 && d.drumLevel == 0);
        static const int NOTE[6] = { 72, 76, 79, 84, 88, 91 };
        bool run = true;
        for (int k = 1; k < 6; k++) { mrun(8); if (mdbg().hz[5] != nhz[NOTE[k]] || mdbg().vol[5] != 80) run = false; }
        CHECK("the fanfare climbs the chord: degrees 1 3 5 8 10 12, eight frames each", run);
        int vmin = 99999, vmax = 0;
        for (int i = 0; i < 24; i++) { mrun(1); int h = mdbg().hz[5]; if (h < vmin) vmin = h; if (h > vmax) vmax = h; }
        CHECK("then it holds degree 12 for 24 frames with vibrato", vmin < nhz[91] && vmax > nhz[91]);
        while (mdbg().fanfare == 2) mrun(1);
        d = mdbg();
        CHECK("after two beats the results loop takes over: no drums, pad at 60, no bass", d.fanfare == 3 && d.drumLevel == 0);
        bool hookUp = false, quiet = true;
        for (int i = 0; i < 160; i++) {
            mrun(1); d = mdbg();
            if (d.vol[0] == 89) hookUp = true;
            if (d.vol[6] || d.vol[7]) quiet = false;
        }
        CHECK("the hook loops an octave up at vol 90 (89 after the integer scale) for the rest of the card, with no drums", hookUp && quiet && mdbg().vol[3] == 60);
        musicNewShelf(1, false);
        CHECK("the next shelf clears the fanfare", mdbg().fanfare == 0);
        g.state = ST_PLAY;
    }

    // state mixes
    {
        bool mixes = true;
        for (int st = 0; st < 12; st++) {
            g.state = st; mrun(1);
            int want = st == ST_PLAY ? 0 : st == ST_PASSED ? 3 : st == ST_FAIL ? 4 : st == ST_PAUSE ? 2 : 1;
            if (mdbg().mix != want) mixes = false;
        }
        CHECK("every game state has a mix (play 0, results 3, fail 4, pause 2, everything else the attract mix)", mixes);

        Snap sn[128];
        g.state = ST_TITLE;
        musicNewShelf(1, false);
        capture(sn, 40, 0);
        mrun(60);
        CHECK("attract mix: the hook at 60 on a 50% pulse, the bass in without any words, hats, the pad holding the third at 36",
              sn[16].vol[0] == 60 && sn[16].duty[0] == DutyCycle_50 && sn[18].vol[7] == 16 && mdbg().drumLevel >= 1 && mdbg().vol[3] == 36);
        bool bass = false;
        for (int i = 16; i < 40; i++) if (sn[i].vol[2]) bass = true;
        CHECK("attract mix: the bass plays", bass);
        g.state = ST_PLAY;
        musicNewShelf(1, false);
        capture(sn, 40, 0);
        CHECK("starting a shelf is an audible drop: no bass, no drums, the hook back to 64 on a 12.5% pulse", sn[20].vol[2] == 0 && sn[18].vol[7] == 0 && mdbg().drumLevel == 0 && sn[16].vol[0] == 64 && sn[16].duty[0] == DutyCycle_12);

        // pause: the music at a quarter, the pulse an octave down, the alarm halved, and back on resume
        g.state = ST_PLAY; musicNewShelf(1, false);
        while (mdbg().step != 16) mrun(1);
        mrun(7);
        int hv = mdbg().vol[0];
        g.state = ST_PAUSE;
        bool slew = true, within = false;
        int prev = hv;
        for (int i = 1; i <= 14; i++) {
            mrun(1); int v = mdbg().vol[0];
            if (prev - v > 3) slew = false;
            if (v <= 16) within = true;
            prev = v;
        }
        CHECK("pause: the hook (sustaining at 44) falls at most 3 a frame and is at 16 or less within 14 frames", hv == 44 && slew && within && prev <= 16);
        while (mdbg().step != 17) mrun(1);
        CHECK("pause: the pulse is an octave lower at 30 on a 50% pulse", mdbg().hz[1] == nhz[60] && mdbg().vol[1] == 30 && mdbg().duty[1] == DutyCycle_50);
        int nowv = mdbg().vol[0];
        g.state = ST_PLAY;
        mrun(1);
        CHECK("resume: the hook comes back with a short attack (8 a frame), not at once", mdbg().vol[0] == nowv + 8);
        while (mdbg().step != 19) mrun(1);
        CHECK("resume: the pulse is plucked again", mdbg().duty[1] == DutyCycle_12 && mdbg().vol[1] == 26);

        // the guide opened from the pause menu keeps the shelf's song in the pause mix (no attract drums or bass, no change
        // of drum level for the shelf it returns to); opened from the title it is the attract (menu) mix
        g.state = ST_PLAY; musicNewShelf(1, false);
        while (mdbg().step != 16) mrun(1);
        int drums0 = mdbg().drumLevel;
        g.state = ST_PAUSE; mrun(20);
        g.state = ST_GUIDE; g.guideFrom = ST_PAUSE; mrun(100);
        CHECK("the guide opened from the pause menu stays in the pause mix: quiet hook, no drums or bass added, drum level unchanged", mdbg().mix == 2 && mdbg().drumLevel == drums0 && mdbg().vol[0] <= 16);
        g.state = ST_PAUSE; mrun(10); g.state = ST_PLAY; mrun(30);
        CHECK("... and the shelf comes back as it was (play mix, drum level unchanged)", mdbg().mix == 0 && mdbg().drumLevel == drums0);
        g.state = ST_GUIDE; g.guideFrom = ST_TITLE; mrun(2);
        CHECK("the guide opened from the title is the attract mix", mdbg().mix == 1);
        g.state = ST_PLAY; musicNewShelf(1, false);

        g.cell[3][4].state = CELL_BURN;
        g.state = ST_PAUSE; musicNewShelf(1, false);
        capture(sn, 40, 0);
        CHECK("pause: the alarm is at half volume (48 -> 24)", sn[20].vol[4] == 24 || sn[22].vol[4] == 24);
        g.cell[3][4].state = CELL_TILE;

        // peek: the music ducked to a fifth, the pulse a heartbeat an octave down
        g.state = ST_PLAY; musicNewShelf(1, false);
        while (mdbg().step != 16) mrun(1);
        mrun(7);
        musicPeek(true); mrun(1);
        CHECK("peek: the hook is a fifth of its level", mdbg().vol[0] == 44 / 5);
        while (mdbg().step != 18) mrun(1);
        CHECK("peek: the pulse beats on steps 0 and 2 of each beat, an octave down at 34 on a 50% pulse", mdbg().hz[1] == nhz[64] && mdbg().vol[1] == 34 && mdbg().duty[1] == DutyCycle_50);
        mrun(8 + 3);
        CHECK("peek: and rests on the steps between", mdbg().step == 19 && mdbg().vol[1] == 0);
        musicPeek(false);
        while (mdbg().step != 21) mrun(1);
        CHECK("peek over: the plucked arpeggio is back", mdbg().duty[1] == DutyCycle_12 && mdbg().vol[1] == 26);
        musicNewShelf(1, false);
    }

    // MUSIC off silences every channel, and nothing was ever written twice
    {
        S.music = 0; mrun(2);
        bool quiet = true;
        for (int v = 0; v < 8; v++) if (mdbg().vol[v]) quiet = false;
        musicSfx(SFX_SCORCH, 0); mrun(3);
        for (int v = 0; v < 8; v++) if (mdbg().vol[v]) quiet = false;
        CHECK("MUSIC OFF holds every channel at volume 0, effects included", quiet);
        S.music = 1; mrun(300);
        CHECK("the sequencer never writes a value the hardware already holds", stubRedundant == 0 && stubWrites > 100);
    }
}

#include "songs_test.h"

// Real lesson engine, including its gate on early/wrong peels. This
// runs against the active dictionary and tile set, not English fixtures.
static void trainingTests(void)
{
    Settings saved = S;
    for (int library = LIB_FULL; library <= LIB_COMMON; ++library) {
        S.library = (u8)library;
        S.fire = FIRE_FAST; // even the hottest regular setting is safe here
        Settings before = S;
        Game g = {0}, copy = {0};
        g.mode = copy.mode = MODE_CLASSIC;
        g.shelf = copy.shelf = 1;
        g.training = copy.training = true;
        boardNewShelf(&g);
        boardNewShelf(&copy);
        CHECK("tutorial deals a repeatable puzzle, not random guessing",
              g.practice && boardTrainingStage(&g) == 1 &&
              g.hintLen >= 3 && g.hintLen <= MAX_CHAIN &&
              g.passLen == copy.passLen &&
              !memcmp(g.pass, copy.pass, sizeof g.pass) &&
              !memcmp(g.back, copy.back, sizeof g.back) &&
              !memcmp(g.cell, copy.cell, sizeof g.cell));
        int c, r, left, covered;
        CHECK("early peel refuses without spending a turn",
              !boardTrainingTarget(&g, &c, &r) &&
              !boardPeel(&g,6,0) && g.turn == 0 &&
              g.cell[5][0].state == CELL_HOLE && !g.peels);
        CHECK("stationary practice flame is visible before the first turn",
              boardLowestFireRow(&g)>=0 && !g.ignitions);
        // Move the fixture's flame outside the known legal path in the
        // comparison copy. The same real word must then be refused.
        for (int i=0; i<copy.hintLen; ++i) {
            Cell *cl = &copy.cell[copy.hintC[i]][copy.hintR[i]];
            if (cl->state == CELL_BURN) cl->state = CELL_TILE;
            boardTryAddToChain(&copy,copy.hintC[i],copy.hintR[i]);
        }
        bool planted = false;
        for (int cc=0; cc<COLS && !planted; ++cc)
            for (int rr=0; rr<ROWS && !planted; ++rr) {
                bool inPath = false;
                for (int k=0; k<copy.hintLen; ++k)
                    if (copy.hintC[k]==cc && copy.hintR[k]==rr) inPath=true;
                if (!inPath && copy.cell[cc][rr].state==CELL_TILE) {
                    copy.cell[cc][rr].state=CELL_BURN;
                    planted=true;
                }
            }
        char w[WORD_BUF]; boardChainWord(&copy,w);
        CHECK("valid word not touching fire cannot skip the fire lesson",
              planted && boardWordOk(w,(int)strlen(w)) &&
              !boardChainScore(&copy) && !boardSubmit(&copy) &&
              !copy.turn && !copy.score && boardTrainingStage(&copy)==1);
        for (int i=0; i<g.hintLen; ++i)
            boardTryAddToChain(&g,g.hintC[i],g.hintR[i]);
        CHECK("numbered tutorial word puts out the actual flame",
              boardChainScore(&g)>0 && boardSubmit(&g)>0 &&
              g.lastWordBurn && boardLowestFireRow(&g)<0 &&
              boardTrainingStage(&g)==2 && g.turn==1);
        CHECK("first marked blank has one real neighboring secret",
              boardTrainingTarget(&g,&c,&r) && c==6 && r==0 &&
              !boardPeel(&g,0,7) && g.turn==1 &&
              boardPeel(&g,c,r)==1 && boardBackNumber(&g,c,r)==1 &&
              boardTrainingStage(&g)==3);
        CHECK("tutorial clue proves its sole remaining covered neighbor",
              boardClueInference(&g,6,0,&left,&covered)==CLUE_PASS &&
              left==1 && covered==1 &&
              !boardPeel(&g,0,7) && g.turn==2);
        CHECK("third step finds the indicated neighboring password letter",
              boardTrainingTarget(&g,&c,&r) && c==6 && r==1 &&
              boardPeel(&g,c,r)==2 && g.found[0] &&
              boardTrainingStage(&g)==4);
        CHECK("final practice has no secret target and accepts exploratory peels",
              !boardTrainingTarget(&g,&c,&r) &&
              boardPeel(&g,0,7)==1 && boardPeel(&g,0,7)==0 && g.turn==4);
        int afterC=-1, afterR=-1;
        for (int i=1;i<g.passLen;++i) {
            bool clue=boardTrainingClue(&g,afterC,afterR,&c,&r);
            CHECK("a public forced clue exists for each remaining letter",
                  clue && boardClueInference(&g,c,r,&left,&covered)==CLUE_PASS &&
                  left>0 && left==covered);
            if (!clue) break;
            afterC=c; afterR=r;
            int nc[6],nr[6],n=boardNeighbors(c,r,nc,nr),pick=-1;
            for (int k=0;k<n;++k)
                if (g.cell[nc[k]][nr[k]].state==CELL_TILE) pick=k;
            CHECK("independent public deduction reveals a letter in any order",
                  pick>=0 && boardPeel(&g,nc[pick],nr[pick])==2);
        }
        CHECK("tutorial wins through ordinary board completion, without fire",
              boardPassComplete(&g) && boardTrainingStage(&g)==5 &&
              !g.fail && !g.ignitions && g.turn==g.passLen+3 &&
              g.heat<g.heatThreshold);
        CHECK("unranked lesson leaves lifetime and retail settings unchanged",
              !memcmp(&S,&before,sizeof S));
        g.training=false;
        CHECK("training targets inaccessible on ordinary boards",
              boardTrainingStage(&g)==0 && !boardTrainingTarget(&g,&c,&r) &&
              !boardTrainingClue(&g,-1,-1,&c,&r));
    }
    S = saved;
}

int main(int argc, char **argv)
{
    if (!loadDict(argc > 1 ? argv[1] : "data/dict.bin", argc > 2 ? argv[2] : "data/pools.bin", argc > 3 ? argv[3] : "data/variants.bin")) return 1;
    srand(1);

    // ---- dictionary tiers
    CHECK("dictLookup zax is rare", dictLookup("zax", 3) == 2);
    CHECK("dictLookup book is common", dictLookup("book", 4) == 1);
    CHECK("dictLookup rejects a non-word", dictLookup("xxx", 3) == 0);
    S.library = LIB_COMMON;
    CHECK("LIBRARY COMMON rejects a rare word", !boardWordOk("zax", 3) && boardWordOk("book", 4));
    S.library = LIB_FULL;
    prefixTests();
    cohesionSearchTests();
    clueInferenceTests();
    clueNavigationTests();
    wordClueTests();
    trainingTests();

    // ---- long words: the dictionary holds words up to 20 letters
    {
        static const char *const LONG[] = { "lophophores", "livingnesses", "marlinespikes", "microcephalics", "majoritarianism", "magnetostrictive", "kindheartednesses", "largeheartednesses", "interavailabilities", "lymphogranulomatoses" };
        bool all = true, shortFails = true;
        for (int n = 11; n <= 20; n++) {
            const char *lw = LONG[n - 11];
            if ((int)strlen(lw) != n || dictLookup(lw, n) == 0) { all = false; printf("   %d-letter %s missing\n", n, lw); }
        }
        char junk[21]; memset(junk, 'z', 20); junk[20] = 0;
        for (int n = 3; n <= 20; n++) if (dictLookup(junk, n) != 0) shortFails = false;
        CHECK("dictLookup finds a word of every length 11..20", all);
        CHECK("dictLookup rejects zzz... at every length 3..20 and anything over 20", shortFails && dictLookup("zzzzzzzzzzzzzzzzzzzzz", 21) == 0);
        CHECK("international and counterrevolutionary are words", dictLookup("international", 13) != 0 && dictLookup("counterrevolutionary", 20) != 0);
    }

    // Word Hunt goals must be exact decoded entries from every available
    // packed length, never randomly generated letter strings.
    {
        bool ok=true;
        for(int len=3;len<=MAX_WORD;len++)for(unsigned seed=0;seed<64;seed++){
            char sample[MAX_WORD+1];
            if(!dictSampleWord(len,seed*2654435761u,sample)||
               (int)strlen(sample)!=len||!dictLookup(sample,len))ok=false;
        }
        char sample[MAX_WORD+1];
        CHECK("Word Hunt samples genuine dictionary entries at all base lengths",
              ok&&!dictSampleWord(2,0,sample)&&!dictSampleWord(MAX_WORD+1,0,sample));
    }

    // ---- a 20-gem chain: a snake up and down three columns spells counterrevolutionary
    {
        boardOf('e');
        static const char *const W20 = "counterrevolutionary";
        int path[20][2], n = 0;
        for (int r = 0; r < 8; r++) { path[n][0] = 0; path[n][1] = r; n++; }
        for (int r = 7; r >= 0; r--) { path[n][0] = 1; path[n][1] = r; n++; }
        for (int r = 0; r < 4; r++) { path[n][0] = 2; path[n][1] = r; n++; }
        bool ok20 = true;
        for (int i = 0; i < 20; i++) { set(path[i][0], path[i][1], CELL_TILE, W20[i]); }
        for (int i = 0; i < 20; i++) ok20 = boardTryAddToChain(&g, path[i][0], path[i][1]) && ok20;
        bool capped = g.chainLen == 20 && !boardTryAddToChain(&g, 2, 4) && g.chainLen == 20;
        char cw[WORD_BUF]; boardChainWord(&g, cw);
        bool spelled = strcmp(cw, W20) == 0 && boardChainScore(&g) > 0;
        int pts = boardSubmit(&g);
        CHECK("a 20-gem chain spells and scores a 20-letter word", ok20 && capped && spelled && pts > 0 && g.lastWordLen == 20 &&
              strcmp(g.lastWord, W20) == 0 && strcmp(g.ledger[0], W20) == 0 && g.chainLen == 0);
    }

    // ---- spelling: BOTH accepts either, AMERICAN or BRITISH only its own; same-everywhere words always pass
    {
        S.spelling = SPELL_BOTH;
        bool both = boardWordOk("color", 5) && boardWordOk("colour", 6) && boardWordOk("tour", 4) && boardWordOk("organize", 8) && boardWordOk("organise", 8);
        S.spelling = SPELL_US;
        bool us = boardWordOk("color", 5) && !boardWordOk("colour", 6) && boardWordOk("tour", 4) && boardWordOk("organise", 8) &&
                  boardWordOk("center", 6) && !boardWordOk("centre", 6) && boardWordOk("traveled", 8) && !boardWordOk("travelled", 9);
        S.spelling = SPELL_UK;
        bool uk = !boardWordOk("color", 5) && boardWordOk("colour", 6) && boardWordOk("tour", 4) && boardWordOk("organize", 8) &&
                  !boardWordOk("center", 6) && boardWordOk("centre", 6) && boardWordOk("grey", 4) && !boardWordOk("gray", 4);
        S.spelling = SPELL_US;
        bool why = boardWordSpelling("colour", 6) == 2 && boardWordSpelling("color", 5) == 0 && boardWordSpelling("tour", 4) == 0 && boardWordSpelling("zzzz", 4) == 0;
        S.spelling = SPELL_UK;
        why = why && boardWordSpelling("color", 5) == 1 && boardWordSpelling("colour", 6) == 0;
        S.spelling = SPELL_BOTH;
        CHECK("SPELLING BOTH accepts color and colour and the -ize/-ise forms", both);
        CHECK("SPELLING AMERICAN rejects British-only spellings and keeps shared words", us);
        CHECK("SPELLING BRITISH rejects American-only spellings and keeps shared words", uk);
        CHECK("boardWordSpelling names the dialect that rejected a word", why);
        bool pools = true;
        for (int t = 0; t < poolThemeCount() && pools; t++)
            for (int len = POOL_MIN_LEN; len <= POOL_MAX_LEN && pools; len++)
                for (int i = 0; i < poolCount(t, len); i++) { char pw[12]; poolWord(t, len, i, pw); if (dictSpelling(pw, len)) { pools = false; printf("   %s is spelled one way only\n", pw); break; } }
        CHECK("no pass word has a US-only or UK-only spelling", pools);
    }

    // ---- fire over a hole over a secret: nothing moves, the hole stays a hole
    boardOf('e');
    set(0, 2, CELL_BURN, 'a'); set(0, 3, CELL_HOLE, 0); set(0, 4, CELL_SECRET, 'b');
    boardDebugFireStep(&g);
    CHECK("flame over hole over secret stays put", st(0, 2) == CELL_BURN && st(0, 3) == CELL_HOLE && st(0, 4) == CELL_SECRET && g.fail == FAIL_NONE);

    // ---- fire falling out the bottom over holes: Library Lost, holes untouched
    boardOf('e');
    set(0, 5, CELL_BURN, 'a'); set(0, 6, CELL_HOLE, 0); set(0, 7, CELL_HOLE, 0);
    g.scorched[0][7] = 1;
    boardDebugFireStep(&g);
    CHECK("flame out the bottom over holes fails without converting a hole",
          g.fail == FAIL_FIRE && st(0, 6) == CELL_HOLE && st(0, 7) == CELL_HOLE && st(0, 5) == CELL_BURN && g.scorched[0][7] == 1);

    // ---- fire burns the tile below a hole chimney
    boardOf('e');
    set(0, 2, CELL_BURN, 'a'); set(0, 3, CELL_HOLE, 0); set(0, 4, CELL_TILE, 'b');
    boardDebugFireStep(&g);
    CHECK("flame burns the tile below a hole chimney",
          st(0, 4) == CELL_BURN && g.cell[0][4].letter == 'b' - 'a' && st(0, 3) == CELL_HOLE && st(0, 2) == CELL_TILE && g.fail == FAIL_NONE);

    // ---- blocked flame settles on the lowest empty row above the blocker, never on a hole
    boardOf('e');
    set(0, 1, CELL_BURN, 'a'); set(0, 2, CELL_EMPTY, 0); set(0, 3, CELL_HOLE, 0); set(0, 4, CELL_SECRET, 'b');
    boardDebugFireStep(&g);
    CHECK("blocked flame drops onto the empty row, hole kept", st(0, 2) == CELL_BURN && st(0, 3) == CELL_HOLE && st(0, 4) == CELL_SECRET && st(0, 1) == CELL_TILE);

    // ---- gravity with a hole: the hole stays, the segment above refills
    boardOf('e');
    set(0, 4, CELL_HOLE, 0); set(0, 1, CELL_EMPTY, 0); set(0, 2, CELL_TILE, 'c'); set(0, 3, CELL_TILE, 'd');
    boardDebugFireStep(&g);   // no flames: just the gravity pass
    CHECK("gravity keeps the hole and refills above it",
          st(0, 4) == CELL_HOLE && g.cell[0][3].letter == 'd' - 'a' && g.cell[0][2].letter == 'c' - 'a' &&
          g.cell[0][1].letter == 'e' - 'a' && st(0, 1) == CELL_TILE && st(0, 0) == CELL_TILE && st(0, 5) == CELL_TILE);

    // ---- Qu + I + Z spells quiz
    boardOf('e');
    set(0, 0, CELL_TILE, 'q'); set(0, 1, CELL_TILE, 'i'); set(0, 2, CELL_TILE, 'z');
    bool ok = boardTryAddToChain(&g, 0, 0) && boardTryAddToChain(&g, 0, 1) && boardTryAddToChain(&g, 0, 2);
    char w[WORD_BUF]; boardChainWord(&g, w);
    int gained = boardSubmit(&g);
    CHECK("Qu+I+Z chain scores quiz", ok && strcmp(w, "quiz") == 0 && gained > 0 && strcmp(g.lastWord, "quiz") == 0 && g.lastWordLen == 4);

    // ---- chain backtracking
    boardOf('e');
    boardTryAddToChain(&g, 0, 0); boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2);
    bool three = g.chainLen == 3;
    boardTryAddToChain(&g, 0, 1);               // back onto the previous tile
    bool two = g.chainLen == 2 && g.chainC[1] == 0 && g.chainR[1] == 1;
    boardTryAddToChain(&g, 0, 0);
    bool one = g.chainLen == 1;
    boardChainTouch(&g, 5, 5, true);            // a tap elsewhere: a fresh chain
    CHECK("chain backtracking", three && two && one && g.chainLen == 1 && g.chainC[0] == 5 && g.chainR[0] == 5);
    boardTryAddToChain(&g, 5, 6); boardTryAddToChain(&g, 5, 7);
    bool rejected = !boardTryAddToChain(&g, 5, 5);   // two steps back: not a backtrack, a revisit
    CHECK("chain rejects a revisit of an earlier tile", rejected && g.chainLen == 3);

    // ---- chain input grammar (item 10): truncate, bridge, restart only on a tap, submit tap
    boardOf('e');
    {
        // column 0 is a vertical run, so (0,r) neighbours (0,r+-1) only within the column
        bool t1 = boardChainTouch(&g, 0, 0, true) == CT_ADDED;
        bool t2 = boardChainTouch(&g, 0, 1, false) == CT_ADDED;
        bool t3 = boardChainTouch(&g, 0, 2, false) == CT_ADDED;
        bool t4 = boardChainTouch(&g, 0, 3, false) == CT_ADDED;
        CHECK("drag over earlier gems does nothing", t1 && t2 && t3 && t4 && boardChainTouch(&g, 0, 0, false) == CT_IGNORED && g.chainLen == 4);
        CHECK("tail tap on a chain of three or more is a submit tap", boardChainTouch(&g, 0, 3, true) == CT_SUBMIT_TAP && g.chainLen == 4);
        CHECK("tail drag is ignored", boardChainTouch(&g, 0, 3, false) == CT_IGNORED);
        CHECK("tap on an earlier gem cuts the chain back", boardChainTouch(&g, 0, 1, true) == CT_TRUNCATED && g.chainLen == 2 && g.chainC[1] == 0 && g.chainR[1] == 1);
        CHECK("tap on the previous gem backtracks one", boardChainTouch(&g, 0, 0, true) == CT_BACKTRACKED && g.chainLen == 1);
        CHECK("tail tap under three gems is ignored", boardChainTouch(&g, 0, 0, true) == CT_IGNORED);
    }
    boardOf('e');
    {
        boardChainTouch(&g, 0, 0, true);
        // (0,0) and (1,1) share exactly the neighbour (0,1)? column 1 is odd: (1,0),(1,1) touch (0,0)... (0,0) even
        // neighbours (0,1),(1,-1)x,(1,0); (1,1) is odd with neighbours (1,0),(1,2),(0,1),(0,2),(2,1),(2,2): shared (1,0) and (0,1) = two
        CHECK("two possible bridges: a drag is not adjacent", boardChainTouch(&g, 1, 1, false) == CT_NOT_ADJACENT && g.chainLen == 1);
        // (0,0) and (0,2): the only common neighbour is (0,1)
        CHECK("one possible bridge: bridged", boardChainTouch(&g, 0, 2, false) == CT_BRIDGED && g.chainLen == 3 && g.chainR[1] == 1 && g.chainR[2] == 2);
        CHECK("a far gem on a drag keeps the chain", boardChainTouch(&g, 5, 5, false) == CT_NOT_ADJACENT && g.chainLen == 3);
        CHECK("a far gem on a tap restarts", boardChainTouch(&g, 5, 5, true) == CT_RESTARTED && g.chainLen == 1 && g.chainC[0] == 5);
        set(0, 1, CELL_HOLE, 'a'); boardClearChain(&g); boardChainTouch(&g, 0, 0, true);
        CHECK("a bridge cell that is a hole is not available", boardChainTouch(&g, 0, 2, false) == CT_NOT_ADJACENT);
    }
    boardOf('e');
    {   // the manual: a tap on a gem away from the chain starts a new chain there; the d-pad flashes red. Only a drag bridges.
        boardChainTouch(&g, 0, 0, true); boardChainTouch(&g, 0, 1, false);
        CHECK("a fresh TAP two gems below the tail restarts the chain there (no bridge)",
              boardChainTouch(&g, 0, 3, true) == CT_RESTARTED && g.chainLen == 1 && g.chainR[0] == 3);
        boardClearChain(&g); boardChainTouch(&g, 0, 0, true); boardChainTouch(&g, 0, 1, false);
        CHECK("the d-pad's A on a gem two steps away is refused (no bridge)",
              boardChainCursor(&g, 0, 3) == CT_NOT_ADJACENT && g.chainLen == 2);
        CHECK("the d-pad's A on a touching gem adds it, and starts a chain from nothing",
              boardChainCursor(&g, 0, 2) == CT_ADDED && g.chainLen == 3 && (boardClearChain(&g), boardChainCursor(&g, 4, 4) == CT_ADDED) && g.chainLen == 1);
        boardClearChain(&g); boardChainTouch(&g, 0, 0, true); boardChainTouch(&g, 0, 1, false);
        CHECK("a DRAG sample two gems on still bridges the one a fast stylus skipped", boardChainTouch(&g, 0, 3, false) == CT_BRIDGED && g.chainLen == 4);
    }
    boardOf('e');
    {   // a full chain cannot take a bridge; the tail tap submits a valid chain
        boardChainTouch(&g, 0, 0, true);
        for (int r = 1; r < 8; r++) boardChainTouch(&g, 0, r, false);
        for (int r = 7; r >= 0; r--) boardChainTouch(&g, 1, r, false);
        for (int r = 0; r < 3; r++) boardChainTouch(&g, 2, r, false);   // 8 + 8 + 3 = 19
        CHECK("19 gems chained", g.chainLen == 19);
        CHECK("no room for a two-gem bridge", boardChainTouch(&g, 2, 4, false) == CT_NOT_ADJACENT && g.chainLen == 19);
    }

    // ---- peeling (every peel is a turn: the board must still hold a word afterwards)
    boardOf('e'); plantWord();
    set(0, 1, CELL_BURN, 'a');
    int res = boardPeel(&g, 0, 2);
    CHECK("peel under a flame scorches a plain cell", res == 3 && st(0, 2) == CELL_HOLE && g.scorched[0][2] == 1 && g.fail == FAIL_NONE);
    CHECK("a scorching peel is a turn", g.turn == 1 && g.heat == 1);
    boardOf('e');
    set(0, 1, CELL_BURN, 'a'); g.back[0][2] = 1;
    res = boardPeel(&g, 0, 2);
    CHECK("peel under a flame destroys a pass letter", res == -1 && g.fail == FAIL_SCORCH && st(0, 2) == CELL_HOLE);
    CHECK("... and the fatal peel counts as a turn (the card reads PEELS 1, TURNS 1) without advancing the fire", g.peels == 1 && g.turn == 1 && g.burnTimer == 0);
    boardOf('e'); plantWord();
    g.back[3][3] = 2;
    res = boardPeel(&g, 3, 3);
    CHECK("peel reveals a pass letter as a diamond", res == 2 && st(3, 3) == CELL_SECRET && g.cell[3][3].letter == 'o' - 'a' && g.found[1] == 1);
    CHECK("a revealing peel is a turn", g.turn == 1 && g.heat == 1 && g.fail == FAIL_NONE);
    boardOf('e'); plantWord();
    res = boardPeel(&g, 2, 2);
    CHECK("a plain peel is a turn (+1 heat, +2 in Lockdown)", res == 1 && g.turn == 1 && g.heat == 1 && g.fail == FAIL_NONE);
    g.lockdown = true; g.pulseEvery = 6;
    boardPeel(&g, 2, 5);
    CHECK("Lockdown peel adds 2 heat", g.turn == 2 && g.heat == 3);
    boardOf('x');
    res = boardPeel(&g, 2, 2);
    CHECK("peel on an all-x board is OUT OF WORDS", res == 1 && g.fail == FAIL_WORDS && st(2, 2) == CELL_HOLE);
    // ---- the shuffle: a dead board is re-dealt once a shelf (and costs heat) before the shelf is lost
    {
        boardOf('x'); g.shuffles = SHUFFLES_PER_SHELF; g.heatThreshold = 10;
        set(0, 0, CELL_SECRET, 'b'); set(1, 0, CELL_HOLE, 0); set(4, 4, CELL_BURN, 'x');
        boardBagReset(); boardSeed(12345);
        res = boardPeel(&g, 2, 2);
        CHECK("a dead board is re-dealt, not lost: words again, one shuffle used", res == 1 && g.fail == FAIL_NONE && g.shuffled == 1 && g.shuffles == 0 && boardHasWords(&g));
        CHECK("the re-deal keeps diamonds, holes and flames where they were and costs the heat of a short word", st(0, 0) == CELL_SECRET && g.cell[0][0].letter == 'b' - 'a' && st(1, 0) == CELL_HOLE && st(2, 2) == CELL_HOLE && st(4, 4) == CELL_BURN &&
              g.heat == boardPeelHeat(false) + SHUFFLE_HEAT);
        bool changed = false;
        for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (st(c, r) == CELL_TILE && g.cell[c][r].letter != 'x' - 'a') changed = true;
        CHECK("the re-deal gives the plain gems new letters", changed);
        // a second dead board on the same shelf ends it
        for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (st(c, r) == CELL_TILE) set(c, r, CELL_TILE, 'x');
        g.shuffled = 0; g.heat = 0;
        res = boardPeel(&g, 3, 3);
        CHECK("the second dead board on a shelf is OUT OF WORDS", g.fail == FAIL_WORDS && g.shuffled == 0);
        // the re-deal's own heat can light the fire
        boardOf('x'); g.shuffles = 1; g.heatThreshold = 4; g.heat = 1; g.twinEighths = 0;
        boardPeel(&g, 2, 2);
        CHECK("the shuffle heat can fill the meter and light a flame", g.shuffled == 1 && countState(CELL_BURN) == 1 && g.heat == 0);
        // dead board that no re-deal can fix: three tries, then the shelf is lost (every letter is a diamond but one gem)
        boardOf('x'); g.shuffles = 1;
        for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) set(c, r, CELL_SECRET, 'x');
        set(3, 3, CELL_TILE, 'x'); set(3, 4, CELL_TILE, 'x'); set(3, 2, CELL_TILE, 'x');
        boardPeel(&g, 3, 3);
        CHECK("a board that cannot be re-dealt into a word still ends the shelf (and the shuffle is spent)", g.fail == FAIL_WORDS && g.shuffles == 0);
    }
    boardOf('e');
    CHECK("boardHasWords finds nothing on an all-e board", !boardHasWords(&g));
    set(1, 1, CELL_TILE, 'b'); set(1, 2, CELL_TILE, 'e'); set(1, 3, CELL_TILE, 'd');
    CHECK("boardHasWords finds bed", boardHasWords(&g));

    // ---- scoring: boardChainScore previews exactly what boardSubmit awards
    boardOf('e'); plantWord();
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    int preview = boardChainScore(&g);
    gained = boardSubmit(&g);
    int bedBase = letterValue('b' - 'a') + letterValue('e' - 'a') + letterValue('d' - 'a');
    CHECK("plain word: preview == gain == base*10", preview == gained && gained == bedBase * 10 && g.ledgerN == 1 && g.uniqueWords == 1 &&
          strcmp(g.ledger[0], "bed") == 0 && g.ledgerPts[0] == gained && !g.lastWordRepeat && !g.lastWordBurn && g.lastWordDiamonds == 0);
    CHECK("boardChainScore is 0 with no chain", boardChainScore(&g) == 0);
    boardOf('e'); plantWord();
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_BURN, 'e'); set(0, 3, CELL_TILE, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    preview = boardChainScore(&g); gained = boardSubmit(&g);
    CHECK("word through a flame: +30 per letter", preview == gained && gained == bedBase * 10 + 30 * 3 && g.lastWordBurn == 1);
    boardOf('e'); plantWord();
    set(0, 1, CELL_SECRET, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_SECRET, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    preview = boardChainScore(&g); gained = boardSubmit(&g);
    CHECK("word through two diamonds scores double", preview == gained && gained == bedBase * 10 * 2 && g.lastWordDiamonds == 2 && st(0, 1) == CELL_SECRET);
    boardOf('e'); plantWord();
    set(0, 1, CELL_SECRET, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    preview = boardChainScore(&g); gained = boardSubmit(&g);
    CHECK("word through one diamond scores x1.5", preview == gained && gained == bedBase * 15 && g.lastWordDiamonds == 1);
    boardOf('e'); plantWord();
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    int first = boardSubmit(&g);
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    preview = boardChainScore(&g); gained = boardSubmit(&g);
    // the second word of a streak also carries the combo bonus (+10%): half of the first, then a tenth more
    CHECK("repeated word scores half (plus the second-word combo bonus)", preview == gained && gained == first / 2 + (first / 2) * 10 / 100 && g.lastWordRepeat == 1 && g.ledgerN == 2 && g.uniqueWords == 1 && g.wordsThisShelf == 2);
    boardOf('e'); plantWord();
    strcpy(g.ledger[0], "BED"); g.ledgerN = 1; g.ledgerHead = 1;   // an uppercase ledger entry still counts as the same word
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    preview = boardChainScore(&g); gained = boardSubmit(&g);
    CHECK("repeat check ignores case", preview == gained && gained == bedBase * 5 && g.lastWordRepeat == 1 && strcmp(g.ledger[1], "bed") == 0);
    CHECK("ledgerIndex: newest first", ledgerIndex(&g, 0) == 1 && ledgerIndex(&g, 1) == 0);
    boardOf('e'); plantWord();
    for (int r = 0; r < 7; r++) set(1, r, CELL_TILE, "letters"[r]);
    for (int r = 0; r < 7; r++) boardTryAddToChain(&g, 1, r);
    preview = boardChainScore(&g); gained = boardSubmit(&g);
    int lettersBase = 0; for (int i = 0; i < 7; i++) lettersBase += letterValue("letters"[i] - 'a');
    CHECK("seven letters: x3 and +200", preview == gained && gained == lettersBase * 30 + 200);
    for (int i = 0; i < LEDGER_N + 2; i++) { strcpy(g.ledger[g.ledgerHead], "x"); g.ledgerHead = (g.ledgerHead + 1) % LEDGER_N; if (g.ledgerN < LEDGER_N) g.ledgerN++; }
    g.shelf = 1; g.mode = MODE_CLASSIC; boardNewShelf(&g);
    CHECK("boardNewShelf empties the ledger", g.ledgerN == 0 && g.ledgerHead == 0 && g.uniqueWords == 0 && g.passBonusKind == 0 && g.speedBonus == 0 && g.peelBonus == 0);
    CHECK("ledger entries hold a 10-gem chain through two Qu gems (12 chars)", sizeof(g.ledger[0]) >= 13);

    // ---- heat table
    CHECK("boardHeatFor: 3, 2, 1, 1, 0, 0", boardHeatFor(3) == 3 && boardHeatFor(4) == 2 && boardHeatFor(5) == 1 && boardHeatFor(6) == 1 && boardHeatFor(7) == 0 && boardHeatFor(10) == 0);

    // ---- the length multiplier and the heat preview behind the panel's HEAT line
    CHECK("boardLenMult: x1 to 4 letters, x2 for 5-6, x3 for 7-8, x4 beyond", boardLenMult(3) == 1 && boardLenMult(4) == 1 && boardLenMult(5) == 2 && boardLenMult(6) == 2 &&
          boardLenMult(7) == 3 && boardLenMult(8) == 3 && boardLenMult(9) == 4 && boardLenMult(20) == 4);
    {
        // boardTurnHeat is exactly what endTurn books: spell "bed" (heat 3) and a 7-letter word (heat 0)
        // on every turn 0..80 of a plain shelf and of a Lockdown shelf, and compare
        bool exact = true, pulse = false, over = false;
        for (int lock = 0; lock < 2; lock++)
            for (int turn = 0; turn <= 80; turn++)
                for (int word = 0; word < 2; word++) {
                    boardOf('e'); plantWord();
                    g.lockdown = lock; g.pulseEvery = 6 - lock; g.turn = turn; g.heat = 0; g.heatThreshold = 999;
                    int len = word ? 7 : 3;
                    for (int r = 0; r < len; r++) set(1, r, CELL_TILE, word ? "letters"[r] : "bed"[r]);
                    for (int r = 0; r < len; r++) boardTryAddToChain(&g, 1, r);
                    int want = boardTurnHeat(&g, boardHeatFor(len));
                    if (boardSubmit(&g) <= 0 || g.heat != want || g.turn != turn + 1) { exact = false; printf("   turn %d lock %d len %d: preview %d heat %d\n", turn, lock, len, want, g.heat); }
                    if (lock && want >= boardHeatFor(len) + 2 && turn < 16) pulse = true;
                    if (turn >= 24 && want > boardHeatFor(len)) over = true;
                    CHECK_QUIET(g.overtime == (turn + 1 > (lock ? 16 : 24)));
                }
        CHECK("boardTurnHeat matches the heat a word books on every turn, plain and Lockdown", exact && quietOk);
        CHECK("the preview includes the Lockdown pulse and the overtime heat", pulse && over);
        boardOf('e'); g.turn = 5; g.lockdown = 0; g.pulseEvery = 6;
        CHECK("a 7-letter word on a calm turn previews no heat; a 3-letter one previews 3",
              boardTurnHeat(&g, boardHeatFor(7)) == 0 && boardTurnHeat(&g, boardHeatFor(3)) == 3);
        g.turn = 23; CHECK("turn 24 is the last free one: a 7-letter word on it still previews no heat", boardTurnHeat(&g, 0) == 0);
        g.turn = 24; CHECK("turn 25 is overtime: a free word previews heat", boardTurnHeat(&g, 0) == 1);
    }

    // ---- the results tally
    {
        bool never = true, ends = true;
        int frames[3] = { 0, 0, 0 };
        static const int GAP[3] = { 3000, 30000, 3000000 };
        for (int k = 0; k < 3; k++) {
            int shown = 1000, target = 1000 + GAP[k], prev = shown;
            while (shown < target && frames[k] < 400) {
                shown = boardTallyNext(shown, target); frames[k]++;
                if (shown <= prev || shown > target) never = false;
                prev = shown;
            }
            if (shown != target) ends = false;
        }
        CHECK("the tally count always rises, never passes the target and arrives", never && ends);
        CHECK("a 3000-point shelf tallies in about half a second, a 30000-point one in under a second", frames[0] >= 20 && frames[0] <= 45 && frames[1] <= 60 && frames[2] <= 100);
        CHECK("the tally moves a sixth of the gap, at least 10 a frame, and stops at the target", boardTallyNext(100, 105) == 105 && boardTallyNext(100, 130) == 110 && boardTallyNext(100, 700) == 200);
        int o[3];
        boardTallySplit(0, 1000, 500, 400, o);   CHECK("tally 0: every row is 0", o[0] == 0 && o[1] == 0 && o[2] == 0);
        boardTallySplit(600, 1000, 500, 400, o); CHECK("a partial tally fills the shelf bonus first", o[0] == 600 && o[1] == 0 && o[2] == 0);
        boardTallySplit(1300, 1000, 500, 400, o); CHECK("then the speed bonus", o[0] == 1000 && o[1] == 300 && o[2] == 0);
        boardTallySplit(1800, 1000, 500, 400, o); CHECK("then the peel bonus", o[0] == 1000 && o[1] == 500 && o[2] == 300);
        boardTallySplit(99999, 1000, 500, 400, o); CHECK("a finished tally shows every bonus in full", o[0] == 1000 && o[1] == 500 && o[2] == 400);
        boardTallySplit(-5, 1000, 0, 0, o);       CHECK("a negative tally clamps to 0 and a zero bonus stays 0", o[0] == 0 && o[1] == 0 && o[2] == 0);
        boardTallySplit(1000, 1000, 0, 400, o);   CHECK("an empty speed bonus is skipped", o[0] == 1000 && o[1] == 0 && o[2] == 0);
    }

    // ---- per-segment refill: the gems under a hole come back
    boardOf('e');
    set(0, 4, CELL_HOLE, 0); set(0, 5, CELL_EMPTY, 0); set(0, 6, CELL_EMPTY, 0);
    boardDebugFireStep(&g);   // no flames: just the gravity pass
    CHECK("refill below a hole", st(0, 4) == CELL_HOLE && st(0, 5) == CELL_TILE && st(0, 6) == CELL_TILE && st(0, 7) == CELL_TILE &&
          g.cell[0][6].yoff < 0 && g.cell[0][5].yoff < g.cell[0][6].yoff && g.cell[0][7].letter == 'e' - 'a');
    boardOf('e');
    set(0, 2, CELL_SECRET, 'b'); set(0, 3, CELL_EMPTY, 0); set(0, 4, CELL_TILE, 'c'); set(0, 5, CELL_EMPTY, 0);
    boardDebugFireStep(&g);
    CHECK("segment under a diamond compacts then refills from its top",
          st(0, 2) == CELL_SECRET && st(0, 3) == CELL_TILE && g.cell[0][3].yoff < 0 && g.cell[0][5].letter == 'c' - 'a' && g.cell[0][4].yoff < 0 && countState(CELL_EMPTY) == 0);

    // ---- a word is a turn: heat by length, the cleared cells refill before the fire moves
    boardOf('e'); plantWord();
    set(0, 1, CELL_BURN, 'a'); set(0, 2, CELL_TILE, 'b'); set(0, 3, CELL_TILE, 'e'); set(0, 4, CELL_TILE, 'd');
    g.burnEvery = 99; g.burnTimer = 0;
    boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3); boardTryAddToChain(&g, 0, 4);
    gained = boardSubmit(&g);
    CHECK("a flame hangs over the word cleared beneath it (gems refill under it)",
          gained > 0 && st(0, 1) == CELL_BURN && st(0, 2) == CELL_TILE && st(0, 3) == CELL_TILE && st(0, 4) == CELL_TILE && g.cell[0][2].yoff < 0 && countState(CELL_BURN) == 1);
    boardOf('e'); plantWord();
    set(0, 1, CELL_BURN, 'a'); set(0, 2, CELL_TILE, 'b'); set(0, 3, CELL_TILE, 'e'); set(0, 4, CELL_TILE, 'd');
    g.burnEvery = 1; g.burnTimer = 0;
    boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3); boardTryAddToChain(&g, 0, 4);
    gained = boardSubmit(&g);
    CHECK("three-letter word: +3 heat, one turn", gained > 0 && g.turn == 1 && g.heat == 3 && g.fail == FAIL_NONE);
    CHECK("no chimney through your own word: the flame burns the refilled gem one row down",
          st(0, 1) == CELL_TILE && st(0, 2) == CELL_BURN && countState(CELL_BURN) == 1 && countState(CELL_EMPTY) == 0);

    // ---- spawn skips holes and ignites the topmost tile
    boardOf('e'); plantWord();
    for (int c = 0; c < COLS; c++) set(c, 0, CELL_HOLE, 0);
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    g.heatThreshold = 3; g.heat = 1;
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    gained = boardSubmit(&g);
    bool rowOneFlame = false;
    for (int c = 0; c < COLS; c++) if (st(c, 1) == CELL_BURN) rowOneFlame = true;
    CHECK("spawn skips the holes in row 0 and lights row 1",
          gained > 0 && g.heat == 0 && countState(CELL_BURN) == 1 && rowOneFlame && countState(CELL_HOLE) == COLS &&
          g.fireN == 1 && g.fireR[0] == 1 && st(g.fireC[0], 1) == CELL_BURN);

    // ---- combo: words in a row without a peel score 10% more each, up to +50%; a peel breaks the streak
    {
        bool pct = boardComboPct(0) == 0 && boardComboPct(1) == 10 && boardComboPct(5) == 50 && boardComboPct(6) == 50 && boardComboPct(99) == 50 && boardComboPct(-3) == 0;
        CHECK("combo bonus: 0, 10, 20, 30, 40, 50 then capped", pct && boardComboPct(2) == 20 && boardComboPct(3) == 30 && boardComboPct(4) == 40);
        boardOf('e'); plantWord();
        int plain = 0, got[8] = {0}, prevs[8] = {0};
        for (int k = 0; k < 8; k++) {
            set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
            g.ledgerN = 0; g.ledgerHead = 0;                    // no repeat penalty muddying the numbers
            boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
            prevs[k] = boardChainScore(&g); got[k] = boardSubmit(&g);
            if (k == 0) plain = got[0];
        }
        bool streakOk = true;
        for (int k = 0; k < 8; k++) if (got[k] != plain + plain * boardComboPct(k) / 100 || prevs[k] != got[k]) streakOk = false;
        CHECK("a streak of eight words pays 100, 110 ... 150, 150, 150 percent, and the panel preview says the same", streakOk && g.combo == 8 && g.bestCombo == 8);
        boardPeel(&g, 3, 3);
        CHECK("a peel resets the combo (the best of the shelf stays)", g.combo == 0 && g.bestCombo == 8);
        set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd'); g.ledgerN = 0; g.ledgerHead = 0;
        boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
        CHECK("after the peel the next word is back to the plain score", boardSubmit(&g) == plain && g.combo == 1);
        memset(&g, 0, sizeof g); g.mode = MODE_CLASSIC; g.shelf = 3; g.combo = 4; g.bestCombo = 4; boardNewShelf(&g);
        CHECK("a new shelf starts with no combo", g.combo == 0 && g.bestCombo == 0 && g.hints == HINTS_PER_SHELF && g.shuffles == SHUFFLES_PER_SHELF);
    }
    // ---- pass-letter streak: pass letters found by consecutive peels pay 100 x shelf more per step (1, 2, 3 steps, then capped);
    // a hole or a scorch resets the run, a word does not; the bonus is paid by the caller (main.c, the bot) from lastStreakBonus
    {
        CHECK("streak bonus: 0 for the first, then 1, 2, 3 steps of 100 x shelf, capped",
              boardStreakBonus(5, 0) == 0 && boardStreakBonus(5, 1) == 0 && boardStreakBonus(5, 2) == 500 && boardStreakBonus(5, 3) == 1000 &&
              boardStreakBonus(5, 4) == 1500 && boardStreakBonus(5, 5) == 1500 && boardStreakBonus(5, 99) == 1500 && boardStreakBonus(1, 4) == 300 && boardStreakBonus(-2, 3) <= 0);
        // a six-letter pass in the bottom row of a quiet board: peel it letter by letter
        boardOf('e'); strcpy(g.pass, "abcdef"); g.passLen = 6; g.shelf = 4;
        plantWord();
        for (int i = 0; i < 6; i++) g.back[i][ROWS - 1] = (u8)(i + 1);
        int paid = 0, bonus[6] = {0};
        for (int i = 0; i < 6; i++) { int pr = boardPeel(&g, i, ROWS - 1); bonus[i] = g.lastStreakBonus; paid += bonus[i]; if (pr != 2) paid = -999999; }
        CHECK("six pass letters in a row pay 0, 400, 800, 1200, 1200, 1200 at shelf 4 and the streak stands at six",
              bonus[0] == 0 && bonus[1] == 400 && bonus[2] == 800 && bonus[3] == 1200 && bonus[4] == 1200 && bonus[5] == 1200 && paid == 4800 && g.hitStreak == 6 && g.bestHitStreak == 6);
        // a plain hole resets the run; a word in between does not
        boardOf('e'); strcpy(g.pass, "abcd"); g.passLen = 4; g.shelf = 2;
        for (int i = 0; i < 4; i++) g.back[i][ROWS - 1] = (u8)(i + 1);
        plantWord();
        boardPeel(&g, 0, ROWS - 1); boardPeel(&g, 1, ROWS - 1);
        CHECK("two pass letters in a row: the second pays a step, the streak is 2", g.hitStreak == 2 && g.lastStreakBonus == 200);
        set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
        boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
        boardSubmit(&g);
        CHECK("a word between two peels does not break the streak", g.hitStreak == 2 && g.combo == 1);
        boardPeel(&g, 2, ROWS - 1);
        CHECK("the next pass letter after the word pays the third step", g.hitStreak == 3 && g.lastStreakBonus == 400 && g.bestHitStreak == 3);
        boardOf('e'); strcpy(g.pass, "abcd"); g.passLen = 4; g.shelf = 2; plantWord();
        for (int i = 0; i < 4; i++) g.back[i][ROWS - 1] = (u8)(i + 1);
        boardPeel(&g, 0, ROWS - 1); boardPeel(&g, 6, 0);
        CHECK("a plain hole resets the streak and pays nothing (the best stays)", g.hitStreak == 0 && g.lastStreakBonus == 0 && g.bestHitStreak == 1);
        boardPeel(&g, 1, ROWS - 1);
        CHECK("after a hole the next pass letter starts a new run: streak 1, no bonus", g.hitStreak == 1 && g.lastStreakBonus == 0);
        // a scorch (peeling under a flame) also resets it
        boardOf('e'); strcpy(g.pass, "abcd"); g.passLen = 4; g.shelf = 2; plantWord();
        for (int i = 0; i < 4; i++) g.back[i][ROWS - 1] = (u8)(i + 1);
        g.hitStreak = 3; set(5, 2, CELL_BURN, 'e'); g.fail = 0;
        boardPeel(&g, 5, 3);
        CHECK("peeling under a flame resets the streak", g.hitStreak == 0 && g.lastStreakBonus == 0);
        // a new shelf starts clean
        memset(&g, 0, sizeof g); g.mode = MODE_CLASSIC; g.shelf = 3; g.hitStreak = 4; g.bestHitStreak = 4; g.lastStreakBonus = 300; boardNewShelf(&g);
        CHECK("a new shelf starts with no streak", g.hitStreak == 0 && g.bestHitStreak == 0 && g.lastStreakBonus == 0);
        // it cannot be farmed: a pass has at most 9 letters and each pays once, so one shelf pays at most
        int most = 0;
        for (int n = 1; n <= 9; n++) most += boardStreakBonus(24, n);
        CHECK("the most a shelf can ever pay is bounded by its letters: 9 letters at shelf 24 pay 100 x 24 x 24 steps", most == 100 * 24 * (1 + 2 + 3 * 6));
    }
    // ---- a word past the turn limit pays a tenth (a burning shelf cannot be farmed)
    {
        boardOf('e'); plantWord();
        set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
        boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
        int normal = boardChainScore(&g);
        g.turn = OVERTIME_TURNS - 1;                          // this is turn 24, the last one inside the limit
        int atLimit = boardChainScore(&g);
        g.turn = OVERTIME_TURNS;                              // turn 25 is the first overtime turn
        int late = boardChainScore(&g), paid = boardSubmit(&g);
        CHECK("words past the turn limit pay a tenth, and the panel preview says so", normal >= 50 && atLimit == normal && late == normal / OVERTIME_SCORE_DIV && paid == late && late >= 1);
        boardOf('e'); plantWord(); g.lockdown = true; g.pulseEvery = 99; g.turn = OVERTIME_TURNS_LOCKDOWN;
        set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
        boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
        CHECK("the same in Lockdown from turn 17", boardChainScore(&g) == normal / OVERTIME_SCORE_DIV);
    }
    // ---- the twin rule: of every eight ignitions twinEighths light two columns, the first ones of each eight
    boardOf('e'); plantWord();
    set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
    g.heatThreshold = 3; g.heat = 2; g.lockdown = true; g.lockTier = 2; g.pulseEvery = 4; g.twinEighths = 8;
    boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2); boardTryAddToChain(&g, 0, 3);
    boardSubmit(&g);
    CHECK("twin ignition (eight in eight) lights two different columns", countState(CELL_BURN) == 2 && g.fireN == 2 && g.fireC[0] != g.fireC[1] && g.fireR[0] == 0 && g.fireR[1] == 0 && g.ignitions == 1);
    {
        int pattern = 0;      // which of the first eight ignitions of a shelf with twinEighths 3 lit two flames
        for (int k = 0; k < 8; k++) {
            boardOf('e'); plantWord();
            g.heatThreshold = 3; g.heat = 3; g.twinEighths = 3; g.ignitions = k;
            int before = countState(CELL_BURN);
            boardPeel(&g, 2, 2);
            if (countState(CELL_BURN) - before == 2) pattern |= 1 << k;
        }
        CHECK("twinEighths 3: ignitions 1, 2 and 3 of each eight are twins", pattern == 0x07);
        boardOf('e'); plantWord(); g.heatThreshold = 3; g.heat = 3; g.twinEighths = 0;
        boardPeel(&g, 2, 2);
        CHECK("twinEighths 0: a single flame", countState(CELL_BURN) == 1);
        bool ramp = true; int prev = 0;
        for (int sh = 1; sh <= 40; sh++) { int k = boardTwinEighths(sh); if (k < prev || k > 8 || (sh < TWIN_FIRE_FROM_SHELF && k) || (sh == TWIN_FIRE_FROM_SHELF && k != 1)) ramp = false; prev = k; }
        CHECK("the twin share only rises: none before shelf 11, one in eight at 11, all eight from shelf 25", ramp && boardTwinEighths(10) == 0 && boardTwinEighths(11) == 1 && boardTwinEighths(24) == 7 && boardTwinEighths(25) == 8 && boardTwinEighths(60) == 8);
    }
    // ---- fair ignition: a column with no flame is lit before one that already burns
    {
        int stacked = 0;
        for (int k = 0; k < 60; k++) {
            boardOf('e'); plantWord();
            boardSeed(100 + k);
            for (int c = 0; c < COLS - 1; c++) set(c, 3, CELL_BURN, 'e');      // six columns burn; column 6 is clear
            g.heatThreshold = 3; g.heat = 3; g.twinEighths = 0;
            boardPeel(&g, 6, 3);
            int flames6 = 0; for (int r = 0; r < ROWS; r++) if (st(6, r) == CELL_BURN) flames6++;
            int total = countState(CELL_BURN);
            if (flames6 != 1 || total < 7) stacked++;
        }
        CHECK("a new flame goes to a column that has none (no stacks while one is free)", stacked == 0);
        boardOf('e'); plantWord();
        for (int c = 0; c < COLS; c++) if (c != 6) set(c, 4, CELL_BURN, 'e');
        for (int r = 0; r < 3; r++) set(6, r, CELL_BURN, 'e');
        g.heatThreshold = 3; g.heat = 3; g.twinEighths = 0;
        boardPeel(&g, 3, 2);
        CHECK("with every column burning a second flame still lights (no dead ends)", countState(CELL_BURN) >= 10);
    }
    // ---- overtime keeps the heat over the line and lights as many gems as it fills the meter
    {
        boardOf('e'); plantWord();
        g.turn = 40; g.overtime = true; g.heatThreshold = 3; g.heat = 7; g.twinEighths = 0;     // peel: +1 peel +1 overtime(+1 + 16/12) -> 7 + 1 + 2 = 10
        boardPeel(&g, 2, 2);
        int expect = (7 + boardPeelHeat(false) + 1 + (g.turn - boardOvertimeTurns(false)) / OVERTIME_HEAT_STEP);
        CHECK("overtime: three flames from heat 10 on a meter of 3, one heat left over", expect == 10 && countState(CELL_BURN) == 3 && g.heat == 1);
        boardOf('e'); plantWord();
        g.turn = 3; g.heatThreshold = 3; g.heat = 4; g.twinEighths = 0;
        boardPeel(&g, 2, 2);
        CHECK("outside overtime the extra heat is still lost", countState(CELL_BURN) == 1 && g.heat == 0);
        bool ot = boardOvertimeTurns(false) == OVERTIME_TURNS;
        Game o; memset(&o, 0, sizeof o); o.turn = OVERTIME_TURNS + OVERTIME_HEAT_STEP;     // the turn after next is 1 + 1 heat past the step
        CHECK("overtime heat: +1 for the first twelve turns past the limit, then +2", ot && boardTurnHeat(&o, 0) == 1 + (OVERTIME_HEAT_STEP + 1) / OVERTIME_HEAT_STEP && boardTurnHeat(&(Game){ .turn = OVERTIME_TURNS }, 0) == 1);
    }

    // ---- heat clamps to threshold-1 when nothing can burn (all diamonds)
    boardOf('e');
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) set(c, r, CELL_SECRET, 'e');
    set(1, 1, CELL_SECRET, 'b'); set(1, 2, CELL_SECRET, 'e'); set(1, 3, CELL_SECRET, 'd');
    g.heatThreshold = 3; g.heat = 3;
    boardTryAddToChain(&g, 1, 1); boardTryAddToChain(&g, 1, 2); boardTryAddToChain(&g, 1, 3);
    gained = boardSubmit(&g);
    CHECK("no tile to light: heat clamps to threshold - 1", gained > 0 && g.heat == 2 && countState(CELL_BURN) == 0 && g.fireN == 0 && g.fail == FAIL_NONE);

    // ---- overtime and the Lockdown pulse
    boardOf('e'); plantWord();
    g.turn = 30;
    boardPeel(&g, 2, 2);
    CHECK("overtime past turn 24 adds heat", g.turn == 31 && g.heat == 2 && g.overtime);
    boardOf('e'); plantWord();
    g.lockdown = true; g.pulseEvery = 3; g.turn = 2;
    boardPeel(&g, 2, 2);
    CHECK("Lockdown pulse every pulseEvery turns", g.turn == 3 && g.heat == 4 && !g.overtime);

    // ---- dfsWords depth 5: a board whose only word is five letters long still has words. BUILD down a column of X holds no
    // shorter word on its path (no BUI, UIL, ILD, BUIL or UILD): replacing any one letter by X leaves a dead board, so the
    // search that finds it must reach five letters (it would fail if the search stopped at three or four).
    boardOf('x');
    for (int i = 0; i < 5; i++) set(2, 1 + i, CELL_TILE, "build"[i]);
    CHECK("boardHasWords finds a five-letter word (and only that one)", boardHasWords(&g) && boardWordOk("build", 5));
    {
        bool deadWhenBroken = true;
        for (int k = 0; k < 5; k++) {
            boardOf('x');
            for (int i = 0; i < 5; i++) set(2, 1 + i, CELL_TILE, i == k ? 'x' : "build"[i]);
            if (boardHasWords(&g)) deadWhenBroken = false;
        }
        CHECK("... and the board is dead once any one of its five letters is an X", deadWhenBroken);
    }

    // ---- the dead-board search counts gems, not letters: a Qu gem next to a vowel is two gems (QUA, 3 letters), which a
    // chain cannot submit (it needs three gems), so a board whose only word is that does not count as alive
    boardOf('x');
    set(3, 3, CELL_TILE, 'q'); set(3, 4, CELL_TILE, 'a');
    {
        bool quaWord = boardWordOk("qua", 3);
        CHECK("Qu + A spells a three-letter word (the premise)", quaWord && langQuTile());
        CHECK("... but it is two gems: the board is dead", !boardHasWords(&g));
        set(3, 5, CELL_TILE, 'd');                          // QUAD is three gems
        CHECK("... and QUA + D (three gems) is alive again", boardWordOk("quad", 4) && boardHasWords(&g));
    }

    // ---- a found pass letter Q is the plain letter, not the Qu gem: it chains as one letter, the pass's own U follows it
    boardOf('x');
    set(3, 3, CELL_SECRET, 'q'); set(3, 4, CELL_SECRET, 'u'); set(3, 5, CELL_TILE, 'i'); set(3, 6, CELL_TILE, 't');
    {
        char qw[16];
        for (int r = 3; r <= 6; r++) boardChainTouch(&g, 3, r, r == 3);
        boardChainWord(&g, qw);
        CHECK("pass diamonds Q, U then I, T spell QUIT (not QUUIT)", g.chainLen == 4 && !strcmp(qw, "quit"));
        boardClearChain(&g);
        set(3, 3, CELL_TILE, 'q');
        for (int r = 3; r <= 6; r++) boardChainTouch(&g, 3, r, r == 3);
        boardChainWord(&g, qw);
        CHECK("a Qu tile still spells two letters: Qu, U, I, T is QUUIT", !strcmp(qw, "quuit") && boardChainTouch(&g, 3, 6, false) == CT_IGNORED);
    }

    // ---- shelf thresholds
    S.fire = FIRE_NORMAL;
    memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC;
    g.shelf = 1; boardNewShelf(&g);
    bool s1 = g.heatThreshold == 10 && g.burnEvery == 2 && !g.lockdown && g.lockTier == 0;
    g.shelf = 4; boardNewShelf(&g);   // shelf 4 is a twist shelf: DAMP slows the fire and lowers the meter
    bool s4 = (g.twist == TWIST_DAMP ? (g.heatThreshold == 6 && g.burnEvery == 2) : (g.heatThreshold == 8 && g.burnEvery == 1)) && !g.lockdown;
    g.shelf = 6; boardNewShelf(&g);
    bool s6 = g.heatThreshold == 8 && g.burnEvery == 1 && g.lockdown && g.lockTier == 0 && g.pulseEvery == 6 && g.twinEighths == 0;   // the first Lockdown shelf: the ladder's 7 plus one
    g.shelf = 12; boardNewShelf(&g);
    bool s12 = g.heatThreshold == 4 && g.lockTier == 2 && g.pulseEvery == 4 && g.twinEighths == 1;
    g.shelf = 20; boardNewShelf(&g);
    bool s20 = g.heatThreshold == 4 && g.lockTier == 3 && g.pulseEvery == 3 && g.twinEighths == 5;
    CHECK("shelf thresholds 1/4/6/12/20", s1 && s4 && s6 && s12 && s20);
    {
        static const int want[12] = { 10, 10, 9, 8, 7, 8, 6, 6, 5, 5, 5, 4 };   // shelf 6 holds one more than the ladder's 7 (the Lockdown ramp)
        bool meter = true, mono = true; int prevT = 99;
        for (int sh = 1; sh <= 30; sh++) {
            ShelfRules r; boardShelfRules(sh, &r);
            if (r.threshold != want[sh > 12 ? 11 : sh - 1]) meter = false;
            if (r.threshold > prevT && sh != LOCKDOWN_FROM_SHELF) mono = false;       // never growing, but for the first Lockdown shelf's extra step
            prevT = r.threshold;
        }
        CHECK("the meter by shelf: 10 10 9 8 7 8 6 6 5 5 5 then 4, never growing but for the first Lockdown shelf", meter && mono);
        // the Lockdown ramp's second half: overtime starts at turn 24 on shelf 6, 22, 20, 18, then 16 for good; Classic stays 24
        bool ot = boardOvertimeFor(1, false) == 24 && boardOvertimeFor(30, false) == 24 && boardOvertimeFor(6, true) == 24 && boardOvertimeFor(7, true) == 22 &&
                  boardOvertimeFor(8, true) == 20 && boardOvertimeFor(9, true) == 18 && boardOvertimeFor(10, true) == 16 && boardOvertimeFor(40, true) == 16 && boardOvertimeFor(1, true) == 16;
        CHECK("Lockdown overtime starts at turn 24, 22, 20, 18 on shelves 6 to 9 and 16 from shelf 10; Classic 24", ot && boardOvertimeTurns(true) == 16 && boardOvertimeTurns(false) == 24);
        Game o2; memset(&o2, 0, sizeof o2); o2.lockdown = true; o2.pulseEvery = 0; o2.shelf = 6; o2.turn = 20;
        bool early = boardTurnHeat(&o2, 0) == 0;                                       // turn 21 on shelf 6: still inside the limit
        o2.turn = 24; bool late6 = boardTurnHeat(&o2, 0) == 1;                          // turn 25: the first overtime turn
        o2.shelf = 10; o2.turn = 16; bool at10 = boardTurnHeat(&o2, 0) == 1;            // shelf 10 and up: turn 17
        o2.shelf = 8; o2.turn = 19; bool at8 = boardTurnHeat(&o2, 0) == 0; o2.turn = 20; at8 = at8 && boardTurnHeat(&o2, 0) == 1;
        CHECK("overtime heat follows the shelf's own limit in Lockdown (shelf 6 turn 25, shelf 8 turn 21, shelf 10 turn 17)", early && late6 && at10 && at8);
    }
    int stdDay = 20260101;
    while (boardDailyMod(stdDay) != DAILYMOD_STANDARD) stdDay++;       // a STANDARD date: the base Daily rules
    g.mode = MODE_DAILY; g.dailySeed = stdDay; g.shelf = 1; boardNewShelf(&g);
    CHECK("Daily: threshold 6, fire every other turn, not Lockdown", g.heatThreshold == 6 && g.burnEvery == 2 && !g.lockdown);
    g.mode = MODE_CLASSIC; S.fire = FIRE_FAST; g.shelf = 1; boardNewShelf(&g);
    bool fast = g.heatThreshold == 8 && g.burnEvery == 1;
    S.fire = FIRE_RELAXED; g.shelf = 5; boardNewShelf(&g);
    bool relaxed = g.heatThreshold == 10 && g.burnEvery == 2;      // shelf 5: the meter 7 + 3 and the fire one turn slower
    S.fire = FIRE_FAST; g.shelf = 12; boardNewShelf(&g);           // the meter is 4 here: FAST's minus 2 would give 2, the floor holds it at 4
    bool fastFloor = g.heatThreshold == 4 && g.lockTier == 2;
    S.fire = FIRE_NORMAL;
    CHECK("FAST and RELAXED adjust the thresholds", fast && relaxed);
    CHECK("FAST never takes the meter below 4 (shelf 12 stays at 4, not 2 or 3)", fastFloor);

    // ---- letter bag (item 08): 100 letters a cycle, two of J/Q/X/Z, the rest by weight
    {
        static const u8 W[26] = {9,2,3,4,12,2,3,3,9,1,1,4,3,6,8,2,1,6,5,6,4,2,2,1,2,1};
        int count[26] = {0}, rare1 = 0, rare2 = 0, bad = 0;
        boardSeed(7); boardBagReset();
        int seq1[100], seq2[100];
        for (int i = 0; i < 100; i++) { seq1[i] = boardRandomLetter(); count[seq1[i]]++; }
        for (int l = 0; l < 26; l++) {
            bool rare = l == 9 || l == 16 || l == 23 || l == 25;
            if (rare) rare1 += count[l];
            else if (count[l] != W[l]) bad++;
        }
        int count2[26] = {0};
        for (int i = 0; i < 100; i++) { seq2[i] = boardRandomLetter(); count2[seq2[i]]++; }
        for (int l = 0; l < 26; l++) if (l == 9 || l == 16 || l == 23 || l == 25) rare2 += count2[l];
        bool rotated = true;   // the second cycle holds the other pair
        for (int l = 0; l < 26; l++) if ((l == 9 || l == 16 || l == 23 || l == 25) && count[l] && count2[l]) rotated = false;
        CHECK("bag: 100 letters per cycle by weight with exactly two of J/Q/X/Z, the pair rotating", rare1 == 2 && rare2 == 2 && bad == 0 && rotated);
        boardSeed(7); boardBagReset();
        bool same = true;
        for (int i = 0; i < 100; i++) if (boardRandomLetter() != seq1[i]) same = false;
        for (int i = 0; i < 100; i++) if (boardRandomLetter() != seq2[i]) same = false;
        CHECK("boardSeed(k) twice gives identical letter sequences", same);
        // boardRand itself is a deterministic xorshift
        boardSeed(12345); u32 a = boardRand(), b = boardRand();
        boardSeed(12345);
        CHECK("boardRand repeats after boardSeed", boardRand() == a && boardRand() == b && a != b);
    }

    // ---- vowel floor: a four-tile refill of consonants gets a vowel in its lowest new gem
    {
        int seed = 0; bool found = false;
        for (seed = 1; seed < 5000 && !found; seed++) {
            boardSeed(seed); boardBagReset();
            bool allCons = true;
            for (int i = 0; i < 4; i++) { int l = boardRandomLetter(); if (l == 0 || l == 4 || l == 8 || l == 14 || l == 20) allCons = false; }
            if (allCons) found = true;
        }
        seed--;
        CHECK("found a seed whose first four draws are consonants", found);
        boardOf('e');
        for (int r = 0; r < 4; r++) set(0, r, CELL_EMPTY, 0);
        boardSeed(seed); boardBagReset();
        boardDebugFireStep(&g);   // no flames: just the gravity refill of column 0
        int l3 = g.cell[0][3].letter;
        bool lowVowel = l3 == 0 || l3 == 4 || l3 == 8 || l3 == 14 || l3 == 20;
        int vowelsAbove = 0;
        for (int r = 0; r < 3; r++) { int l = g.cell[0][r].letter; if (l == 0 || l == 4 || l == 8 || l == 14 || l == 20) vowelsAbove++; }
        CHECK("vowel floor: the lowest of four consonant refills becomes a vowel", st(0, 3) == CELL_TILE && lowVowel && vowelsAbove == 0);
        // the swap keeps the cycle's composition: the remaining 96 draws plus the 4 on the board hold 42 vowels
        int vowels = lowVowel ? 1 : 0;
        for (int i = 0; i < 96; i++) { int l = boardRandomLetter(); if (l == 0 || l == 4 || l == 8 || l == 14 || l == 20) vowels++; }
        CHECK("vowel floor swap preserves the bag's composition (42 vowels a cycle)", vowels == 42);
    }

    // ---- the pass library: shape, validity, no repeats, content ceiling
    {
        int themes = poolThemeCount();
        CHECK("pass library has 40 themes", themes == 40);
        bool names = true, cover = true, valid = true, dups = true, clean = true, total3k = true, early = true;
        int total = 0;
        static const char *const NEVER[] = { "ass", "anal", "anus", "tits", "boob", "sex", "dyke", "fag", "nude", "naked",
                                             "shit", "piss", "cunt", "cock", "dick", "bitch", "whore", "slut", "rape", "porn" };
        for (int t = 0; t < themes; t++) {
            int nl = strlen(poolName(t));
            if (nl < 3 || nl > 7) names = false;
            for (int len = POOL_MIN_LEN; len <= POOL_MAX_LEN; len++) {
                int n = poolCount(t, len);
                if (len <= 6 && n < 8 && strcmp(poolName(t), "LEXICON")) { cover = false; printf("   %s has %d words of length %d\n", poolName(t), n, len); }
                total += n;
                for (int i = 0; i < n; i++) {
                    char pw[12], pv[12];
                    poolWord(t, len, i, pw);
                    if ((int)strlen(pw) != len || dictLookup(pw, len) == 0) { valid = false; printf("   %s: %s not a dictionary word\n", poolName(t), pw); }
                    for (int j = i + 1; j < n; j++) { poolWord(t, len, j, pv); if (!strcmp(pw, pv)) dups = false; }
                    for (unsigned k = 0; k < sizeof(NEVER) / sizeof(NEVER[0]); k++) if (!strcmp(pw, NEVER[k])) clean = false;
                }
            }
        }
        total3k = total >= 17500;
        CHECK("theme names are 3 to 7 letters (they sit in a 32 character intro line)", names);
        CHECK("every theme but LEXICON has at least 8 words at each length 4..6", cover);
        CHECK("every pass word is a dictionary word of its stored length", valid);
        CHECK("no theme repeats a word at one length", dups);
        CHECK("the library holds at least 17500 pass words", total3k);
        CHECK("no strong profanity is in the library (ceiling: holy damn crappola moobs)", clean);
        bool mild = false;
        for (int t = 0; t < themes; t++) if (!strcmp(poolName(t), "CURSES")) {
            char pw[12]; int hit = 0;
            static const char *const FOUR[] = { "holy", "damn", "crappola", "moobs" };
            for (int f = 0; f < 4; f++) for (int i = 0; i < poolCount(t, (int)strlen(FOUR[f])); i++) { poolWord(t, (int)strlen(FOUR[f]), i, pw); if (!strcmp(pw, FOUR[f])) hit++; }
            mild = hit == 4;
        }
        CHECK("the CURSES theme carries holy, damn, crappola and moobs", mild);
        bool pickAll = true;
        for (int sh = 1; sh <= 80; sh++) {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = sh; boardNewShelf(&g);
            char pw[12];
            bool inPool = false;
            for (int i = 0; i < poolCount(g.passTheme, g.passLen); i++) { poolWord(g.passTheme, g.passLen, i, pw); if (!strcmp(pw, g.pass)) inPool = true; }
            if (!inPool || (int)strlen(g.pass) != g.passLen || g.passTheme != (sh - 1) % themes) pickAll = false;
        }
        CHECK("shelves 1..80 cycle through all 40 themes and always pick a pool word", pickAll);
        bool lately = true;   // twenty passes from one theme and length: the last eight are never repeated
        {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = 1;
            char hist[40][12];
            for (int k = 0; k < 40; k++) {
                boardNewShelf(&g); strcpy(hist[k], g.pass);
                for (int b = k - 8 < 0 ? 0 : k - 8; b < k; b++) if (!strcmp(hist[b], g.pass)) lately = false;
            }
        }
        CHECK("a pass is never one of the previous eight in the same theme", lately);
        // familiarity window: shelf s only reaches the first 48 + 24 s words of a pool
        for (int k = 0; k < 60 && early; k++) {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = 28 + 0 * k; boardNewShelf(&g);   // TRAITS, 6 letters
            int idx = -1; char pw[12];
            for (int i = 0; i < poolCount(g.passTheme, g.passLen); i++) { poolWord(g.passTheme, g.passLen, i, pw); if (!strcmp(pw, g.pass)) idx = i; }
            if (idx < 0 || idx >= 48 + 24 * 28) early = false;
        }
        CHECK("a shelf-28 pass comes from the first 720 words of its pool", early);
    }

    // ---- pass pools: shelf 2 draws a 4-letter INK word whatever the recent ring holds
    {
        bool ok4 = true, theme1 = true;
        for (int variant = 0; variant < 6; variant++) {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = 2;
            for (int i = 0; i < 8; i++) {
                if (variant == 1) g.recentPass[i] = PASS_KEY(1, 4, i);            // the first eight 4-letter INK words
                if (variant == 2) g.recentPass[i] = PASS_KEY(1, 4, i & 3);        // four of them, twice over
                if (variant == 3) g.recentPass[i] = PASS_KEY(1, 4, 3);            // one word eight times
                if (variant == 4) g.recentPass[i] = PASS_KEY(i & 7, 4, 0);        // one word of every early pool
                if (variant == 5) g.recentPass[i] = (u32)(i * 7919 + 5);          // garbage
            }
            for (int k = 0; k < 20; k++) {
                boardNewShelf(&g);
                if (g.passLen != 4) ok4 = false;
                if (g.passTheme != 1) theme1 = false;
            }
        }
        CHECK("shelf 2 pass has 4 letters and theme INK for every recentPass state", ok4 && theme1);
        memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = 1; boardNewShelf(&g);
        CHECK("shelf 1 pass: 4 letters from BINDERY", g.passLen == 4 && g.passTheme == 0 && strcmp(boardPassTheme(&g), "BINDERY") == 0 && g.twist == TWIST_NONE);
        bool distinct = false; char firstPass[12]; strcpy(firstPass, g.pass);
        for (int k = 0; k < 2; k++) { boardNewShelf(&g); if (strcmp(g.pass, firstPass)) distinct = true; }
        CHECK("three shelf-1 picks in a row rotate through the pool", distinct);
        bool lens = true;
        int want[] = {0, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 7, 8, 8};
        for (int sh = 1; sh <= 14; sh++) {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = sh; boardNewShelf(&g);
            int extra = g.twist == TWIST_BURIED ? 1 : 0;
            // the nearest length present in the pool stands in if a theme lacks the target
            int target = want[sh] + extra, got = g.passLen;
            bool near = got == target || (got == target - 1) || (got == target + 1) || (got == target + 2);
            if (!near || g.passTheme != (sh - 1) % poolThemeCount()) { lens = false; printf("   shelf %d: %s (%d, want %d)\n", sh, g.pass, got, target); }
        }
        CHECK("pass length climbs with the shelf (4,4,5,5,5,6,6,6,7,7,7,7,8,8) within the pool's nearest length", lens);
    }

    // ---- Daily: the same date gives the same board, pass and refills; no twist
    {
        Game a, b;
        memset(&a, 0, sizeof(a)); a.mode = MODE_DAILY; a.dailySeed = 20260314; a.shelf = 1; boardNewShelf(&a);
        memset(&b, 0, sizeof(b)); b.mode = MODE_DAILY; b.dailySeed = 20260314; b.shelf = 1; boardNewShelf(&b);
        bool same = strcmp(a.pass, b.pass) == 0 && memcmp(a.back, b.back, sizeof(a.back)) == 0;
        for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (a.cell[c][r].letter != b.cell[c][r].letter) same = false;
        CHECK("Daily: identical board, back layer and pass for the same date", same && a.twist == TWIST_NONE && (a.passLen == 5 || a.passLen == 6 || a.passLen == 7));
        memset(&b, 0, sizeof(b)); b.mode = MODE_DAILY; b.dailySeed = 20260315; b.shelf = 1; boardNewShelf(&b);
        bool differ = false;
        for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (a.cell[c][r].letter != b.cell[c][r].letter) differ = true;
        CHECK("Daily: the next day is a different board", differ);
    }

    // ---- twists: shelves 4, 7, 10 ... (Classic only); INK SPILL holes, BURIED depth, DAMP fire
    {
        int seen[4] = {0}, bad = 0, inkBad = 0, buriedBad = 0, dampBad = 0;
        for (int k = 0; k < 60; k++) {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = 4 + 3 * (k % 4); boardNewShelf(&g);
            if (g.twist < 1 || g.twist > 3) { bad++; continue; }
            seen[g.twist]++;
            if (g.twist == TWIST_INK) {
                int holes = 0, holeBack = 0, holeRow = 0;
                for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (st(c, r) == CELL_HOLE) {
                    holes++; if (g.back[c][r]) holeBack++; if (r < 2 || r > 6) holeRow++; if (g.scorched[c][r]) holeBack++;
                }
                if (holes != 3 || holeBack || holeRow || !boardHasWords(&g)) inkBad++;
            } else if (countState(CELL_HOLE)) bad++;
            if (g.twist == TWIST_BURIED) {
                int minR = ROWS;
                for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (g.back[c][r] && r < minR) minR = r;
                int target = g.shelf <= 5 ? 5 : g.shelf <= 8 ? 6 : g.shelf <= 12 ? 7 : 8;
                if (minR < 5 || g.passLen < target) buriedBad++;
            }
            if (g.twist == TWIST_DAMP) {
                Game plain; memset(&plain, 0, sizeof(plain)); plain.mode = MODE_CLASSIC; plain.shelf = g.shelf + 1; boardNewShelf(&plain);
                int baseEvery = g.shelf <= 3 ? 2 : 1;
                ShelfRules br; boardShelfRules(g.shelf, &br);
                int baseThr = br.threshold;
                int wantThr = baseThr - 2; if (wantThr < 3) wantThr = 3;
                if (g.burnEvery != baseEvery + 1 || g.heatThreshold != wantThr) dampBad++;
            }
        }
        CHECK("twist shelves roll one of the three twists", bad == 0 && seen[1] && seen[2] && seen[3]);
        CHECK("INK SPILL: exactly three unscorched holes in rows 2..6 over empty back cells, words left", inkBad == 0);
        CHECK("BURIED: every pass letter in rows 5..7 and the pass one letter longer", buriedBad == 0);
        CHECK("DAMP: fire every extra turn, meter two shorter (min 3)", dampBad == 0);
        memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC;
        bool none = true;
        for (int sh = 1; sh <= 12; sh++) { g.shelf = sh; boardNewShelf(&g); if ((sh < 4 || sh % 3 != 1) && g.twist) none = false; }
        CHECK("no twist on shelves 1-3 or off the 3n+1 beat", none);
        int repeats = 0; g.lastTwist = 0;
        for (int k = 0; k < 40; k++) { g.shelf = 7; int prev = g.lastTwist; boardNewShelf(&g); if (g.twist == prev) repeats++; }
        CHECK("a repeated twist is rerolled once (fewer than a third repeat)", repeats < 14);
        g.mode = MODE_DAILY; g.dailySeed = 20260101; g.shelf = 4; boardNewShelf(&g);
        CHECK("Daily never twists", g.twist == TWIST_NONE && countState(CELL_HOLE) == 0);
        // the pass never sits above minRow: shelf 12 buries it in rows 5..7
        g.mode = MODE_CLASSIC; bool deep = true;
        for (int k = 0; k < 20; k++) {
            g.shelf = 12; boardNewShelf(&g);
            for (int c = 0; c < COLS; c++) for (int r = 0; r < 5; r++) if (g.back[c][r]) deep = false;
        }
        CHECK("shelf 12: every pass letter in rows 5..7", deep);
    }

    // ---- Daily modifiers: a hash of the date, applied before any random draw
    {
        int seen[DAILYMOD_COUNT] = {0}, bad = 0, stdBad = 0, emberBad = 0, deepBad = 0, longBad = 0, seedBad = 0, sameBad = 0, nameBad = 0;
        for (int d = 0; d < 400; d++) {
            int day = 20260101 + d / 28 * 100 + d % 28;       // 28 days a month: always a real date
            if (day % 10000 / 100 > 12) continue;
            Game a, b;
            memset(&a, 0, sizeof(a)); a.mode = MODE_DAILY; a.dailySeed = day; a.shelf = 1; boardNewShelf(&a);
            memset(&b, 0, sizeof(b)); b.mode = MODE_DAILY; b.dailySeed = day; b.shelf = 1; boardNewShelf(&b);
            int m = boardDailyMod(day);
            { u32 x = (u32)day; x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; if (m != (int)(x >> 30)) seedBad++; }   // the guide's formula
            if (a.dailyMod != m) bad++;
            seen[m]++;
            bool same = strcmp(a.pass, b.pass) == 0 && memcmp(a.back, b.back, sizeof(a.back)) == 0 && a.dailyMod == b.dailyMod;
            for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (a.cell[c][r].letter != b.cell[c][r].letter) same = false;
            if (!same) sameBad++;
            if (a.twist != TWIST_NONE || a.lockdown) bad++;
            int minRow = ROWS;
            for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (a.back[c][r] && r < minRow) minRow = r;
            if (m == DAILYMOD_STANDARD && (a.heatThreshold != 6 || a.burnEvery != 2 || minRow < 3)) stdBad++;
            if (m == DAILYMOD_EMBER && (a.heatThreshold != 9 || a.burnEvery != 1)) emberBad++;
            if (m == DAILYMOD_DEEP && (minRow < 5 || a.heatThreshold != 9 || a.burnEvery != 1)) deepBad++;
            if (m == DAILYMOD_LONG && (a.heatThreshold != 8 || a.burnEvery != 2)) longBad++;
            if (a.twinEighths != 0) bad++;
            if (m == DAILYMOD_LONG && (poolCount(a.passTheme, 7) ? a.passLen != 7 : (a.passLen < 6 || a.passLen > 8))) longBad++;
            if (m != DAILYMOD_LONG && a.passLen == 7 && poolCount(a.passTheme, 5) && poolCount(a.passTheme, 6)) longBad++;   // 5 or 6 unless the pool lacks both
            if (!boardDailyModName(m)[0]) nameBad++;
        }
        CHECK("Daily modifier: every date has one, all four occur, the board stores it", bad == 0 && seedBad == 0 && seen[0] && seen[1] && seen[2] && seen[3]);
        CHECK("Daily modifier names", !strcmp(boardDailyModName(0), "STANDARD") && !strcmp(boardDailyModName(1), "EMBER") &&
              !strcmp(boardDailyModName(2), "DEEP") && !strcmp(boardDailyModName(3), "LONG") && nameBad == 0);
        CHECK("Daily STANDARD: meter 6, fire every other turn, pass from row 3", stdBad == 0);
        CHECK("Daily EMBER: meter 9 and the fire moves every turn", emberBad == 0);
        CHECK("Daily DEEP: every pass letter in rows 5..7, meter 9, fire every turn", deepBad == 0);
        CHECK("Daily LONG: a seven-letter pass (the nearest length when the pool lacks one), meter 8", longBad == 0);
        CHECK("Daily with a modifier is still one board for everyone (same date, same board)", sameBad == 0);
        {   // the date's choices are independent draws: no alternation in pairs, no repeat five days later (the old hash
            // was an arithmetic progression: +2 on 87% of days, the same theme five days on in 41%, the same pass in 4.6%)
            enum { DAYS = 1100 };
            static int mods[DAYS], themes[DAYS], lens[DAYS]; static char passes[DAYS][12];
            int n = 0, y = 2026, mo = 1, d = 1;
            static const int ml[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
            while (n < DAYS) {
                Game a; memset(&a, 0, sizeof(a)); a.mode = MODE_DAILY; a.dailySeed = y * 10000 + mo * 100 + d; a.shelf = 1; boardNewShelf(&a);
                mods[n] = a.dailyMod; themes[n] = a.passTheme; lens[n] = a.passLen; strcpy(passes[n], a.pass); n++;
                if (++d > ml[mo - 1] + (mo == 2 && y % 4 == 0)) { d = 1; if (++mo > 12) { mo = 1; y++; } }
            }
            int plus2 = 0, same1 = 0, same5 = 0, pass5 = 0, pass1 = 0, len6 = 0;
            for (int i = 0; i + 5 < n; i++) {
                if (((mods[i + 1] - mods[i]) & 3) == 2) plus2++;
                if (themes[i + 1] == themes[i]) same1++;
                if (themes[i + 5] == themes[i]) same5++;
                if (!strcmp(passes[i + 5], passes[i])) pass5++;
                if (!strcmp(passes[i + 1], passes[i])) pass1++;
                if (lens[i] == 6) len6++;
            }
            int m5 = n - 5;
            printf("   Daily dates %d: modifier +2 next day %d%%, same theme next day %d%% / five days on %d%%, same pass five days on %d%%, six-letter %d%%\n",
                   n, plus2 * 100 / m5, same1 * 100 / m5, same5 * 100 / m5, pass5 * 100 / m5, len6 * 100 / m5);
            CHECK("Daily modifier: tomorrow's is not today's +2 (that was 87%; independent draws give 25%)", plus2 * 100 / m5 < 40);
            CHECK("Daily theme: the same theme one or five days on is rare (that was 41% five days on; independent draws give 2.5%)", same1 * 100 / m5 < 8 && same5 * 100 / m5 < 8);
            CHECK("Daily pass: the same pass one or five days on is rare (that was 4.6% five days on)", pass5 * 100 / m5 < 2 && pass1 * 100 / m5 < 2);
            CHECK("Daily length: five and six letters both come up", len6 * 100 / m5 > 20 && len6 * 100 / m5 < 80);
        }
    }

    // ---- lifetime stats: words, longest, best word, rare words, peels; a Daily replay leaves no trace
    {
        memset(&S, 0, sizeof(S)); S.music = 1;
        boardOf('e'); g.shelf = 1;
        set(0, 0, CELL_TILE, 'z'); set(0, 1, CELL_TILE, 'a'); set(0, 2, CELL_TILE, 'x');      // "zax": rare
        boardTryAddToChain(&g, 0, 0); boardTryAddToChain(&g, 0, 1); boardTryAddToChain(&g, 0, 2);
        int zaxPts = boardSubmit(&g);
        CHECK("a rare word counts in the shelf's own rareWords", g.rareWords == 1);
        CHECK("stats: a word counts, a rare word counts as rare, longest and best word are kept",
              zaxPts > 0 && S.wordsSpelled == 1 && S.rareWords == 1 && S.longestLen == 3 && !strcmp(S.longestWord, "zax") &&
              S.bestWordPts == zaxPts && !strcmp(S.bestWordTxt, "zax"));
        boardOf('e'); g.shelf = 1;
        static const char *const W = "book";
        for (int i = 0; i < 4; i++) set(1, i, CELL_TILE, W[i]);
        for (int i = 0; i < 4; i++) boardTryAddToChain(&g, 1, i);
        int bookPts = boardSubmit(&g);
        CHECK("stats: a longer word takes LONGEST, a cheaper one leaves BEST WORD",
              bookPts > 0 && S.wordsSpelled == 2 && S.longestLen == 4 && !strcmp(S.longestWord, "book") &&
              (bookPts > zaxPts ? !strcmp(S.bestWordTxt, "book") : !strcmp(S.bestWordTxt, "zax")));
        boardOf('e'); g.shelf = 1; g.practice = true;
        for (int i = 0; i < 4; i++) set(1, i, CELL_TILE, "dogs"[i]);
        for (int i = 0; i < 4; i++) boardTryAddToChain(&g, 1, i);
        int before = S.wordsSpelled;
        CHECK("stats: a practice word scores but is not counted", boardSubmit(&g) > 0 && S.wordsSpelled == before && !strcmp(S.longestWord, "book"));
        boardOf('e'); g.shelf = 1; g.passLen = 4; strcpy(g.pass, "book");
        memset(g.back, 0, sizeof(g.back)); g.back[2][2] = 1;
        set(2, 2, CELL_TILE, 'q'); set(4, 4, CELL_TILE, 'q');
        int p0 = S.peels, h0 = S.peelsHit;
        int r1 = boardPeel(&g, 4, 4), r2 = boardPeel(&g, 2, 2);
        CHECK("stats: a peel counts, a hit counts as a hit", r1 == 1 && r2 == 2 && S.peels == p0 + 2 && S.peelsHit == h0 + 1);
        g.practice = true;
        set(5, 5, CELL_TILE, 'q'); boardPeel(&g, 5, 5);
        CHECK("stats: a practice peel is not counted", S.peels == p0 + 2 && S.peelsHit == h0 + 1);
        g.back[3][3] = 1; set(3, 3, CELL_TILE, 'q');                  // a practice peel that HITS the pass: still no lifetime hit
        CHECK("stats: a practice peel that finds a pass letter is not a lifetime hit", boardPeel(&g, 3, 3) == 2 && S.peelsHit == h0 + 1 && S.peels == p0 + 2);
        memset(&S, 0, sizeof(S)); S.music = 1;
    }

    // ---- the in-game guide (item 19): every page fits, every number comes from the rules
    {
        static char pg[GUIDE_PAGES][GUIDE_MAX_LINES][GUIDE_LINE_BUF];
        int cnt[GUIDE_PAGES];
        bool fits = true, tall = true, glyphs = true, titles = true;
        for (int p = 0; p < GUIDE_PAGES; p++) {
            cnt[p] = guideLines(p, pg[p]);
            int h = 0;
            if (cnt[p] < 5 || cnt[p] >= GUIDE_MAX_LINES) fits = false;           // 5 lines at least; one slot always spare, so an overflowing page is caught
            for (int i = 0; i < cnt[p]; i++) {
                int v = guideVisibleLen(pg[p][i]);
                h += v ? GUIDE_LINE_H : GUIDE_GAP_H;
                if (v > GUIDE_MAX_CHARS) { fits = false; printf("   page %d line %d is %d characters: %s\n", p + 1, i, v, pg[p][i]); }
                char plain[GUIDE_LINE_BUF]; guideStrip(plain, pg[p][i]);
                for (const char *c = plain; *c; c++) if (*c != ' ' && fontIndex(*c) == fontIndex('~')) { glyphs = false; printf("   page %d: no glyph for '%c' in %s\n", p + 1, *c, plain); }
            }
            if (h > GUIDE_MAX_H) { tall = false; printf("   page %d is %d px tall (max %d)\n", p + 1, h, GUIDE_MAX_H); }
            if (!guideTitle(p)[0] || strlen(guideTitle(p)) * 12 > 150) titles = false;     // a 2x title stays clear of BACK and the counter
        }
        CHECK("guide: eight pages, no visible line over 38 characters", fits && GUIDE_PAGES == 8);
        CHECK("guide: every page fits its 139 px of text", tall);
        CHECK("guide: every character has a glyph, every title fits at 2x", glyphs && titles);

        // the same pages in every language: the line count, 38 visible characters a line, 139 px of lines, a glyph for every
        // character, a title that fits at 2x, and the same numbers as in English
        {
            static char pl[GUIDE_PAGES][GUIDE_MAX_LINES][GUIDE_LINE_BUF];
            bool lfits = true, ltall = true, lglyph = true, ltitle = true, lnum = true;
            for (int lg = 1; lg < LANG_COUNT; lg++) {
                uiTestLang(lg);
                for (int p = 0; p < GUIDE_PAGES; p++) {
                    int c = guideLines(p, pl[p]), h = 0;
                    // the letter-value table of SCORING is as long as the language's alphabet needs (one line more or less)
                    if (c != cnt[p] && !(guideTopic(p) == 1 && c >= cnt[p] - 1 && c <= cnt[p] + 1)) { lfits = false; printf("   lang %d page %d has %d lines, English %d\n", lg, p + 1, c, cnt[p]); }
                    for (int i = 0; i < c; i++) {
                        int v = guideVisibleLen(pl[p][i]);
                        h += v ? GUIDE_LINE_H : GUIDE_GAP_H;
                        if (v > GUIDE_MAX_CHARS) { lfits = false; printf("   lang %d page %d line %d is %d characters: %s\n", lg, p + 1, i, v, pl[p][i]); }
                        char plain[GUIDE_LINE_BUF]; guideStrip(plain, pl[p][i]);
                        for (const char *ch = plain; *ch; ch++) if (*ch != ' ' && fontIndex(*ch) == fontIndex('~')) { lglyph = false; printf("   lang %d page %d: no glyph for '%c' in %s\n", lg, p + 1, *ch, plain); }
                        // digits: the same numbers in the same order as the English line (a language may move them)
                        char pe[GUIDE_LINE_BUF]; guideStrip(pe, pg[p][i]);
                        int de = 0, dl = 0;
                        for (const char *ch = pe; *ch; ch++) if (*ch >= '0' && *ch <= '9') de += *ch - '0' + 1;
                        for (const char *ch = plain; *ch; ch++) if (*ch >= '0' && *ch <= '9') dl += *ch - '0' + 1;
                        if (guideTopic(p) == 1) {   // SCORING's alphabet-sized table moves the lines, so the COMBO line is found by its percent signs
                            char want[16];
                            if (strchr(pe, '%')) {
                                snprintf(want, sizeof want, "+%d%%", COMBO_PCT_PER_WORD);
                                if (!strstr(plain, want)) { lnum = false; printf("   lang %d page %d line %d: COMBO line lacks %s: %s\n", lg, p + 1, i, want, plain); }
                                snprintf(want, sizeof want, "%d%%", COMBO_CAP_PCT);
                                if (!strstr(plain, want)) { lnum = false; printf("   lang %d page %d line %d: COMBO line lacks %s: %s\n", lg, p + 1, i, want, plain); }
                            }
                        }
                        if (de != dl && i != 1 && guideTopic(p) != 1 && !(guideTopic(p) == 0 && i == 13)) { lnum = false; printf("   lang %d page %d line %d: digits differ from English: %s | %s\n", lg, p + 1, i, pe, plain); }
                    }
                    if (h > GUIDE_MAX_H) { ltall = false; printf("   lang %d page %d is %d px tall\n", lg, p + 1, h); }
                    if (!guideTitle(p)[0] || strlen(guideTitle(p)) * 12 > 150) { ltitle = false; printf("   lang %d title %s too wide\n", lg, guideTitle(p)); }
                }
            }
            uiTestLang(-1);
            CHECK("guide in ten languages: same line count, no visible line over 38 characters", lfits);
            CHECK("guide in ten languages: every page fits its 139 px, every title fits at 2x", ltall && ltitle);
            CHECK("guide in ten languages: every character has a glyph", lglyph);
            CHECK("guide in ten languages: the numbers are the English numbers (but the examples, which are the language's own)", lnum);
        }

        // Index by canonical topic, so navigation order cannot silently move
        // a rule assertion to a different subject.
        static char all[GUIDE_PAGES][1600];
        for (int p = 0; p < GUIDE_PAGES; p++) {
            int topic = guideTopic(p);
            all[topic][0] = 0;
            for (int i = 0; i < cnt[p]; i++) { char plain[GUIDE_LINE_BUF]; guideStrip(plain, pg[p][i]); strcat(all[topic], plain); strcat(all[topic], "|"); }
        }
        // the multiplier ladder, heat table and pass ladder as the tables give them
        char want[160], num[16];
        want[0] = 0;
        for (int a = 3; a <= MAX_CHAIN;) {
            int b = a; while (b < MAX_CHAIN && boardLenMult(b + 1) == boardLenMult(a)) b++;
            if (a > 3) strcat(want, "  ");
            sprintf(num, "%d", a); strcat(want, num);
            if (b == MAX_CHAIN) strcat(want, "+"); else if (b > a) { sprintf(num, "-%d", b); strcat(want, num); }
            sprintf(num, " X%d", boardLenMult(a)); strcat(want, num);
            a = b + 1;
        }
        CHECK("guide SCORING prints the length multiplier ladder of boardLenMult", strstr(all[1], want) != NULL && strstr(want, "9+ X4") != NULL);
        CHECK("guide SCORING prints +200 at 7 letters, +30 a letter through a flame, two diamonds",
              strstr(all[1], "7+ LETTERS ADD A FLAT +200") && strstr(all[1], "+30 PER LETTER") && strstr(all[1], "(2 MAX)"));
        CHECK("guide FIRE prints the heat table of boardHeatFor", boardHeatFor(3) == 3 && boardHeatFor(4) == 2 && boardHeatFor(5) == 1 && boardHeatFor(6) == 1 && boardHeatFor(7) == 0 && boardHeatFor(MAX_CHAIN) == 0 &&
              strstr(all[4], "3 LETTERS +3, 4 +2, 5-6 +1, 7+ FREE") != NULL);
        CHECK("guide starts with the password goal and explains the separate back layer", guideTopic(0) == 3 &&
              strstr(all[3], "PASSWORD IS HIDDEN UNDER THE GEMS") && strstr(all[3], "GEM LETTERS DO NOT TELL WHAT IS BELOW") &&
              strstr(all[3], "FIND ITS LETTERS IN ANY ORDER") && strstr(all[3], "TOP SLOTS FILL UP AUTOMATICALLY") && strstr(all[3], "NO TYPING NEEDED"));
        CHECK("guide connects words to fixed neighbor clues and safe inspection", strstr(all[3], "THE WORD'S LAST GEM LEAVES A CLUE") &&
              strstr(all[3], "HOLD L/R + SELECT: FIND A CLUE.") && strstr(all[3], "PASS LETTERS IN 6 NEIGHBOURS") &&
              strstr(all[3], "COUNT FOUND DIAMONDS TOO") && strstr(all[3], "A CLUED GEM CAN STILL HIDE A LETTER"));
        CHECK("password letters and shelf completion retain their rewards",
              boardPassLetterReward(3) == 300 && boardShelfBonus(3) == 3000 && boardSpeedBonus(2, 30) == 500 && boardSpeedBonus(2, 50) == 0);
        int kind;
        CHECK("bonus helpers: perfect, clean and none", boardPeelBonus(2, 5, 5, &kind) == 800 && kind == 2 && boardPeelBonus(2, 7, 5, &kind) == 300 && kind == 1 && boardPeelBonus(2, 8, 5, &kind) == 0 && kind == 0);
        strcpy(want, "BOOKMARKS START A RUN");
        CHECK("guide SHELVES: bookmarks, twists, Lockdown tiers, overtime from the rules",
              strstr(all[5], "3 BOOKMARKS START A RUN") && strstr(all[5], "SHELVES 4, 7, 10") && strstr(all[5], "INK SPILL: 3 HOLES") && strstr(all[5], "METER -2") && strstr(all[5], "PASS +1 LONGER") &&
              strstr(all[5], "LOCKDOWN FROM SHELF 6") && strstr(all[5], "EVERY 6 TURNS") && strstr(all[5], "SHELVES 9, 12, 15") && strstr(all[5], "FROM 11") &&
              strstr(all[5], "TURN 25 (17 FROM SHELF 10)") && boardTwistShelf(4) && boardTwistShelf(7) && !boardTwistShelf(5) && !boardTwistShelf(3));
        CHECK("guide FIRE: the three fail screens are named by the game", strstr(all[4], boardFailName(FAIL_FIRE)) && strstr(all[4], boardFailName(FAIL_SCORCH)) && strstr(all[4], boardFailName(FAIL_WORDS)) &&
              !strcmp(boardLockdownName(0), "LOCKDOWN") && !strcmp(boardLockdownName(3), "LOCKDOWN IV") && strstr(all[4], "SHELVES 1-3") != NULL);
        CHECK("guide MODES names the four Daily modifiers", strstr(all[6], "STANDARD, EMBER, DEEP, LONG") != NULL);

        // the example words are worth what the game pays: I N K (+70) and Qu I Z (+210) on a real board
        boardOf('e'); S.library = LIB_FULL; S.spelling = SPELL_BOTH;
        set(0, 0, CELL_TILE, 'i'); set(0, 1, CELL_TILE, 'n'); set(0, 2, CELL_TILE, 'k');
        bool oki = boardTryAddToChain(&g, 0, 0) && boardTryAddToChain(&g, 0, 1) && boardTryAddToChain(&g, 0, 2);
        int ink = boardChainScore(&g);
        sprintf(num, "+%d", ink);
        CHECK("guide THE BOARD: INK is worth what boardChainScore says", oki && ink == 70 && strstr(all[0], "SPELL INK, CASH IN: +70") != NULL && strstr(all[0], num) != NULL);
        boardOf('e');
        set(0, 0, CELL_TILE, 'q'); set(0, 1, CELL_TILE, 'i'); set(0, 2, CELL_TILE, 'z');
        bool okq = boardTryAddToChain(&g, 0, 0) && boardTryAddToChain(&g, 0, 1) && boardTryAddToChain(&g, 0, 2);
        int quiz = boardChainScore(&g);
        sprintf(num, "= +%d", quiz);
        CHECK("guide SCORING: Qu+I+Z is worth what boardChainScore says", okq && quiz > 0 && strstr(all[1], num) != NULL && strstr(all[1], "10+1+10 = 21") != NULL);
        CHECK("guide THE BOARD: chains go up to MAX_CHAIN", strstr(all[0], "UP TO 20") != NULL && MAX_CHAIN == 20);
        // the guide's example and the game agree on every curve
        CHECK("boardWordPoints: flame, diamonds, repeat and the long-word flat", boardWordPoints(10, 7, false, 0, false) == 10 * 3 * 10 + 200 &&
              boardWordPoints(5, 4, true, 0, false) == 5 * 10 + 120 && boardWordPoints(5, 4, false, 2, false) == 100 && boardWordPoints(5, 4, false, 9, false) == 100 && boardWordPoints(5, 4, false, 0, true) == 25);
    }

    // ---- the rule accessors the guide prints are the ones boardNewShelf sets a shelf up with
    {
        bool rok = true;
        S.fire = FIRE_NORMAL;
        for (int shelf = 1; shelf <= 24; shelf++) {
            ShelfRules r; boardShelfRules(shelf, &r);
            bool plain = false;
            for (int attempt = 0; attempt < 60 && !plain; attempt++) {      // a shelf with no twist, to see the bare rules (twist shelves have their own rule)
                memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = shelf; boardSeed(0); srand(attempt + 1); boardNewShelf(&g);
                if (g.twist == TWIST_NONE) plain = true;
                else if (g.twist == TWIST_DAMP) {
                    int thr = r.threshold - TWIST_DAMP_METER; if (thr < 3) thr = 3;
                    if (g.heatThreshold != thr || g.burnEvery != r.burnEvery + TWIST_DAMP_SLOWER) { rok = false; printf("   DAMP on shelf %d: threshold %d every %d\n", shelf, g.heatThreshold, g.burnEvery); }
                }
            }
            if (!boardTwistShelf(shelf) && !plain) rok = false;
            if (plain && (g.heatThreshold != r.threshold || g.burnEvery != r.burnEvery || g.pulseEvery != r.pulseEvery || g.lockTier != r.tier || g.lockdown != r.lockdown)) { rok = false; printf("   shelf %d rules differ\n", shelf); }
        }
        CHECK("boardShelfRules matches boardNewShelf on shelves 1..24 (and DAMP is its documented offset)", rok);
        bool dok = true;
        for (int seed = 20260101; seed < 20260101 + 400; seed++) {
            int mod = boardDailyMod(seed);
            ShelfRules r; boardDailyRules(mod, &r);
            memset(&g, 0, sizeof(g)); g.mode = MODE_DAILY; g.dailySeed = seed; g.shelf = 1; boardNewShelf(&g);
            if (g.heatThreshold != r.threshold || g.burnEvery != r.burnEvery || g.pulseEvery != r.pulseEvery || g.lockdown) dok = false;
            int top = ROWS;
            for (int c = 0; c < COLS; c++) for (int rr = 0; rr < ROWS; rr++) if (g.back[c][rr] && rr < top) top = rr;
            if (top < r.minRow) dok = false;
            if (mod == DAILYMOD_LONG && g.passLen != DAILY_LONG_LEN) dok = false;
        }
        CHECK("boardDailyRules matches boardNewShelf for every Daily modifier (meter, fire, pulse, pass depth, LONG length)", dok);
        S.fire = FIRE_NORMAL;
        memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC;
        CHECK("heat for a peel and the overtime turns", boardPeelHeat(false) == 1 && boardPeelHeat(true) == 2 && boardOvertimeTurns(false) == 24 && boardOvertimeTurns(true) == 16);
    }

    // ---- the ghost drag of the guided shelf: a real, common word along touching, chainable cells
    {
        bool hok = true; int found = 0;
        S.library = LIB_FULL; S.spelling = SPELL_BOTH;
        for (int seed = 1; seed <= 30; seed++) {
            memset(&g, 0, sizeof(g)); g.mode = MODE_CLASSIC; g.shelf = 1; srand(seed); boardNewShelf(&g);
            for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) g.cell[c][r].yoff = 0;
            u8 hc[8], hr[8];
            int n = boardHintChain(&g, hc, hr, 5);
            if (!n) continue;
            found++;
            char hw[16]; int wl = 0; bool used[COLS][ROWS] = {{false}};
            if (n < 3 || n > 5) hok = false;
            for (int i = 0; i < n; i++) {
                if (used[hc[i]][hr[i]] || !boardIsChainable(&g, hc[i], hr[i])) hok = false;
                used[hc[i]][hr[i]] = true;
                if (i) { int nc[6], nr[6], k = boardNeighbors(hc[i - 1], hr[i - 1], nc, nr); bool adj = false; for (int j = 0; j < k; j++) if (nc[j] == hc[i] && nr[j] == hr[i]) adj = true; if (!adj) hok = false; }
                int l = g.cell[hc[i]][hr[i]].letter;
                hw[wl++] = 'a' + l; if (l == 'q' - 'a') hw[wl++] = 'u';
            }
            hw[wl] = 0;
            if (dictLookup(hw, wl) != 1 || !boardWordOk(hw, wl)) { hok = false; printf("   hint %s is not a common word\n", hw); }
        }
        CHECK("boardHintChain: a common word on touching cells on 30 first shelves", hok && found >= 25);
    }
    // ---- the SELECT hint prefers a word through a flame, and the shelf has HINTS_PER_SHELF of them
    {
        boardOf('x');
        // "bed" down column 0 (rows 1..3), "cat" down column 4 (rows 1..3); the flame is the 'a' of cat
        set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
        set(4, 1, CELL_TILE, 'c'); set(4, 2, CELL_BURN, 'a'); set(4, 3, CELL_TILE, 't');
        u8 hc[8], hr[8];
        int n = boardHintChain(&g, hc, hr, 5);
        bool thru = false; for (int i = 0; i < n; i++) if (st(hc[i], hr[i]) == CELL_BURN) thru = true;
        CHECK("the hint goes through the flame when a word does", n >= 3 && thru);
        set(4, 2, CELL_TILE, 'a');                          // no flame: the first word found is a plain one
        n = boardHintChain(&g, hc, hr, 5);
        CHECK("with no flame the hint is just a common word", n == 3);
        // Hints now avoid extra fire: a five-gem word is offered ahead of an
        // unrelated three-gem one, then the ledger steers toward new words.
        boardOf('x');
        set(0, 1, CELL_TILE, 's'); set(0, 2, CELL_TILE, 't');
        set(0, 3, CELL_TILE, 'o'); set(0, 4, CELL_TILE, 'n'); set(0, 5, CELL_TILE, 'e');
        set(6, 3, CELL_TILE, 'b'); set(6, 4, CELL_TILE, 'e'); set(6, 5, CELL_TILE, 'd');
        n = boardHintChain(&g, hc, hr, 5);
        CHECK("hint favors five-gem STONE over three-gem BED", n == 5 &&
              hc[0] == 0 && hr[0] == 1 && hr[4] == 5);
        strcpy(g.ledger[0], "stone"); g.ledgerN = 1; g.ledgerHead = 1;
        n = boardHintChain(&g, hc, hr, 5);
        CHECK("hint avoids the repeated STONE when a fresh word exists", n >= 3 && n < 5);
        // When the only word has been scored already, do not strand the player.
        boardOf('x');
        set(0, 1, CELL_TILE, 'b'); set(0, 2, CELL_TILE, 'e'); set(0, 3, CELL_TILE, 'd');
        strcpy(g.ledger[0], "bed"); g.ledgerN = 1; g.ledgerHead = 1;
        n = boardHintChain(&g, hc, hr, 5);
        CHECK("hint can fall back to a repeated word when necessary", n == 3);

        boardOf('x');
        CHECK("no word, no hint", boardHintChain(&g, hc, hr, 5) == 0);
        memset(&g, 0, sizeof g); g.mode = MODE_CLASSIC; g.shelf = 2; boardNewShelf(&g);
        CHECK("a new shelf has two hints, a hint is not on show", g.hints == HINTS_PER_SHELF && HINTS_PER_SHELF == 2 && !g.hintReq && g.hintIdle == 0 && !g.hintOffered);
    }

    // ---- languages (item 21): the runtime half. langload.c reads data/lang/<code>/ the way the ROM reads nitro:/lang/<code>/
    {
        // English stays byte for byte what it was: a hash of 2000 bag draws and of 60 whole first boards, taken from the
        // build before the language work (same seeds, same dictionary)
        {
            boardSeed(12345); boardBagRotation(0); boardBagReset();
            u32 h = 2166136261u;
            for (int i = 0; i < 2000; i++) h = (h ^ (u32)boardRandomLetter()) * 16777619u;
            CHECK("English letter bag is byte-identical to before languages (2000 draws)", h == 3620680221u);
            h = 2166136261u;
            for (int sh = 1; sh <= 60; sh++) {
                memset(&g, 0, sizeof(g)); g.shelf = sh; g.mode = MODE_CLASSIC; srand(sh); boardNewShelf(&g);
                for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) { h = (h ^ g.cell[c][r].letter) * 16777619u; h = (h ^ g.back[c][r]) * 16777619u; }
                for (int i = 0; i < g.passLen; i++) h = (h ^ (u8)g.pass[i]) * 16777619u;
            }
            // re-pinned when the audit removed slurs, junk and off-theme words from the English pools (passes of some dates changed)
            CHECK("English first boards and passes on shelves 1..60 are byte-identical to before", h == 519593877u);
        }
        CHECK("English is the active language and its tables are the old ones", langCur() == LANG_EN && letterValue(16) == 10 && letterValue(0) == 1 && langWeight(4) == 12 && langQuTile() && langIsVowel(20) && !langIsVowel(24));
        CHECK("nothing is loadable before langInit (no filesystem): English stays", !langAvailable(LANG_ES) && !langLoad(LANG_ES) && langCur() == LANG_EN && boardWordOk("book", 4));
        langInit();
        bool allAvail = langAvailable(LANG_EN);
        for (int i = 1; i < LANG_COUNT; i++) allAvail = allAvail && langAvailable(i);
        CHECK("all ten languages are found on the filesystem", allAvail && !langAvailable(LANG_COUNT) && !langAvailable(-1));
        CHECK("language navigation wraps in both directions when all packs are available",
              langNextAvailable(LANG_EN, 1) == LANG_ES && langNextAvailable(LANG_EN, -1) == LANG_FI &&
              langNextAvailable(LANG_FI, 1) == LANG_EN && langNextAvailable(LANG_ES, -1) == LANG_EN);

        static const char *const KNOWN[LANG_COUNT] = { "",
            "casa perro mesa libro escuela ciudad mariposa", "maison chat table livre ecole ville papillon", "haus hund tisch buch schule stadt schmetterling",
            "casa cane tavolo libro scuola farfalla finestra", "casa gato mesa livro escola cidade borboleta", "huis hond tafel boek school vlinder raam",
            "hus hund bord bok skola arbeta fonster", "dom pies stol szkola miasto motyl okno", "hus hund bord bog skole sommerfugl vindue", "talo koira kissa kirja koulu perhonen ikkuna" };
        static const char *const UNKNOWN[LANG_COUNT] = { "", "xqzt casaz perroo", "xqzt maisonz chatz", "xqzt hausz hundo", "xqzt casaz canez", "xqzt casaz gatoo",
            "xqzt huisz hondo", "xqzt husz hundo", "xqzt domz piesz", "xqzt husz hundo", "xqzt talox koirax" };
        static const char *const NAME0[LANG_COUNT] = { "BINDERY", "LIBROS", "RELIURE", "BUCHER", "LIBRI", "LIVROS", "BOEKEN", "BOKBAND", "KSIAZKI", "BOGER", "KIRJAT" };
        char list[256];
        for (int li = 1; li < LANG_COUNT; li++) {
            char nm[96];
            snprintf(nm, sizeof(nm), "language %s", langCode(li));
            bool loaded = langLoad(li);
            CHECK(strcat(strcpy(list, nm), " loads and becomes the active language"), loaded && langCur() == li);
            if (!loaded) continue;
            trainingTests();
            // tables: weights sum to 100, values 1..10 on tiles, rare letters are tiles, a vowel tile exists, the Qu flag follows the data
            const LangTables *T = langTables();
            int sum = 0, tiles = 0, vowelTiles = 0; bool vals = true;
            for (int l = 0; l < 26; l++) {
                sum += T->weight[l];
                if (T->weight[l]) { tiles++; if (T->value[l] < 1 || T->value[l] > 10 || letterValue(l) != T->value[l]) vals = false; if (langIsVowel(l)) vowelTiles++; }
            }
            bool rareOk = true;
            for (int k = 0; k < 4; k++) if (langRare(k) != 255 && !T->weight[langRare(k)]) rareOk = false;
            CHECK(strcat(strcpy(list, nm), " letter tables: weights sum 100, values 1..10, a vowel tile, rare letters have tiles"), sum == 100 && vals && vowelTiles >= 3 && rareOk && tiles >= 20);
            CHECK(strcat(strcpy(list, nm), " Qu flag matches whether the language has a Q tile"), langQuTile() == (T->weight['q' - 'a'] > 0) && langQuTile() == (li <= LANG_PT));
            // words: known accepted, junk rejected, LIBRARY works through the tier bit
            bool known = true, junk = true;
            strcpy(list, KNOWN[li]);
            for (char *tk = strtok(list, " "); tk; tk = strtok(NULL, " ")) if (!boardWordOk(tk, (int)strlen(tk))) { known = false; printf("   %s: %s not accepted\n", langCode(li), tk); }
            strcpy(list, UNKNOWN[li]);
            for (char *tk = strtok(list, " "); tk; tk = strtok(NULL, " ")) if (boardWordOk(tk, (int)strlen(tk))) { junk = false; printf("   %s: %s accepted\n", langCode(li), tk); }
            CHECK(strcat(strcpy(list, nm), " accepts known words and rejects non-words"), known && junk);
            bool prefixes = true;
            strcpy(list, KNOWN[li]);
            for (char *tk = strtok(list, " "); tk; tk = strtok(NULL, " "))
                for (int prefix = 1, length = (int)strlen(tk); prefix <= length; prefix++)
                    prefixes = prefixes && dictHasPrefix(tk, prefix, length, length);
            CHECK(strcat(strcpy(list, nm), " active dictionary keeps every known-word prefix after language switch"), prefixes);
            S.library = LIB_COMMON;
            int commonSeen = 0, rareSeen = 0, rareRejected = 0;
            for (int len = POOL_MIN_LEN; len <= POOL_MAX_LEN; len++)
                for (int i = 0; i < poolCount(8, len) && i < 400; i++) {
                    char pw[12]; poolWord(8, len, i, pw);
                    int t = boardWordTier(pw, len);
                    if (t == 1) commonSeen += boardWordOk(pw, len) ? 1 : 0;
                    if (t == 2) { rareSeen++; if (!boardWordOk(pw, len)) rareRejected++; }
                }
            S.library = LIB_FULL;
            CHECK(strcat(strcpy(list, nm), " LIBRARY COMMON keeps common words and rejects rare ones through the tier bit"), commonSeen > 0 && rareRejected == rareSeen);
            // pools: 40 themes, a name of 2..7 letters, every pool word in the dictionary and a-z, in the tile letters
            bool pools = poolThemeCount() == 40 && strcmp(poolName(0), NAME0[li]) == 0, az = true, inDict = true, tileOnly = true;
            for (int t = 0; t < poolThemeCount(); t++) {
                int nl = (int)strlen(poolName(t));
                if (nl < 2 || nl > 7) pools = false;
                for (int len = POOL_MIN_LEN; len <= POOL_MAX_LEN; len++)
                    for (int i = 0; i < poolCount(t, len); i++) {
                        char pw[12]; poolWord(t, len, i, pw);
                        for (int k = 0; k < len; k++) { if (pw[k] < 'a' || pw[k] > 'z') az = false; else if (!T->weight[pw[k] - 'a']) tileOnly = false; }
                        if (dictLookup(pw, len) == 0) inDict = false;
                    }
            }
            CHECK(strcat(strcpy(list, nm), " pools: 40 themes with names, every pass word a-z, a tile letter set, in the dictionary"), pools && az && inDict && tileOnly);
            CHECK(strcat(strcpy(list, nm), " the English theme names are still reachable for the guide"), strcmp(poolNameEn(0), "BINDERY") == 0 && strcmp(poolNameEn(39), "LEXICON") == 0);
            // the bag deals every tile letter of the language over a long run and nothing else; a cycle is 98..100 letters
            boardSeed(777); boardBagRotation(0); boardBagReset();
            int seen[26] = {0};
            for (int i = 0; i < 6000; i++) seen[boardRandomLetter()]++;
            bool every = true, only = true;
            for (int l = 0; l < 26; l++) { if (T->weight[l] && !seen[l]) every = false; if (!T->weight[l] && seen[l]) only = false; }
            bool vowelShare = true;
            { int v = 0; for (int l = 0; l < 26; l++) if (langIsVowel(l)) v += seen[l]; vowelShare = v > 6000 * 25 / 100 && v < 6000 * 60 / 100; }
            CHECK(strcat(strcpy(list, nm), " bag deals every tile letter and no other; the vowel share is sane"), every && only && vowelShare);
            // whole shelves: the pass is from the language's pool and in its dictionary, the tiles use its letters, the vowel floor holds
            bool shelvesOk = true;
            for (int sh = 1; sh <= 40; sh++) {
                memset(&g, 0, sizeof(g)); g.shelf = sh; g.mode = MODE_CLASSIC; srand(sh * 7); boardNewShelf(&g);
                bool inPool = false;
                for (int i = 0; i < poolCount(g.passTheme, g.passLen); i++) { char pw[12]; poolWord(g.passTheme, g.passLen, i, pw); if (!strcmp(pw, g.pass)) inPool = true; }
                if (!inPool || dictLookup(g.pass, g.passLen) == 0) shelvesOk = false;
                for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (!T->weight[g.cell[c][r].letter]) shelvesOk = false;
            }
            CHECK(strcat(strcpy(list, nm), " shelves 1..40: pass in the language's pool and dictionary, tiles from its alphabet"), shelvesOk);
            // German word density (balance pass 2): its dictionary holds a third as many 3 to 5 letter words as English, and the
            // untuned letter table gave a board 214 word paths against English's 382 (the competent bot cleared shelves 12 to
            // 24 some 12 to 24 points less often). The tuned table must keep a fresh board above 300 (it is about 350).
            if (li == LANG_DE) {
                long paths = 0; int boardsN = 60;
                for (int b = 0; b < boardsN; b++) {
                    memset(&g, 0, sizeof(g)); g.shelf = 1 + b % 24; g.mode = MODE_CLASSIC; srand(5000 + b * 31); boardNewShelf(&g);
                    char wbuf[8];
                    for (int c0 = 0; c0 < COLS; c0++) for (int r0 = 0; r0 < ROWS; r0++) {
                        // an explicit stack walk over every simple path of at most five tiles from (c0, r0)
                        int pc[5], pr[5], pk[5], depth = 0; bool used[COLS][ROWS]; memset(used, 0, sizeof used);
                        pc[0] = c0; pr[0] = r0; pk[0] = -1; used[c0][r0] = true; depth = 1;
                        while (depth > 0) {
                            int nc[6], nr[6], n = boardNeighbors(pc[depth - 1], pr[depth - 1], nc, nr);
                            int k = ++pk[depth - 1];
                            if (k >= n || depth >= 5) {
                                used[pc[depth - 1]][pr[depth - 1]] = false; depth--; continue;
                            }
                            if (used[nc[k]][nr[k]]) continue;
                            pc[depth] = nc[k]; pr[depth] = nr[k]; pk[depth] = -1; used[nc[k]][nr[k]] = true; depth++;
                            if (depth >= 3) {
                                bool plain = true;
                                for (int i = 0; i < depth; i++) {
                                    int l = g.cell[pc[i]][pr[i]].letter;
                                    if (l == 'q' - 'a') plain = false;
                                    wbuf[i] = (char)('a' + l);
                                }
                                if (plain) { wbuf[depth] = 0; if (boardWordOk(wbuf, depth)) paths++; }
                            }
                        }
                    }
                }
                printf("   de: %.0f word paths of 3 to 5 tiles per fresh board\n", (double)paths / boardsN);
                CHECK("de: a fresh board holds over 300 word paths of 3 to 5 tiles (was 214 before the letter table was tuned)", paths > 300L * boardsN);
            }
            // SPELLING is English only: BRITISH changes nothing here
            S.spelling = SPELL_UK;
            bool spellIgnored = boardWordOk(KNOWN[li], (int)(strchr(KNOWN[li], ' ') - KNOWN[li])) && boardWordSpelling("color", 5) == 0;
            S.spelling = SPELL_BOTH;
            CHECK(strcat(strcpy(list, nm), " ignores the SPELLING setting"), spellIgnored);
            // a chain through the real rules: spell the first known word, it scores with the language's letter values
            {
                char sw[24]; size_t wl = strchr(KNOWN[li], ' ') - KNOWN[li]; memcpy(sw, KNOWN[li], wl); sw[wl] = 0;
                boardOf('e');
                for (int l = 0; l < 26; l++) if (T->weight[l]) { boardOf((char)('a' + l)); break; }
                int want = 0;
                for (size_t i = 0; i < wl; i++) { set(0, (int)i, CELL_TILE, sw[i]); want += letterValue(sw[i] - 'a'); }
                for (size_t i = 0; i < wl; i++) boardTryAddToChain(&g, 0, (int)i);
                char cw[WORD_BUF]; boardChainWord(&g, cw);
                int gain = boardSubmit(&g);
                CHECK(strcat(strcpy(list, nm), " a spelled word scores with the language's letter values"), strcmp(cw, sw) == 0 && gain == boardWordPoints(want, (int)wl, false, 0, false) && strcmp(g.ledger[0], sw) == 0);
            }
            // the guide's examples in this language: words of its dictionary, spelled with its tiles, and the numbers the pages print
            // come from its own letter table (the board word, the scoring word with its Qu or its three gems, the four fire words)
            {
                static char gpg[GUIDE_PAGES][GUIDE_MAX_LINES][GUIDE_LINE_BUF];
                static char text[GUIDE_PAGES][1600];
                bool exOk = true, numOk = true;
                const int ids[6] = { UI_EX_WORD, UI_EX_SCORE, UI_EX_F1, UI_EX_F2, UI_EX_F3, UI_EX_F4 };
                const int lens[6] = { 3, -1, 3, 3, 4, 3 };            // -1: three gems (four letters with a Qu)
                for (int k = 0; k < 6; k++) {
                    char ew[12]; const char *u = ui(ids[k]); size_t n = strlen(u);
                    for (size_t i = 0; i <= n; i++) ew[i] = (char)(u[i] >= 'A' && u[i] <= 'Z' ? u[i] + 32 : u[i]);
                    if (!boardWordOk(ew, (int)n)) { exOk = false; printf("   %s: example %s is not in the dictionary\n", langCode(li), u); }
                    u8 gm[4]; int wl2, ng = guideGems(ids[k], gm, &wl2);
                    if (lens[k] > 0 ? (wl2 != lens[k] || ng != lens[k]) : (ng != 3 || wl2 != 3 + (langQuTile() && u[0] == 'Q' ? 1 : 0))) { exOk = false; printf("   %s: example %s has the wrong length\n", langCode(li), u); }
                    for (int q = 0; q < ng; q++) if (!T->weight[gm[q]]) { exOk = false; printf("   %s: example %s has a letter without a tile\n", langCode(li), u); }
                }
                int gcnt[GUIDE_PAGES];
                for (int p = 0; p < GUIDE_PAGES; p++) {
                    int topic = guideTopic(p);
                    gcnt[topic] = guideLines(p, gpg[topic]);
                    text[topic][0] = 0;
                    for (int i = 0; i < gcnt[topic]; i++) { char pl2[GUIDE_LINE_BUF]; guideStrip(pl2, gpg[topic][i]); strcat(text[topic], pl2); strcat(text[topic], "|"); }
                }
                u8 gm[4]; int wl2, ng = guideGems(UI_EX_WORD, gm, &wl2), gsum = 0;
                for (int q = 0; q < ng; q++) gsum += letterValue(gm[q]);
                char pts[16];
                snprintf(pts, sizeof pts, "+%d", boardWordPoints(gsum, wl2, false, 0, false));
                if (!strstr(text[0], ui(UI_EX_WORD)) || !strstr(text[0], pts)) { numOk = false; printf("   %s: THE BOARD does not print %s %s\n", langCode(li), ui(UI_EX_WORD), pts); }
                ng = guideGems(UI_EX_SCORE, gm, &wl2); gsum = 0;
                int vv[3] = { 0, 0, 0 };
                for (int q = 0; q < 3 && q < ng; q++) { vv[q] = letterValue(gm[q]); gsum += vv[q]; }
                char eq[40]; snprintf(eq, sizeof eq, "%d+%d+%d = %d", vv[0], vv[1], vv[2], gsum);
                snprintf(pts, sizeof pts, "= +%d", boardWordPoints(gsum, wl2, false, 0, false));
                if (!strstr(text[1], eq) || !strstr(text[1], pts)) { numOk = false; printf("   %s: SCORING does not print %s ... %s\n", langCode(li), eq, pts); }
                // the value table (the lines under the first one, up to the first gap) lists exactly the tile letters, each under its value
                u32 listed = 0;
                for (int ln = 1; ln < gcnt[1] && gpg[1][ln][0]; ln++) {
                    char pl2[GUIDE_LINE_BUF]; guideStrip(pl2, gpg[1][ln]);
                    for (const char *tk = pl2; *tk;) {
                        int v = atoi(tk);
                        while (*tk && *tk != ' ') tk++;
                        while (*tk == ' ') tk++;
                        for (; *tk && *tk != ' '; tk++) { listed |= 1u << (*tk - 'A'); if (letterValue(*tk - 'A') != v) numOk = false; }
                        while (*tk == ' ') tk++;
                    }
                }
                u32 tileSet = 0;
                for (int l = 0; l < 26; l++) if (T->weight[l]) tileSet |= 1u << l;
                if (listed != tileSet) { numOk = false; printf("   %s: the SCORING value table lists %x, the tiles are %x\n", langCode(li), listed, tileSet); }
                CHECK(strcat(strcpy(list, nm), " guide examples: words of the dictionary, tile letters, the right lengths"), exOk);
                CHECK(strcat(strcpy(list, nm), " guide pages print the examples' numbers and the language's value table"), numOk);
            }
        }
        // back to English: the bag, the boards and the tables are exactly the old ones again; the buffers were freed
        CHECK("switching back to English restores it byte for byte", langLoad(LANG_EN) && langCur() == LANG_EN && letterValue(23) == 8 && boardWordOk("book", 4) && !boardWordOk("casaz", 5) && strcmp(poolName(0), "BINDERY") == 0);
        {
            boardSeed(12345); boardBagRotation(0); boardBagReset();
            u32 h = 2166136261u;
            for (int i = 0; i < 2000; i++) h = (h ^ (u32)boardRandomLetter()) * 16777619u;
            CHECK("after ten language loads the English bag is still byte-identical", h == 3620680221u);
        }
        // letters.bin validation: junk is refused and English stays active
        {
            LangTables t; u8 bad[LANG_LETTERS_BYTES]; memset(bad, 0, sizeof(bad));
            CHECK("a letters image without the magic is refused", !langParseLetters(bad, sizeof(bad), &t) && !langParseLetters(NULL, 0, &t));
            memcpy(bad, "WPL1", 4);
            CHECK("a letters image with no tiles or a short one is refused", !langParseLetters(bad, sizeof(bad), &t) && !langParseLetters(bad, 10, &t));
            // Small metadata mutations used to be silently accepted even
            // though Qu and the vowel floor would then play incorrectly.
            size_t nl = 0;
            u8 *real = slurpFile("data/lang/es/letters.bin", &nl);
            CHECK("Spanish letter table exists for metadata corruption tests", real && nl == LANG_LETTERS_BYTES);
            if (real && nl == LANG_LETTERS_BYTES) {
                u8 broken[LANG_LETTERS_BYTES];
                CHECK("real language letter table parses", langParseLetters(real, nl, &t));
                memcpy(broken, real, nl); broken[4] ^= 1;
                CHECK("Qu flag corruption is refused", !langParseLetters(broken, nl, &t));
                memcpy(broken, real, nl); broken[5] = 1;
                CHECK("reserved metadata corruption is refused", !langParseLetters(broken, nl, &t));
                memcpy(broken, real, nl); broken[16]++;
                CHECK("weights that no longer sum to 100 are refused", !langParseLetters(broken, nl, &t));
                memcpy(broken, real, nl); broken[6] = 254;
                CHECK("invalid rare-letter index is refused", !langParseLetters(broken, nl, &t));
                memcpy(broken, real, nl); broken[15] |= 0x80;
                CHECK("out of alphabet vowel bits are refused", !langParseLetters(broken, nl, &t));
                CHECK("letters with extra trailing bytes are refused", !langParseLetters(real, nl + 1, &t));
            }
            free(real);
            CHECK("langApply with a bad letters buffer leaves English active", !langApply(LANG_ES, dict_bin, 1000, pools_bin, 1000, bad, sizeof(bad)) && langCur() == LANG_EN);
        }
        // dict.bin and pools.bin validation: a wrong magic, a file shorter than its header says, counts that run past
        // the end, a theme with no word: all refused, English stays whole (the reader used to take every count on trust)
        {
            size_t nd = 0, np = 0, nl = 0;
            u8 *d = slurpFile("data/lang/es/dict.bin", &nd), *pl = slurpFile("data/lang/es/pools.bin", &np), *lt = slurpFile("data/lang/es/letters.bin", &nl);
            CHECK("the Spanish files are there for the damage tests", d && pl && lt && nd > 1000 && np > 1000 && nl == LANG_LETTERS_BYTES);
            if (d && pl && lt) {
                u8 *x = (u8 *)malloc(nd > np ? nd : np);
                bool english = true;
#define STAYS_ENGLISH() (langCur() == LANG_EN && boardWordOk("book", 4) && !boardWordOk("casaz", 5) && strcmp(poolName(0), "BINDERY") == 0 && letterValue(23) == 8)
                CHECK("control: the undamaged Spanish files apply", langApply(LANG_ES, d, nd, pl, np, lt, nl) && langCur() == LANG_ES);
                langApply(LANG_EN, NULL, 0, NULL, 0, NULL, 0);
                memcpy(x, d, nd); x[1] ^= 0x01;
                CHECK("a dictionary with a damaged magic is refused and English stays", !langApply(LANG_ES, x, nd, pl, np, lt, nl) && STAYS_ENGLISH());
                CHECK("a dictionary with an extra byte is refused", !langApply(LANG_ES, d, nd + 1, pl, np, lt, nl) && STAYS_ENGLISH());
                CHECK("a dictionary 100 bytes short is refused", !langApply(LANG_ES, d, nd - 100, pl, np, lt, nl) && STAYS_ENGLISH());
                const u8 tiny[2] = { 'W', 'P' };
                CHECK("a two-byte dictionary cannot be read as four-byte magic", !langApply(LANG_ES, tiny, sizeof tiny, pl, np, lt, nl) && STAYS_ENGLISH());
                CHECK("a dictionary cut inside its header is refused", !langApply(LANG_ES, d, 40, pl, np, lt, nl) && STAYS_ENGLISH());
                memcpy(x, d, nd); x[4 + 4 * 3 + 3] = 0x7f;      // the count of 6-letter words becomes absurd
                CHECK("a dictionary whose counts run past its end is refused", !langApply(LANG_ES, x, nd, pl, np, lt, nl) && STAYS_ENGLISH());
                memcpy(x, d, 4); memset(x + 4, 0, nd - 4);
                CHECK("a dictionary with no words at all is refused", !langApply(LANG_ES, x, nd, pl, np, lt, nl) && STAYS_ENGLISH());
                memcpy(x, pl, np); x[0] ^= 0x20;
                CHECK("pools with a damaged magic are refused", !langApply(LANG_ES, d, nd, x, np, lt, nl) && STAYS_ENGLISH());
                CHECK("pools with an extra byte are refused", !langApply(LANG_ES, d, nd, pl, np + 1, lt, nl) && STAYS_ENGLISH());
                CHECK("pools 3000 bytes short are refused", !langApply(LANG_ES, d, nd, pl, np - 3000, lt, nl) && STAYS_ENGLISH());
                CHECK("a two-byte pool cannot be read as four-byte magic", !langApply(LANG_ES, d, nd, tiny, sizeof tiny, lt, nl) && STAYS_ENGLISH());
                CHECK("pools cut inside the theme headers are refused", !langApply(LANG_ES, d, nd, pl, 30, lt, nl) && STAYS_ENGLISH());
                memcpy(x, pl, np); memset(x + 8 + 8, 0, 12);       // theme 0: all six counts zero
                CHECK("pools with a theme that has no word are refused (pickPass would divide by zero)", !langApply(LANG_ES, d, nd, x, np, lt, nl) && STAYS_ENGLISH());
                memcpy(x, pl, np); x[4] = 0; x[5] = 0xff;           // 65280 themes announced
                CHECK("pools announcing more themes than the file can hold are refused", !langApply(LANG_ES, d, nd, x, np, lt, nl) && STAYS_ENGLISH());
                english = langApply(LANG_ES, d, nd, pl, np, lt, nl) && langApply(LANG_EN, NULL, 0, NULL, 0, NULL, 0) && STAYS_ENGLISH();
                CHECK("a refused load never disturbs the next good one", english);
                free(x);
            }
            free(d); free(pl); free(lt);
        }
        // the raw card path's file-name table walk: the real layout is found, and no damaged or random table can make it
        // read outside the table (the table sits at the end of a page followed by an unmapped one: a stray read crashes)
        {
            u8 t[64]; memset(t, 0, sizeof t);
            // directory table: root (0xF000) names at 32; 0xF001 "lang" names at 40; 0xF002 "es" names at 46
            #define W16(o, v) do { t[o] = (v) & 255; t[(o) + 1] = (v) >> 8; } while (0)
            W16(0, 32); W16(4, 0); W16(6, 3);
            W16(8, 40); W16(12, 0); W16(14, 0xF000);
            W16(16, 46); W16(20, 0); W16(22, 0xF001);
            t[32] = 0x80 | 4; memcpy(t + 33, "lang", 4); W16(37, 0xF001); t[39] = 0;
            t[40] = 0x80 | 2; memcpy(t + 41, "es", 2); W16(43, 0xF002); t[45] = 0;
            t[46] = 11; memcpy(t + 47, "letters.bin", 11); t[58] = 0;
            #undef W16
            CHECK("the name table walk finds lang/es/letters.bin (case-insensitively) and refuses what is not a file there",
                  langFntFind(t, sizeof t, "lang/es/letters.bin") == 0 && langFntFind(t, sizeof t, "LANG/ES/LETTERS.BIN") == 0 &&
                  langFntFind(t, sizeof t, "lang/es") == -1 && langFntFind(t, sizeof t, "lang/xx/letters.bin") == -1 && langFntFind(t, sizeof t, "lang/es/dict.bin") == -1);
            size_t pg = (size_t)sysconf(_SC_PAGESIZE);
            u8 *map = mmap(NULL, 2 * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            bool mapped = map != MAP_FAILED && mprotect(map + pg, pg, PROT_NONE) == 0;
            CHECK("scratch pages for the name table fuzz", mapped);
            if (mapped) {
                u32 seed = 12345; int bad = 0;
                for (int round = 0; round < 40000; round++) {
                    u32 len = 1 + (round % 70);                                 // a table of this many bytes, flush against the guard page
                    u8 *tab = map + pg - len;
                    for (u32 i = 0; i < len; i++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; tab[i] = round % 4 == 0 ? (u8)(seed >> 3) : (i < sizeof t ? t[i] : 0); }
                    if (round % 4 != 0) for (int k = 0; k < 1 + round % 5; k++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; tab[seed % len] ^= (u8)(1u << (seed >> 29)); }
                    int id = langFntFind(tab, len, "lang/es/letters.bin");
                    if (id < -1 || id > 0xFFFF) bad++;
                }
                CHECK("40000 random and bit-flipped name tables: no read outside the table, every answer a file id or -1", bad == 0);
                munmap(map, 2 * pg);
            }
        }
        // langLoad end to end on a damaged language: the files are read from a scratch tree, the load fails, English is
        // active, langLoadFailed() says so (the options and the chooser print it), and the next good load clears it
        {
            static const char *const F[3] = { "dict.bin", "pools.bin", "letters.bin" };
            char cwd[512];
            CHECK("scratch tree for the damaged-language load", getcwd(cwd, sizeof cwd) != NULL && system("rm -rf build/langdmg && mkdir -p build/langdmg/data/lang/es") == 0);
            for (int k = 0; k < 3; k++) {
                char src[64], dst[96]; snprintf(src, sizeof src, "data/lang/es/%s", F[k]); snprintf(dst, sizeof dst, "build/langdmg/data/lang/es/%s", F[k]);
                size_t n = 0; u8 *b = slurpFile(src, &n);
                FILE *o = b ? fopen(dst, "wb") : NULL;
                if (o) { fwrite(b, 1, k == 1 ? n - 3000 : n, o); fclose(o); }          // pools.bin 3000 bytes short
                free(b);
            }
            bool chd = chdir("build/langdmg") == 0;
            bool packAvailable = chd;
            if (chd) {
                // One missing file at a time in the scratch tree: previously the
                // chooser looked only for letters.bin and advertised broken packs.
                for (int k = 0; k < 3; k++) {
                    char src[64], gone[80];
                    snprintf(src, sizeof src, "data/lang/es/%s", F[k]);
                    snprintf(gone, sizeof gone, "data/lang/es/held-%s", F[k]);
                    if (rename(src, gone) != 0) { packAvailable = false; break; }
                    langInit();
                    if (langAvailable(LANG_ES) || langNextAvailable(LANG_EN, 1) != LANG_EN ||
                        langNextAvailable(LANG_EN, -1) != LANG_EN) packAvailable = false;
                    if (rename(gone, src) != 0) { packAvailable = false; break; }
                }
                langInit();
                if (!langAvailable(LANG_ES) || langNextAvailable(LANG_EN, 1) != LANG_ES ||
                    langNextAvailable(LANG_EN, -1) != LANG_ES) packAvailable = false;
            }
            CHECK("the chooser hides a language missing any one of its three resources", chd && packAvailable);
            bool loaded = chd ? langLoad(LANG_ES) : true;
            bool failed = langLoadFailed();
            bool eng = STAYS_ENGLISH();
            if (chd && chdir(cwd) != 0) printf("cannot return to %s\n", cwd);
            langInit();            // restore the actual ROM-equivalent language tree after the scratch test
            CHECK("langLoad of a Spanish with a short pools.bin fails, English is active and langLoadFailed says so", chd && !loaded && failed && eng);
            CHECK("reselecting English clears a failed language-load warning", langLoad(LANG_EN) && !langLoadFailed() && STAYS_ENGLISH());
            CHECK("the next good load (from the real tree) succeeds and clears the failure", langLoad(LANG_ES) && !langLoadFailed() && langCur() == LANG_ES);
            CHECK("... and back to English", langLoad(LANG_EN) && STAYS_ENGLISH() && !langLoadFailed());
        }
    }

    // ---- note table
    u16 hz[128];
    musicBuildNotes(hz);
    CHECK("note table C4 = 262 Hz", hz[60] == 262);
    CHECK("note table A4 = 440 Hz", hz[69] == 440);
    CHECK("note table octaves double", hz[81] == 880 && hz[57] == 220);

    musicTests();
    pitchTests();
    tapScaleTests();
    hushTests();
    songTests();

    printf("%s: %d failure(s)\n", fails ? "CHECK FAILED" : "CHECK OK", fails);
    return fails;
}

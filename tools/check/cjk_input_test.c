#include "cjk_core.h"
#include "cjk_integrated.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern CjGame cjkGame;
extern unsigned char *cjkPack;

static void freshBoard(void)
{
    static unsigned char loadedPack;
    cjkLeave();
    cjkPack = &loadedPack;
    cjkGame.passLen = 2;
    cjkGame.pass[0] = 'A';
    cjkGame.pass[1] = 'B';
    cjkGame.back[34] = 1;
    cjkGame.back[35] = 2;
    cjkGame.focus = -1;
    for (int cell = 0; cell < CJ_CELLS; cell++) cjkGame.tile[cell] = 'A';
}

static void input(u32 down, u32 held, u32 up, int x, int y)
{
    touchPosition t = {.px = x, .py = y};
    assert(cjkInput(down, held, up, &t));
}

static void start(int x, int y) { input(KEY_TOUCH, KEY_TOUCH, 0, x, y); }
static void move(int x, int y) { input(0, KEY_TOUCH, 0, x, y); }
static void lift(void) { input(0, 0, KEY_TOUCH, 0, 0); }

static void expectChain(const uint8_t *expected, size_t len)
{
    if (cjkGame.len == len && !memcmp(cjkGame.chain, expected, len)) return;
    fprintf(stderr, "expected %zu chain cells", len);
    for (size_t i = 0; i < len; i++) fprintf(stderr, " %u", expected[i]);
    fprintf(stderr, ", got %u", cjkGame.len);
    for (unsigned i = 0; i < cjkGame.len; i++) fprintf(stderr, " %u", cjkGame.chain[i]);
    fputc('\n', stderr);
    assert(false);
}

#define CHAIN(...) do { const uint8_t cells[] = {__VA_ARGS__}; expectChain(cells, sizeof cells); } while (0)

static void fastBacktrack(void)
{
    freshBoard();
    start(18, 20);
    move(18, 95);
    CHAIN(0, 1, 2, 3);
    move(18, 45);
    CHAIN(0, 1);
    lift();
    CHAIN(0, 1);
    assert(cjkGame.turns == 0);
}

static void holeBlocksStroke(void)
{
    freshBoard();
    cjkGame.opened[1] = 1;
    start(12, 29);
    // The diagonal crosses open cell 1 before it enters cell 6, which is
    // adjacent to the original tail and would otherwise be accepted by cjAdd.
    move(38, 41);
    CHAIN(0);
    move(46, 34);
    CHAIN(0);
    lift();
    start(46, 34);
    CHAIN(0, 6);
    assert(cjkGame.turns == 0);
}

static void offBoardOvershoot(void)
{
    freshBoard();
    start(18, 20);
    move(18, 170);
    CHAIN(0, 1, 2, 3, 4, 5);
    move(18, 45);
    CHAIN(0, 1);
}

static void offBoardOvershootStillChecksForHoles(void)
{
    freshBoard();
    cjkGame.opened[1] = 1;
    start(18, 20);
    move(18, 170);
    move(46, 34);
    CHAIN(0);
    lift();
    start(46, 34);
    CHAIN(0, 6);
}

static void diamondIsPlayable(void)
{
    freshBoard();
    cjkGame.opened[1] = 1;
    cjkGame.back[34] = 0;
    cjkGame.back[1] = 1;
    cjkGame.foundMask = 1;
    start(12, 29);
    move(38, 41);
    CHAIN(0, 1, 6);
}

static void releaseAndRetouch(void)
{
    freshBoard();
    start(18, 20);
    lift();
    move(18, 45); // A held sample alone cannot restart a released stroke.
    CHAIN(0);
    start(18, 95);
    CHAIN(0);
    move(18, 120);
    CHAIN(0);
    lift();
    start(18, 20);
    move(18, 83); // Row gutter still allows the crossed tiles to be selected.
    CHAIN(0, 1, 2);
    move(18, 95);
    CHAIN(0, 1, 2, 3);
}

static void panelIsolation(void)
{
    freshBoard();
    start(18, 76);
    move(215, 76); // Cross the board, then slide onto CLEAR without activating it.
    CHAIN(2, 8, 14, 20, 26, 32);
    move(18, 76);
    CHAIN(2);
    lift();
    start(215, 77);
    move(18, 95);
    assert(cjkGame.len == 0);
    lift();
    start(18, 20);
    move(18, 95);
    CHAIN(0, 1, 2, 3);
}

static void clearSuppressesHeldStroke(void)
{
    freshBoard();
    start(18, 20);
    input(KEY_Y, KEY_Y | KEY_TOUCH, 0, 18, 20);
    move(18, 95);
    assert(cjkGame.len == 0);
    lift();
    start(18, 20);
    move(18, 95);
    CHAIN(0, 1, 2, 3);
}

static void movingCancelsArmedPeel(void)
{
    freshBoard();
    input(KEY_TOUCH, KEY_TOUCH | KEY_L, 0, 18, 20);
    input(0, KEY_TOUCH | KEY_L, 0, 18, 95);
    input(0, KEY_TOUCH | KEY_L, 0, 18, 20);
    input(0, KEY_L, KEY_TOUCH, 0, 0);
    assert(!cjkGame.opened[0] && cjkGame.turns == 0 && cjkGame.len == 0);
    start(18, 20);
    move(18, 95);
    CHAIN(0, 1, 2, 3);
    assert(!cjkGame.opened[0] && cjkGame.turns == 0);
}

static void freeClueNavigation(void)
{
    freshBoard();
    CjGame before = cjkGame;
    input(KEY_SELECT, KEY_SELECT, 0, 0, 0);
    assert(!memcmp(&before, &cjkGame, sizeof before));
    cjkGame.surveyed[0] = cjkGame.surveyed[35] = 1;
    // A decisive clue at 0 and a partially solved clue at 35; both visible.
    cjkGame.back[34] = 1; cjkGame.back[35] = 2;
    before = cjkGame;
    input(KEY_SELECT, KEY_SELECT, 0, 0, 0);
    assert(cjkGame.focus == 0);
    before.focus = 0;
    assert(!memcmp(&before, &cjkGame, sizeof before));
    input(KEY_SELECT, KEY_SELECT, 0, 0, 0);
    assert(cjkGame.focus == 35);
    before.focus = 35;
    assert(!memcmp(&before, &cjkGame, sizeof before));
    start(18, 45); // A SELECT press while dragging cannot steal focus.
    input(KEY_SELECT, KEY_SELECT | KEY_TOUCH, 0, 18, 45);
    assert(cjkGame.focus == 35);
    CHAIN(1);
    lift();
    before = cjkGame;
    input(KEY_SELECT, KEY_SELECT, 0, 0, 0);
    assert(cjkGame.focus == 0);
    before.focus = 0;
    assert(!memcmp(&before, &cjkGame, sizeof before));
    // Burning every unopened neighbor of clue 35 leaves only clue 0.
    cjkGame.flame[34] = cjkGame.flame[29] = 1;
    before = cjkGame;
    input(KEY_SELECT, KEY_SELECT, 0, 0, 0);
    assert(!memcmp(&before, &cjkGame, sizeof before));
}

static int oldRectangleHit(int x, int y)
{
    for (int cell = 0; cell < 36; cell++) {
        int col = cell / 6, row = cell % 6;
        int left = 5 + 28 * col, top = 10 + 25 * row + (col % 2 ? 12 : 0);
        if (x >= left && x < left + 26 && y >= top && y < top + 23) return cell;
    }
    return -1;
}

static void screenHitRectangles(void)
{
    freshBoard();
    for (int y = 0; y < 192; y++) {
        for (int x = 0; x < 256; x++) {
            const touchPosition t = {.px = x, .py = y};
            // Compare the actual tile selection on a fresh contact. Menu taps
            // can return false here, but like the old hit test select no tile.
            (void)cjkInput(KEY_TOUCH, KEY_TOUCH, 0, &t);
            int expected = oldRectangleHit(x, y);
            int actual = cjkGame.len == 1 ? cjkGame.chain[0] : -1;
            if (expected != actual || cjkGame.len > 1) {
                fprintf(stderr, "touch (%d,%d) expected tile %d, got %d\n", x, y, expected, actual);
                assert(false);
            }
            lift();
            input(KEY_Y, KEY_Y, 0, 0, 0);
        }
    }
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*test)(void); } cases[] = {
        {"fast-backtrack", fastBacktrack},
        {"hole", holeBlocksStroke},
        {"off-board-overshoot", offBoardOvershoot},
        {"off-board-hole", offBoardOvershootStillChecksForHoles},
        {"diamond", diamondIsPlayable},
        {"retouch", releaseAndRetouch},
        {"panel", panelIsolation},
        {"suppression", clearSuppressesHeldStroke},
        {"peel-cancel", movingCancelsArmedPeel},
        {"hit-rectangles", screenHitRectangles},
        {"free-clue-navigation", freeClueNavigation},
    };
    unsigned ran = 0;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (argc == 1 || !strcmp(argv[1], cases[i].name)) {
            cases[i].test();
            printf("CJK input OK: %s\n", cases[i].name);
            ran++;
        }
    }
    return ran ? 0 : 1;
}

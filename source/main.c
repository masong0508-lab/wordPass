// wordPass: Bookworm chaining on a hex grid, a hidden pass behind the board,
// and fire that punishes lazy words and careless peeling.
#include "game.h"
#include "legendary.h"
#include "shelf_variant.h"
#include "shelf_career.h"
#ifdef WP_NATIVE_HUNT
#include "cyr_hunt.h"
#endif
#ifdef WP_LONG_CLASSIC
#include "long_career.h"
_Static_assert((int)LC_LANGUAGES==(int)LANG_COUNT && (int)LC_WORD_MAX==LIVE_WORD_MAX,"extended career layout");
#endif
#include "script_preview.h"
#ifdef WP_CJK_MAIN
#include "cjk_integrated.h"
#endif
#ifdef WP_CYR_MAIN
#include "script_career.h"
#endif
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

Game G;

static void setMsg(const char *m, int frames)      // frames -1: sticky, shown until something replaces it
{
    strncpy(G.msg, m, MSG_LEN - 1); G.msg[MSG_LEN - 1] = 0;
    G.msgTimer = frames;
}

// a message queued behind the current one: shown when msgTimer runs out
static char pendingMsg[2][MSG_LEN];          // up to two: a banner, its one line explanation, then the find-the-pass line
static int pendingFrames[2], pendingN;

static void queueMsg(const char *m, int frames)
{
    if (pendingN >= 2) return;
    size_t n = strlen(m); if (n > MSG_LEN - 1) n = MSG_LEN - 1;
    memcpy(pendingMsg[pendingN], m, n); pendingMsg[pendingN][n] = 0;
    pendingFrames[pendingN++] = frames;
}

// ---- the guided first shelf: sticky prompts on the top screen while Classic shelf 1 is new to the player.
// TUTOR_DRAG: drag a word. TUTOR_PEEK: peek. TUTOR_FIND: (after the first peel) find a pass letter.
// TUTOR_REST: keep finding letters until the whole password is revealed. Only a cleared
// first shelf finishes the guide. Gameplay messages temporarily replace its next action.
static bool tutorOn(void) { return !G.training && G.mode == MODE_CLASSIC && G.shelf == 1 && !S.tutorDone && G.tutorStep < TUTOR_DONE; }

static int foundCount(void)
{
    int n = 0;
    for (int i = 0; i < G.passLen; i++) n += G.found[i];
    return n;
}

static const char *handKey(void) { return S.hand == HAND_LEFT ? "R" : "L"; }   // the shoulder under the idle hand

static void tutorPrompt(void)
{
    if (!tutorOn()) return;
    char t[MSG_LEN];
    if (G.tutorStep == TUTOR_PEEK || (G.tutorStep == TUTOR_DRAG && G.peekHeld)) { uiFmt(t, sizeof t, UI_TU_PEEK, handKey()); setMsg(t, -1); }
    else if (G.tutorStep == TUTOR_DRAG) setMsg(ui(UI_TU_DRAG), -1);
    else if (G.tutorStep == TUTOR_FIND) setMsg(ui(UI_TU_FIND), -1);
    else { uiFmt(t, sizeof t, UI_TU_REST, foundCount(), G.passLen); setMsg(t, -1); }
}

static void tutorFinish(void)
{
    if (G.tutorStep < TUTOR_DONE && !S.tutorDone && G.mode == MODE_CLASSIC) { S.tutorDone = 1; settingsSave(); }
    G.tutorStep = TUTOR_DONE;
}

// The message line just ran out: restore the next useful action. A single found
// letter is progress, not a completed lesson or a completed password.
static void tutorAfterMsg(void)
{
    if (!tutorOn()) return;
    if (G.tutorStep == TUTOR_FIND && foundCount() >= 1) G.tutorStep = TUTOR_REST;
    tutorPrompt();
}

static void tutorWord(void)            // a word scored
{
    if (!tutorOn() || G.tutorStep != TUTOR_DRAG) return;
    G.tutorStep = TUTOR_PEEK;
    if (G.msgTimer < 0) tutorPrompt();   // swap the sticky prompt at once; a callout that is up keeps the line for its moment
}

static void tutorPeel(int res, int c, int r)   // a peel resolved: res as boardPeel returns it
{
    if (!tutorOn() || G.tutorStep == TUTOR_DRAG) return;
    if (G.tutorStep == TUTOR_PEEK) {     // the first peel gets a message about what it found
        G.tutorStep = TUTOR_FIND;
        if (res == 2) setMsg(ui(UI_TU_APASS), 240);
        else if (res == 1) {
            char t[MSG_LEN]; int n = boardBackNumber(&G, c, r);
            if (n == 0) strcpy(t, ui(UI_TU_N0));
            else if (n == 1) strcpy(t, ui(UI_TU_N1));
            else uiFmt(t, sizeof t, UI_TU_NN, n);
            setMsg(t, 240);
        }
    } else if (G.tutorStep == TUTOR_FIND && res == 2) {
        G.tutorStep = TUTOR_REST;
        tutorPrompt();
    } else if (G.tutorStep == TUTOR_REST && res == 2) {
        tutorPrompt();
    }
}

// a sticky prompt must not outlive the moment it was written for
static void clearSticky(void)
{
    if (G.msgTimer < 0) { G.msg[0] = 0; G.msgTimer = 0; }
}

// The stylus stroke tracker of the play screen. A stroke that was down when play was left (pause, fail, pass, a hint, a
// clear, a peek) must not carry over: the first play frame that finds the stylus still down without a fresh press
// reads it as a stylus that came down elsewhere and ignores it until it lifts.
static bool wasTouching, ignoreStroke;
static void dropStroke(void) { wasTouching = false; ignoreStroke = false; }

static void startShelf(void)
{
    // A retry deals a new board with no earned clues. Restart the unfinished
    // lesson too, so its next action and automatic word hint remain useful.
    if (!G.training && G.mode == MODE_CLASSIC && G.shelf == 1 && !S.tutorDone) G.tutorStep = TUTOR_DRAG;
    dropStroke();
    G.armed = 0; G.peekLatch = 0;
    G.cue = CUE_NONE; G.cueAge = 0; G.ghostDone = 0; G.idleFrames = 0; G.hintLen = 0;
    boardNewShelf(&G);
    G.newBest = 0;
    gfxFadeIn();
    musicPlayShelf(&G);
    char s[MSG_LEN];
    uiFmt(s, sizeof s, UI_MS_FIND, boardPassTheme(&G), G.passLen);   // 31 chars at most in English
    pendingN = 0;
    if (G.twist) {
        char t[MSG_LEN];
        uiFmt(t, sizeof t, UI_MS_SHELFTWIST, G.shelf, boardTwistName(G.twist));
        setMsg(t, 150);
        queueMsg(ui(G.twist == TWIST_INK ? UI_MS_TW_INK : G.twist == TWIST_DAMP ? UI_MS_TW_DAMP : UI_MS_TW_BURIED), 150);
        queueMsg(s, 180);
    } else setMsg(s, 180);
}

// Today's date from the DS clock. The title refreshes it once a second, and starting a Daily
// reads it again, so a shelf is always seeded from the date it was started on.
static void refreshClock(void)
{
    int today = settingsToday();
    G.clockOk = settingsClockOk(today);
    G.dailySeed = G.clockOk ? today : 0;
    G.dailyMod = G.clockOk ? boardDailyMod(today) : 0;
}

static bool dailyRecorded;      // this Daily attempt's result is already in the records

static bool beginGame(int mode, bool training)
{
    G.training = training;
    G.practice = training;
    if (mode == MODE_DAILY) {
        refreshClock();
        if (!G.clockOk) { setMsg(ui(UI_MS_CLOCK), 120); return false; }
        // one scored attempt a day: the second and later runs are practice (nothing recorded)
        G.practice = (G.dailySeed <= S.dailyPlayedDate || G.dailySeed <= S.dailyLastDate);   // also a clock set back: a date already behind the last scored one is never scored again
        if (!G.practice) { S.dailyPlayedDate = G.dailySeed; settingsSave(); }
        dailyRecorded = false;
        srand(G.dailySeed);
    }
    G.mode = mode;
    G.shelf = 1;
    G.score = 0;
    G.hintShown = 0;
    G.curC = 3; G.curR = 3; G.curOn = 0;
    G.lives = BOOKMARKS_MAX;
    G.tutorStep = (!training && mode == MODE_CLASSIC && !S.tutorDone) ? TUTOR_DRAG : TUTOR_DONE;
    G.twist = 0; G.lastTwist = 0;
    memset(G.recentPass, 0, sizeof(G.recentPass)); G.recentHead = 0;
    startShelf();
    if (mode == MODE_DAILY) {
        char t[MSG_LEN];
        if (G.practice) strcpy(t, ui(UI_MS_PRACTICE));
        else uiFmt(t, sizeof t, UI_MS_DAILYONE, boardDailyModName(G.dailyMod));   // a scored Daily: one try today
        char intro[MSG_LEN]; strcpy(intro, G.msg); int introFrames = G.msgTimer;
        pendingN = 0;
        if (!G.practice) {                 // what the modifier does, then the shelf intro follows
            char d[MSG_LEN];
            if (G.dailyMod == DAILYMOD_LONG) uiFmt(d, sizeof d, UI_MS_DM_LONG, DAILY_LONG_LEN);
            else strcpy(d, ui(G.dailyMod == DAILYMOD_EMBER ? UI_MS_DM_EMBER : G.dailyMod == DAILYMOD_DEEP ? UI_MS_DM_DEEP : UI_MS_DM_STANDARD));
            queueMsg(d, 150);
        }
        queueMsg(intro, introFrames);
        setMsg(t, 150);
    }
    G.state = ST_PLAY;
    return true;
}
static bool newGame(int mode) { return beginGame(mode, false); }
static void newTraining(void) { (void)beginGame(MODE_CLASSIC, true); }

// Fold a finished run into the saved records. A Daily replay (practice) or a Daily without a
// readable clock records nothing; a scored Daily updates the last score, the best (a higher score only; it keeps its own date), the
// streak and the games played exactly once.
static void recordScore(void)
{
    if (G.training) return;
    bool best = false;
    if (G.mode == MODE_DAILY) {
        if (G.practice || !G.clockOk || dailyRecorded) return;
        dailyRecorded = true;
        S.dailyLastScore = G.score;
        best = settingsRecordDaily(G.score, G.dailySeed);
        S.dailyStreak = settingsNextStreak(S.dailyLastDate, S.dailyStreak, G.dailySeed);
        S.dailyLastDate = G.dailySeed;
        S.gamesPlayed++;
        if (G.state == ST_PASSED) S.shelvesCleared++;
        if (G.state == ST_PASSED && G.passBonusKind == 2) S.perfectPasses++;
        if (best) G.newBest = 1;
        settingsSave();
        return;
    }
    if (G.score > S.bestClassic) { S.bestClassic = G.score; best = true; }
    if (G.state == ST_PASSED) {
        S.shelvesCleared++;
        if (G.passBonusKind == 2) S.perfectPasses++;
        if (G.shelf > S.bestClassicShelf) { S.bestClassicShelf = G.shelf; best = true; }
    }
    if (best) { G.newBest = 1; settingsSave(); }
}

// A Classic shelf or run ended (the fail on the last bookmark, a cleared shelf): recordScore saves only when a record
// changed, but the lifetime statistics (games, shelves, words, peels) changed in RAM all the same, and the RUN OVER card
// is where the DS gets switched off. One write at most.
static void recordAndSave(void)
{
    if (G.training) return;
    unsigned before = settingsSaveCount();
    recordScore();
    if (G.mode == MODE_CLASSIC && settingsSaveCount() == before) settingsSave();
}

// Switch language (title and options only: a shelf in play keeps the letters it was dealt). An unavailable language
// is English. The title's board is rebuilt so the pass and the debug mirror belong to the new language.
void gameSetLanguage(int idx)
{
    if (G.state != ST_TITLE && G.state != ST_OPTIONS) return;
    if (idx < 0 || idx >= LANG_COUNT || !langAvailable(idx)) idx = LANG_EN;
    if (idx == langCur()) {       // selecting the current entry should not reroll the waiting board
        (void)langLoad(idx);     // clear an old error if the player chose English
        S.language = (u8)langCur();
        S.languageChosen = 1;
        return;
    }
    bool loaded = langLoad(idx);
    S.language = (u8)langCur();   // English if a pack failed partway through loading
    if (loaded) S.languageChosen = 1;
    boardNewShelf(&G);
}

#ifdef WP_CYR_PREVIEW
// Retail packs can occupy most of the DS heap. The preview owns separate
// dictionaries, so release the active retail buffers before opening it and
// reload them only after every preview image is closed. S.language remains
// the player's saved preference throughout this temporary runtime switch.
static int scriptReturnLanguage = -1;
// Match the retail peek safety rule: touch arms, moving off cancels, and only
// lifting on that same gem peels it. No board fields, heap or frame searches.
// "scriptPeekStroke" keeps a cancelled peel from turning into a word stroke.
static bool scriptPeekStroke, scriptPeelArmed;
static int scriptPeelCol, scriptPeelRow;
// Ordinary Cyrillic word strokes must retain a previous TOUCH sample. Unlike
// retail's full input loop they previously only saw the final cell of a fast
// swipe, skipping one or more adjacent letters between frames. These scalars
// are preview-only, require no heap and survive no mode transitions.
static bool scriptWordStrokeActive, scriptWordStrokeSuppressed;
static int scriptWordLastTx, scriptWordLastTy;
static void scriptDropPeekStroke(void)
{
    scriptPeekStroke = scriptPeelArmed = false;
    scriptWordStrokeActive = scriptWordStrokeSuppressed = false;
}

static bool scriptPeekMode(u32 held)
{
#ifdef WP_CYR_MAIN
    if(scriptPreviewTouchPeek) return true;
#endif
    return (held & KEY_L)!=0;
}
static void leaveScriptPreview(void)
{
    scriptDropPeekStroke();
    scriptPreviewClose();
    int language = scriptReturnLanguage;
    scriptReturnLanguage = -1;
    G.state = G.langFrom == ST_OPTIONS ? ST_OPTIONS : ST_TITLE;
    if (language >= 0 && !langLoad(language)) {
        // A removed/damaged pack safely leaves English active. Keep the
        // existing load-failure banner and saved choice, but rebuild the
        // waiting board so it cannot contain a different language's pass.
        boardNewShelf(&G);
        setMsg(ui(UI_OP_LANGFAIL), 180);
    }
    musicMenu();
}

static bool enterScriptPreview(int language, u32 seed, int from)
{
    scriptDropPeekStroke();
    G.langFrom = from == ST_OPTIONS ? ST_OPTIONS : ST_TITLE;
    scriptReturnLanguage = langCur();
    (void)langLoad(LANG_EN); // built-in data; frees all three retail buffers
    if (scriptPreviewOpen(language, seed)) {
        G.state = ST_SCRIPT_PREVIEW;
        return true;
    }
    leaveScriptPreview(); // also restores the retail pack after a load failure
    return false;
}
#endif

// The selected language can differ from the active WPD3 table while the
// integrated title is waiting to launch a Unicode board.
static int selectedLanguage(void)
{
#ifdef WP_CYR_MAIN
    if (S.language>=LANG_COUNT && S.language<LANG_PICK_COUNT) return S.language;
#endif
    return langCur();
}

#ifdef WP_CYR_MAIN
static void selectScriptLanguage(int idx)
{
    // No simultaneous Latin and Cyrillic heap allocations. Load and
    // validate the selected Unicode pack only when a game is launched.
    bool changed=langCur()!=LANG_EN;
    (void)langLoad(LANG_EN);
    if (changed) boardNewShelf(&G);
    S.language=(u8)idx;
#ifdef WP_EN_FI_GROWTH
    dictExtraClose(); // release English supplemental file before native launch
#endif
    S.languageChosen=1;
    settingsSave();
}
#endif

static void cycleLanguage(int dir)
{
#ifdef WP_CYR_MAIN
    (void)dir;
    G.langPick=selectedLanguage(); G.langFrom=ST_OPTIONS; G.state=ST_LANGPICK;
#else
    gameSetLanguage(langNextAvailable(langCur(), dir));
#endif
}

// All title launch actions go through the selected language, not the
// English fallback table used by the shared menu shell.
static void startSelectedGame(int mode,bool training,u32 seed)
{
#ifdef WP_CYR_MAIN
    int idx=selectedLanguage();
#ifdef WP_CJK_MAIN
    if(idx>=LANG_ZH_HANS && idx<LANG_PICK_COUNT){
        if(mode==MODE_DAILY){
            refreshClock();
            if(!G.clockOk){setMsg("SET THE DS CLOCK FOR DAILY",120);return;}
            seed=(u32)G.dailySeed;
        }
        (void)langLoad(LANG_EN);
        gfxLoading(cjkLocaleName(idx-LANG_ZH_HANS));
        if(cjkEnter(idx-LANG_ZH_HANS,seed,mode==MODE_DAILY?G.dailySeed:0,training,S.fire,
                    settingsPersistent()?settingsCfgPath():NULL)){
            G.state=ST_CJK_PLAY;G.mode=mode;G.training=0;
        }else{
            gameSetLanguage(LANG_EN);
            settingsSave();
            setMsg("LANGUAGE LOAD FAILED - ENGLISH",180);
        }
        return;
    }
#endif
    if (idx>=LANG_COUNT) {
        if (mode==MODE_DAILY) {
            refreshClock();
            if (!G.clockOk) { setMsg(ui(UI_MS_CLOCK),120); return; }
        }
        gfxLoading(idx==LANG_RU ? "РУССКИЙ" : "УКРАЇНСЬКА");
        if (!enterScriptPreview(idx-LANG_COUNT,seed,ST_TITLE) ||
            (training && !scriptPreviewToggleTraining(seed)) ||
            (mode==MODE_DAILY && !scriptPreviewToggleDaily(G.dailySeed,seed))) {
            if (G.state==ST_SCRIPT_PREVIEW) leaveScriptPreview();
            G.langFrom=ST_TITLE; G.langPick=idx; G.state=ST_LANGPICK;
            setMsg("RU/UK LANGUAGE LOAD FAILED",180);
        }
        return;
    }
#else
    (void)seed;
#endif
    if (training) newTraining(); else newGame(mode);
}

// Experimental ROM: two playable but INCOMPLETE script-ID engines appear as
// explicit Russian/Ukrainian choices. They do not participate in LANG_COUNT,
// WPD3 dictionaries, retail option cycling or persisted settings.
static bool pickerAvailable(int idx)
{
#ifdef WP_CYR_PREVIEW
    if (idx == LANG_COUNT || idx == LANG_COUNT + 1) return true;
#ifdef WP_CJK_MAIN
    if(idx>=LANG_ZH_HANS&&idx<LANG_PICK_COUNT)return cjkAvailable(idx-LANG_ZH_HANS);
#endif
#endif
    return langAvailable(idx);
}
static int pickerNextAvailable(int from, int dir)
{
#ifdef WP_CYR_PREVIEW
#ifdef WP_CJK_MAIN
    enum { PICK_COUNT = LANG_PICK_COUNT };
#else
    enum { PICK_COUNT = LANG_COUNT + 2 };
#endif
    if (from < 0 || from >= PICK_COUNT) from = LANG_EN;
    int step = dir < 0 ? -1 : 1;
    for (int i = 0; i < PICK_COUNT; i++) {
        from = (from + PICK_COUNT + step) % PICK_COUNT;
        if (pickerAvailable(from)) return from;
    }
    return LANG_EN;
#else
    return langNextAvailable(from, dir);
#endif
}

static void cycleOption(int row, int dir)
{
    switch (row) {
        case 0: S.theme = (S.theme + THEME_COUNT + dir) % THEME_COUNT; break;
        case 1: S.frame = (S.frame + FRAME_COUNT + dir) % FRAME_COUNT; break;
        case 2: S.accent = (S.accent + ACCENT_COUNT + dir) % ACCENT_COUNT; break;
        case 3: S.hand = !S.hand; break;
        case 4: S.fire = (S.fire + FIRE_COUNT + dir) % FIRE_COUNT; break;
        case 5: S.music = !S.music; break;
        case 6:
#ifdef WP_CYR_MAIN
            // The sourced Unicode engine currently accepts its full pack.
            // Do not advertise a common-only filter it does not implement.
            if (selectedLanguage()>=LANG_COUNT) break;
#endif
            S.library = (S.library + LIB_COUNT + dir) % LIB_COUNT; break;
        case 7: if (selectedLanguage() == LANG_EN) S.spelling = (S.spelling + SPELL_COUNT + dir) % SPELL_COUNT; break;   // ENGLISH ONLY: other languages ignore it
        case 8: cycleLanguage(dir); break;
    }
    gfxApplySettings();
    musicSfx(SFX_MENU, 0);
}

// The pause menu's rows: Daily has no RESTART (its one attempt cannot be retried)
int pauseRows(const Game *g, int ids[PAUSE_ROWS_MAX])
{
    int n = 0;
    ids[n++] = PAUSE_RESUME;
    if (g->mode != MODE_DAILY) ids[n++] = PAUSE_RESTART;
    ids[n++] = PAUSE_GUIDE;
    ids[n++] = PAUSE_QUIT;
    return n;
}

// HOW TO PLAY: from the title or the pause menu, back to wherever it was opened from
static void openGuide(int from)
{
    G.guideFrom = from;
    G.guidePage = 0;
    G.state = ST_GUIDE;
}

static void quitToTitle(void)
{
    bool wasTraining = G.training;
    G.training = false;
    // walking away from a scored Daily forfeits it: the attempt is spent, so the score so far stands
    if (G.mode == MODE_DAILY && G.state == ST_PAUSE) recordScore();
    G.practice = false;
    G.mode = MODE_CLASSIC;
    G.shelf = 1;
    G.score = 0;
    G.twist = 0;
    G.armed = 0; G.peekLatch = 0;
    boardNewShelf(&G);
    G.state = ST_TITLE;
    G.msg[0] = 0; G.msgTimer = 0; pendingN = 0;
    refreshClock();
    gfxFadeIn();
    musicMenu();
    if (!wasTraining) settingsSave();
}

static void enterFail(void)
{
    clearSticky();
    dropStroke();
    G.state = ST_FAIL;
    boardClearChain(&G);
    if (G.mode == MODE_CLASSIC && !G.training) {
        if (G.lives > 0) G.lives--;   // a failed shelf costs a bookmark
        if (G.lives == 0) S.gamesPlayed++;   // the last bookmark: the run is over
    }
    // a failed shelf with a bookmark left is retried from its start score: those points are not the player's, so they
    // record nothing (the run's score is recorded, and saved, when it ends)
    if (G.mode != MODE_CLASSIC || G.lives == 0) recordAndSave();
    gfxShake(14);
    gfxFlash();
    G.peekHeld = 0; G.armed = 0; G.peekLatch = 0;
    musicPeek(false);
    G.stateTimer = 0;
    musicFail(G.fail);
}

// Sparks on the gem(s) that caught fire this turn (spawnFire leaves them in fireC/fireR).
static void burstNewFlames(void)
{
    for (int i = 0; i < G.fireN; i++) gfxBurst(G.fireC[i], G.fireR[i], BURST_FIRE, G.cell[G.fireC[i]][G.fireR[i]].letter);
    G.fireN = 0;
}

// The board was just re-dealt because no word was left (board.c reshuffle): say so on the message line and the board
static void announceShuffle(void)
{
    if (!G.shuffled) return;
    G.shuffled = 0;
    char m[MSG_LEN]; uiFmt(m, sizeof m, UI_MS_SHUFFLE, SHUFFLE_HEAT);
    setMsg(m, 120);
    gfxCallout(ui(UI_CO_SHUFFLE), CALLOUT_ACCENT);
    gfxShake(6);
}

// SELECT in play: the ghost drag traces a common word on the real board (a hint). Each shelf has HINTS_PER_SHELF; the
// hint prioritizes a flame, an unplayed word and lower-heat longer words. It stops at the first touch of the board.
static void useHint(void)
{
    if (G.hints <= 0 && !G.training) { setMsg(ui(UI_MS_NOHINT), 60); return; }
    boardClearChain(&G);
    dropStroke();                      // a stylus still down must not restart a chain and cancel the ghost
    // In the first practice stage, keep the lesson's numbered route.
    // A hint must not replace the word the player is learning.
    if (!(G.training && boardTrainingStage(&G) == 1 && G.hintLen > 0))
        G.hintLen = boardHintChain(&G, G.hintC, G.hintR, MAX_CHAIN);
    if (!G.hintLen) { setMsg(ui(UI_MS_NOHINTWORD), 60); return; }
    if (!G.training) G.hints--;
    // Following a word hint must chain gems. A one-shot PEEK latch otherwise
    // turns that first touch into a destructive peel instead of the shown word.
    G.peekLatch = 0; G.peekHeld = 0; G.armed = 0; musicPeek(false);
    G.hintReq = 1; G.hintIdle = 0; G.cueAge = 0;
    if (G.training) setMsg(ui(UI_TR_TRACE), 90);
    else {
        char m[MSG_LEN]; uiFmt(m, sizeof m, UI_MS_HINT, G.hints);
        setMsg(m, 90);
    }
    musicSfx(SFX_MENU, 0);
}

// Submit the current chain: score it, shatter the gems (in the colours they had), callouts.
static void submitChain(void)
{
    u8 cc[LIVE_CHAIN_MAX], cr[LIVE_CHAIN_MAX], cl[LIVE_CHAIN_MAX];
    int cn = G.chainLen;
    for (int i = 0; i < cn; i++) {
        cc[i] = G.chainC[i]; cr[i] = G.chainR[i];
        cl[i] = G.cell[cc[i]][cr[i]].letter;     // snapshot: gravity moves the letters
    }
    bool newClue = cn >= 3 && !G.wordClue[cc[cn - 1]][cr[cn - 1]];
    int gained = boardSubmit(&G);
    if (gained > 0) {
#ifdef WP_LONG_CLASSIC
        if(G.mode==MODE_CLASSIC&&!G.practice&&!G.training&&G.lastWordLen>MAX_WORD){
            bool record=longCareerNote((unsigned)langCur(),G.lastWord,(uint32_t)gained);
            if(record||longCareerSaveError())(void)longCareerFlush();
        }
#endif
        for (int i = 0; i < cn; i++) gfxBurst(cc[i], cr[i], BURST_SHATTER, cl[i]);
        char ps[12]; siprintf(ps, "+%d", gained);
        gfxPopup(cc[cn / 2], cr[cn / 2], ps, 1);
        musicWord(G.lastWordLen, gained, G.lastWordBurn != 0);
        gfxSubmitFlash();
        // callout, one per word, in priority order: the top-screen message and the word over the board
        if (G.lastWordLen >= 8) { setMsg(ui(UI_CO_SPECT), 60); gfxCallout(ui(UI_CO_SPECT), CALLOUT_GOLD); }
        else if (G.lastWordDiamonds >= 1) {
            // the "+N" popup sits on the middle gem: put PASS LINK on the diamond (or the
            // chain's first gem when the diamond is the middle one) so the two never stack
            int d = cn / 2;
            for (int i = 0; i < cn; i++) if (G.cell[cc[i]][cr[i]].state == CELL_SECRET) { d = i; break; }
            if (d == cn / 2) d = 0;
            gfxPopup(cc[d], cr[d], ui(UI_POP_LINK), 1);
            setMsg(ui(UI_CO_LINK), 60); gfxCallout(ui(UI_CO_LINK), CALLOUT_ACCENT);
        }
        else if (G.combo >= 3) {            // three words in a row without a peel: the streak is worth a callout of its own
            char cb[MSG_LEN]; uiFmt(cb, sizeof cb, UI_CO_COMBO, G.combo);
            setMsg(cb, 60); gfxCallout(cb, CALLOUT_ACCENT);
        }
        else if (G.lastWordLen >= 7) { setMsg(ui(UI_CO_EXCELLENT), 60); gfxCallout(ui(UI_CO_EXCELLENT), CALLOUT_GOLD); }
        else if (G.lastWordLen >= 5) { setMsg(ui(UI_CO_GOOD), 60); gfxCallout(ui(UI_CO_GOOD), CALLOUT_GOLD); }
        else if (G.lastWordRepeat) { setMsg(ui(UI_CO_AGAIN), 45); gfxCallout(ui(UI_CO_AGAIN), CALLOUT_ACCENT); }
        else if (G.lastWordTier == 2) { setMsg(ui(UI_CO_RARE), 60); gfxCallout(ui(UI_CO_RARE), CALLOUT_GOLD); }
        if (newClue) {
            int c = cc[cn - 1], r = cr[cn - 1];
            char cm[MSG_LEN]; uiFmt(cm, sizeof cm, UI_MS_WORDCLUE, G.wordClue[c][r] - 1);
            setMsg(cm, 150);
            gfxPopup(c, r, ui(UI_POP_CLUE), 1);
        }
        tutorWord();
        burstNewFlames();
        if (!G.fail) announceShuffle();
        if (G.fail) enterFail();
    } else if (G.chainLen >= 3) {
        char w[WORD_BUF]; boardChainWord(&G, w);
        if (G.training && boardTrainingStage(&G) == 1 &&
            boardWordOk(w, (int)strlen(w))) {
            // A dictionary-valid word missing the practice flame is a
            // correct spelling but the wrong lesson action.
            setMsg(ui(UI_C_F4), 120);
            gfxInvalidWord();
            musicSfx(SFX_INVALID, 0);
            return;
        }
        int dialect = boardWordSpelling(w, strlen(w));
        bool obscure = S.library == LIB_COMMON && boardWordTier(w, strlen(w)) == 2;
        setMsg(ui(dialect == 2 ? UI_MS_BRIT : dialect == 1 ? UI_MS_AMER : obscure ? UI_CO_OBSCURE : UI_MS_NOTLIB), 45);
        // the board callout stays short enough to pop at 2x (the top-screen message carries the full reason)
        gfxCallout(ui(dialect == 2 ? UI_CO_UK : dialect == 1 ? UI_CO_US : obscure ? UI_CO_OBSCURE : UI_CO_NOTWORD), CALLOUT_FIRE);
        gfxInvalidWord();
        musicSfx(SFX_INVALID, 0);
    }
}

// Pause: the chain is dropped so the shelf comes back at rest, peek lets go, the menu starts on RESUME
static void enterPause(void)
{
    gfxPress(PRESS_PAUSE);
    dropStroke();
    boardClearChain(&G);
    G.armed = 0; G.peekLatch = 0; G.peekHeld = 0; musicPeek(false);
    if (tutorOn() && G.tutorStep == TUTOR_DRAG && G.msgTimer < 0) tutorPrompt();
    G.pauseRow = 0; G.pauseArm = 0;
    G.state = ST_PAUSE;
}

// Activate a pause row. RESTART (a bookmark) and QUIT (the run) must be activated twice within 90 frames.
static void pauseActivate(int id)
{
    bool armed = G.pauseArm > 0 && G.pauseArmId == id;
    switch (id) {
        case PAUSE_RESUME:
            G.state = ST_PLAY;
            break;
        case PAUSE_RESTART:
            if (!G.training && G.mode == MODE_CLASSIC && G.lives <= 1) { setMsg(ui(UI_MS_LASTBOOK), 60); G.pauseArm = 0; break; }   // the last one cannot be spent
            if (!armed) { G.pauseArm = 90; G.pauseArmId = id; break; }
            G.pauseArm = 0;
            if (!G.training && G.mode == MODE_CLASSIC) G.lives--;
            G.score = G.shelfStartScore; startShelf(); G.state = ST_PLAY;
            break;
        case PAUSE_GUIDE:
            G.pauseArm = 0;
            openGuide(ST_PAUSE);
            break;
        case PAUSE_QUIT:
            if (!armed) { G.pauseArm = 90; G.pauseArmId = id; break; }
            G.pauseArm = 0;
            quitToTitle();
            break;
    }
}

// The guided first shelf also points at things in the world: a breathing ring and a bobbing pointer on the tail
// gem of a valid chain, on the PEEK button, on the armed cell, and once after a few idle seconds a ghost drag that
// traces a real word on the real board. A cue lasts only until the player does the thing, and never shows while the
// stylus is down.
static void updateCue(u32 held)
{
    int want = CUE_NONE;
    bool touching = (held & KEY_TOUCH) != 0;
    if (G.state == ST_PLAY && tutorOn() && !G.fail) {
        // A word gesture is only safe in chaining mode. Inspecting clues must
        // not leave a ghost or submit ring that would instead peel on touch.
        if (G.peekHeld && G.cue == CUE_GHOST && !G.hintReq && G.tutorStep == TUTOR_DRAG) G.ghostDone = 0;
        if (G.peekHeld || (held & (KEY_TOUCH | KEY_A | KEY_B | KEY_X | KEY_Y | KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R))) G.idleFrames = 0;
        else G.idleFrames++;
        if (G.tutorStep == TUTOR_DRAG && !touching && !G.peekHeld) {
            char w[WORD_BUF];
            if (G.chainLen >= 3) { boardChainWord(&G, w); if (boardWordOk(w, (int)strlen(w))) want = CUE_TAIL; }
            else if (G.chainLen == 0 && (!G.ghostDone || G.cue == CUE_GHOST) && G.idleFrames >= GHOST_IDLE_FRAMES) want = CUE_GHOST;   // once: it keeps going until its own end
        } else if (G.tutorStep >= TUTOR_PEEK && !touching && G.chainLen == 0) {
            if (G.armed) want = CUE_ARMED;
            else if (!G.peekHeld) want = CUE_PEEKBTN;
        } else if (G.tutorStep >= TUTOR_PEEK && G.armed) want = CUE_ARMED;
    } else G.idleFrames = 0;
    if (G.hintReq) {             // a hint: the same ghost drag, on request, until the player touches the board
        if (G.state != ST_PLAY || G.peekHeld || touching || G.chainLen > 0 || G.fail) G.hintReq = 0;
        else want = CUE_GHOST;
    }
    if (want == CUE_GHOST && G.cue != CUE_GHOST && !G.hintReq) {
        G.hintLen = boardHintChain(&G, G.hintC, G.hintR, MAX_CHAIN);
        G.ghostDone = 1;                         // shown once: whatever happens next
        if (!G.hintLen) want = CUE_NONE;
    }
    if (want != G.cue) { G.cue = want; G.cueAge = 0; }
    else G.cueAge++;
    if (G.cue == CUE_GHOST && G.cueAge > G.hintLen * GHOST_GEM_FRAMES + 30) { G.cue = CUE_NONE; G.cueAge = 0; G.hintReq = 0; }
}

// The chain grew or shrank this frame: a rising pentatonic tap or a short step back. A submit or a clear
// (the chain emptied from more than one gem) has its own sounds, so it is silent here.
static void chainSfx(int before)
{
    int now = G.chainLen;
    if (now > before) musicSfx(SFX_TAP, now);
    else if (now < before && !(now == 0 && before > 1)) musicSfx(SFX_UNTAP, now < 1 ? 1 : now);
}

static bool focusTrainingClue(void)
{
    int c,r;
    if (!boardTrainingClue(&G,G.wordClueC,G.wordClueR,&c,&r)) return false;
    G.wordClueC=(u8)c; G.wordClueR=(u8)r;
    G.curOn=0; G.armed=0;
    return true;
}

static void requestTrainingHint(u32 held)
{
    if (boardTrainingStage(&G)==4) {
        if (focusTrainingClue()) {
            G.peekLatch=(held & (KEY_L | KEY_R))==0;
            G.peekHeld=1; musicPeek(true);
            musicSfx(SFX_MENU,0);
        }
    } else if (boardTrainingStage(&G)==1) {
        if (held & (KEY_L | KEY_R)) setMsg(ui(UI_MS_PEEKRELEASE),120);
        else useHint();
    }
    dropStroke(); ignoreStroke=true;
}

// An open numbered hole is a clue, never another peel. In normal
// gameplay this applies in PEEK; final practice also allows plain taps.
static bool inspectOpenHole(int c, int r)
{
    if (c<0 || c>=COLS || r<0 || r>=ROWS ||
        G.cell[c][r].state!=CELL_HOLE) return false;
    G.wordClueC=(u8)c; G.wordClueR=(u8)r;
    G.armed=0; G.curOn=0;
    if (!strcmp(G.msg,ui(UI_TU_FIND))) setMsg("",0);
    musicSfx(SFX_MENU,0);
    return true;
}

static void handlePlay(u32 down, u32 held, touchPosition *t)
{
    if (down & KEY_X) { G.peekLatch = !G.peekLatch; gfxPress(PRESS_PEEK); }
    if ((down & KEY_TOUCH) && gfxInPeekButton(t->px, t->py)) { G.peekLatch = !G.peekLatch; gfxPress(PRESS_PEEK); }
    if ((down & KEY_TOUCH) && gfxInPauseButton(t->px, t->py)) { enterPause(); return; }
    if ((down & KEY_TOUCH) && gfxInGoalButton(t->px, t->py)) { enterPause(); openGuide(ST_PAUSE); return; }
    bool peekNow = (held & (KEY_L | KEY_R)) != 0 || G.peekLatch;
    if (peekNow != G.peekHeld) {
        G.peekHeld = peekNow; musicPeek(peekNow);
        if (tutorOn() && G.tutorStep == TUTOR_DRAG && G.msgTimer < 0) tutorPrompt();
    }
    if (!peekNow) G.armed = 0;

    if (down & KEY_START) { enterPause(); return; }
    if (G.training && (down & KEY_TOUCH) && gfxInTrainingHint(t->px,t->py) &&
        (boardTrainingStage(&G)==1 || boardTrainingStage(&G)==4)) {
        requestTrainingHint(held);
        return;
    }
    if ((down & KEY_SELECT) && !(held & KEY_TOUCH)) {
        if (G.training && boardTrainingStage(&G)==4) {
            requestTrainingHint(held);
            return;
        }
        // A physical shoulder still means PEEK. Instead of charging for a
        // word hint that cannot be followed, SELECT scans already-visible
        // numbered clues and moves the cursor to one worth inspecting.
        // A latched-only PEEK still uses the established SELECT word hint.
        if (held & (KEY_L | KEY_R)) {
            int c, r;
            int afterC = G.curOn ? G.curC : G.wordClueC;
            int afterR = G.curOn ? G.curR : G.wordClueR;
            if (boardNextUsefulClue(&G, afterC, afterR, &c, &r) >= CLUE_UNDECIDED) {
                G.curC = c; G.curR = r; G.curOn = 1; G.armed = 0;
                int total = G.cell[c][r].state == CELL_HOLE
                          ? boardBackNumber(&G, c, r) : G.wordClue[c][r] - 1;
                // This clue was already earned. Use the localized CLUE
                // label, not the NEW CLUE message reserved for word submits.
                char msg[MSG_LEN]; siprintf(msg, "%s: %d", ui(UI_POP_CLUE), total);
                setMsg(msg, 120); musicSfx(SFX_MENU, 0);
            } else setMsg(ui(UI_MS_PEEKRELEASE), 120);
        } else useHint();
    }
    // the idle offer: ten seconds of nothing with hints in hand, once a shelf (the guided shelf has its own ghost)
    if ((held & (KEY_TOUCH | KEY_A | KEY_B | KEY_X | KEY_Y | KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R)) || G.chainLen > 0) G.hintIdle = 0;
    else if (++G.hintIdle == HINT_IDLE_FRAMES && G.hints > 0 && !G.hintOffered && !tutorOn()) { G.hintOffered = 1; setMsg(ui(UI_MS_HINTIDLE), 150); }
    int chainBefore = G.chainLen;
    // B steps the chain back one gem, held for 20 frames it clears it; Y clears at once
    static int bHeld;
    if (held & KEY_B) { if (++bHeld == 20) { boardClearChain(&G); dropStroke(); } } else bHeld = 0;
    if ((down & KEY_B) && G.chainLen > 0) G.chainLen--;
    if (down & KEY_Y) { boardClearChain(&G); dropStroke(); gfxPress(PRESS_CLEAR); }

    // the d-pad moves a hex cursor; a real touch hands control back to the stylus
    if (down & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
        if (down & KEY_UP)    { if (G.curR > 0) G.curR--; }
        if (down & KEY_DOWN)  { if (G.curR < ROWS - 1) G.curR++; }
        if (down & KEY_LEFT)  { if (G.curC > 0) G.curC--; }
        if (down & KEY_RIGHT) { if (G.curC < COLS - 1) G.curC++; }
        G.curOn = 1;
    }
    if (down & KEY_TOUCH) G.curOn = 0;

    int c, r;
    bool touching = (held & KEY_TOUCH) != 0;
    if (touching && t->px == 0 && t->py == 0) touching = false;

    if (G.training ? boardTrainingStage(&G)==4 : G.peekHeld) {
        if ((down & KEY_TOUCH) && gfxCellAt(t->px,t->py,&c,&r) &&
            inspectOpenHole(c,r)) {
            dropStroke(); ignoreStroke=true; // no second gesture before lift
            return;
        }
        if ((down & KEY_A) && G.curOn && inspectOpenHole(G.curC,G.curR))
            return;
    }
    if (G.peekHeld) {
        dropStroke();                          // a stylus used for peeling is not a chain stroke when the peek ends
        // peel on release: a touch arms the gem under it, sliding off (or onto another gem) disarms,
        // lifting the stylus on the armed gem peels it. A latched peek is one-shot.
        bool peel = false;
        if ((down & KEY_TOUCH) && gfxCellAt(t->px, t->py, &c, &r)) { G.armed = 1; G.armC = c; G.armR = r; }
        else if (G.armed && touching && !(down & KEY_TOUCH)) {
            if (!gfxCellAt(t->px, t->py, &c, &r) || c != G.armC || r != G.armR) G.armed = 0;
        }
        if ((down & KEY_A) && G.curOn) { peel = true; c = G.curC; r = G.curR; G.armed = 0; G.peekLatch = 0; }   // A on the cursor arms and peels at once
        else if ((keysUp() & KEY_TOUCH) && G.armed) { peel = true; c = G.armC; r = G.armR; G.armed = 0; G.peekLatch = 0; }
        if (peel) {
            int letter = G.cell[c][r].letter;
            int trainingStage=boardTrainingStage(&G);
            int res = boardPeel(&G, c, r);
            if (trainingStage==3 && res==2 && boardTrainingStage(&G)==4)
                (void)focusTrainingClue();
            else if (trainingStage==4 && res==1) {
                G.wordClueC=(u8)c; G.wordClueR=(u8)r;
            }
            if (!res && G.training) {
                gfxNope(c, r);
                musicSfx(SFX_INVALID, 0);
                // A blocked peel is a teaching opportunity, not just a flash.
                setMsg(ui(boardTrainingStage(&G) == 1 ? UI_TU_DRAG : UI_TU_FIND), 120);
            } else if (res == 1 && G.training && !strcmp(G.msg, ui(UI_TU_FIND))) {
                // The marked hole was opened; don't carry a correction into
                // the next lesson step.
                setMsg("", 0);
            }
            if (res == 2) {
                gfxBurst(c, r, BURST_REVEAL, letter);
                int reward = boardPassLetterReward(G.shelf);   // every pass letter pays
                int streakBonus = G.lastStreakBonus;           // ... and a pass letter right after another pays a streak bonus on top
                G.score += reward + streakBonus;
                char ps[12]; siprintf(ps, "+%d", reward + streakBonus);
                gfxPopup(c, r, ps, 1);
                musicReveal(true);
                if (boardPassComplete(&G)) {
                    char s[MSG_LEN]; uiFmt(s, sizeof s, UI_MS_SHELFCLEARED, G.shelf); setMsg(s, 400);
                } else if (streakBonus > 0) {
                    char sm[MSG_LEN], sc[MSG_LEN];
                    uiFmt(sm, sizeof sm, UI_MS_STREAK, streakBonus, G.hitStreak); setMsg(sm, 90);
                    uiFmt(sc, sizeof sc, UI_CO_STREAK, G.hitStreak); gfxCallout(sc, CALLOUT_GOLD);
                } else { setMsg(ui(UI_MS_PASSFOUND), 90); gfxCallout(ui(UI_CO_PASSLETTER), CALLOUT_ACCENT); }
            } else if (res == 1) { musicSfx(SFX_PEEL, 0); musicReveal(false); }
            else if (res == 3 || res == -1) { musicSfx(SFX_SCORCH, 0); setMsg(ui(UI_CO_SCORCHED), 60); gfxCallout(ui(UI_CO_SCORCHED), CALLOUT_FIRE); gfxBurst(c, r, BURST_SCORCH, letter); gfxShake(6); }
            burstNewFlames();
            if (!G.fail) announceShuffle();
            if (res >= 1 && !G.fail && !boardPassComplete(&G)) tutorPeel(res, c, r);   // after the gameplay messages, so the guide's line wins
            // the peel that completes the pass wins the shelf even if its turn ended badly
            if (G.fail && !boardPassComplete(&G)) { enterFail(); return; }
            if (boardPassComplete(&G)) {
                G.state = ST_PASSED; G.stateTimer = 0; G.fail = FAIL_NONE;
                dropStroke();
                if (!G.training && G.shelf == 1) tutorFinish();       // the first shelf is cleared: the guide has done its job
                clearSticky();
                boardClearChain(&G);
                G.peekHeld = 0; G.armed = 0; G.peekLatch = 0; musicPeek(false);
                // shelf bonus, a speed bonus for a quick pass, and a bonus for a tidy peel count
                int shelfBonus = boardShelfBonus(G.shelf);
                G.speedBonus = boardSpeedBonus(G.shelf, G.turn);
                G.peelBonus = boardPeelBonus(G.shelf, G.peels, G.passLen, &G.passBonusKind);
                G.score += shelfBonus + G.speedBonus + G.peelBonus;
                if (G.lockdown && G.mode == MODE_CLASSIC && G.lives < BOOKMARKS_MAX) G.lives++;   // a Lockdown shelf earns a bookmark back
                if (G.passBonusKind == 2)                // a perfect pass: every diamond sparkles
                    for (int dc = 0; dc < COLS; dc++)
                        for (int dr = 0; dr < ROWS; dr++)
                            if (G.cell[dc][dr].state == CELL_SECRET) gfxBurst(dc, dr, BURST_REVEAL, G.cell[dc][dr].letter);
                musicPassComplete();
                recordAndSave();
            }
        }
        return;
    }

    // Chain input. Between two samples a fast stylus can skip gems: walk the segment and feed every
    // gem it crosses that touches the tail as a drag (never a restart), then the final point.
    static int lastTx, lastTy;
    if (!touching) { wasTouching = false; ignoreStroke = false; }
    else if (!wasTouching && !(down & KEY_TOUCH)) ignoreStroke = true;   // the stylus came down on another screen (a title button): not a chain
    else if (ignoreStroke) { lastTx = t->px; lastTy = t->py; }      // a submit tap's stylus is still down
    else {
        bool fresh = (down & KEY_TOUCH) != 0;
        if (fresh) wasTouching = false;       // a new stroke never interpolates from an old one
        if (wasTouching && G.chainLen > 0) {
            int dx = t->px - lastTx, dy = t->py - lastTy;
            int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
            int mx = adx > ady ? adx : ady;
            if (mx > 8) {
                int steps = mx / 4;
                for (int i = 1; i < steps; i++) {
                    int sx = lastTx + dx * i / steps, sy = lastTy + dy * i / steps;
                    if (!gfxCellAt(sx, sy, &c, &r)) continue;
                    int tc = G.chainC[G.chainLen - 1], tr = G.chainR[G.chainLen - 1];
                    int nc[6], nr[6], n = boardNeighbors(tc, tr, nc, nr);
                    for (int k = 0; k < n; k++)
                        if (nc[k] == c && nr[k] == r) { boardChainTouch(&G, c, r, false); break; }
                }
            }
        }
        if (gfxCellAt(t->px, t->py, &c, &r)) {
            enum ChainTouch ct = boardChainTouch(&G, c, r, fresh);
            if (ct == CT_SUBMIT_TAP) { submitChain(); ignoreStroke = true; }
            else if (ct == CT_NOT_ADJACENT) { gfxNope(c, r); if (fresh) musicSfx(SFX_INVALID, 0); }
        } else if (fresh) {
            if (gfxInSubmit(t->px, t->py)) { gfxPress(PRESS_SUBMIT); submitChain(); }
            else if (gfxInClear(t->px, t->py)) { gfxPress(PRESS_CLEAR); boardClearChain(&G); }
        }
        lastTx = t->px; lastTy = t->py; wasTouching = true;
    }
    if (down & KEY_A) {
        if (G.curOn) {
            int tc = G.chainLen ? G.chainC[G.chainLen - 1] : -1, tr = G.chainLen ? G.chainR[G.chainLen - 1] : -1;
            if (G.chainLen >= 3 && tc == G.curC && tr == G.curR) { gfxPress(PRESS_SUBMIT); submitChain(); }
            else {
                enum ChainTouch ct = boardChainCursor(&G, G.curC, G.curR);
                if (ct == CT_NOT_ADJACENT || ct == CT_RESTARTED) { gfxNope(G.curC, G.curR); if (ct == CT_NOT_ADJACENT) musicSfx(SFX_INVALID, 0); }
            }
        } else { gfxPress(PRESS_SUBMIT); submitChain(); }
    }
    chainSfx(chainBefore);
    // After the first accepted word, give returning/graduated players a
    // single timely reminder, but never overwrite the new-clue callout or
    // interrupt a word gesture. Keep the ordinary idle hint independent.
    if (!G.training && G.shelf == 1 && G.mode == MODE_CLASSIC && S.tutorDone &&
        !G.hintShown && !G.peels && G.wordsThisShelf && G.msgTimer==0 &&
        !G.chainLen && !touching) {
        G.hintShown = 1;
        { char hm[MSG_LEN]; uiFmt(hm, sizeof hm, UI_TU_PEELHINT, handKey()); setMsg(hm, 300); }
    }
}

// Independent board-size Word Hunt. All scoring/progression is local to
// this mode; neither seeded Daily boards nor the original career is changed.
static bool variantAccept(const char *word,unsigned len,void *context)
{
    (void)context;
    if(len>MAX_WORD && (S.library!=LIB_FULL ||
       (langCur()==LANG_EN&&S.spelling!=SPELL_BOTH)))return false;
    if(boardWordOk(word,(int)len))return true;
#ifdef WP_LATIN_GROWTH
    if(len<=MAX_WORD && S.library==LIB_FULL && (langCur()!=LANG_EN||S.spelling==SPELL_BOTH) && dictExtraLookup(word,(int)len))return true;
#endif
    return false;
}
static uint32_t variantRandom(void)
{
    variantShelf.rng=variantShelf.rng*1664525u+1013904223u;
    return variantShelf.rng;
}
static bool variantDeal(const char *target)
{
    if(!vsDeal(&variantShelf,target))return false;
    uint8_t reserved[VS_CELLS];char words[4][6],sample[MAX_WORD+1];
    if(!vsBonusMask(&variantShelf,reserved))return true;
    unsigned planted=0,goal=2u+variantShelf.size;
    unsigned freeCells=vsBonusFree(&variantShelf,reserved);
    for(unsigned i=0;i<24&&planted<goal&&freeCells>=3;i++){
        unsigned choices=freeCells>=5?3u:freeCells-2u;
        int len=3+(int)((variantRandom()>>8)%choices);
        if(!dictSampleWord(len,variantRandom()>>8,sample)||
           !variantAccept(sample,(unsigned)len,NULL))continue;
        bool duplicate=false;
        for(unsigned j=0;j<planted;j++)if(!strcmp(words[j],sample))duplicate=true;
        if(!duplicate&&vsPlantBonus(&variantShelf,reserved,sample)){
            memcpy(words[planted++],sample,(size_t)len+1);
            freeCells-=vsFit(&variantShelf,sample);
        }
    }
    return true;
}
static bool variantPick(void)
{
    char previous[VS_WORD_MAX+1],chosen[VS_WORD_MAX+1]={0},sample[MAX_WORD+1];
    strcpy(previous,variantShelf.target);
    unsigned eligible=0,limit=vsRoundLimit(&variantShelf,false);
    unsigned bestTiles=0;
    // Three ordinary rounds followed by a shorter recovery round. On the
    // third round prioritize the longest eligible goal (reservoir ties).
    // Keep the full vocabulary available for manual submissions at all times.
    unsigned phase=variantShelf.goals%4u;
    // The enumerator contains only exact rare spellings from the active
    // dictionary. Skip it entirely if the rules cannot accept a long word.
    // QU can make a 21+ letter spelling fit fewer than 21 physical tiles.
    if(phase!=3u&&S.library==LIB_FULL&&
       (langCur()!=LANG_EN||S.spelling==SPELL_BOTH)&&
       limit*(variantShelf.rules.qu?2u:1u)>MAX_WORD){
        for(unsigned i=0;;i++){
            const char *word=dictLongEntry(i);if(!word)break;
            unsigned tiles=vsFit(&variantShelf,word);
            if(tiles<3||tiles>limit||!strcmp(word,previous))continue;
            // No redundant dictionary search: this is a validated entry
            // from the very same locale table used by longLookup.
            if(phase==2u){
                if(tiles<bestTiles)continue;
                if(tiles>bestTiles){bestTiles=tiles;eligible=0;}
            }
            if((variantRandom()>>8)%++eligible==0)strcpy(chosen,word);
        }
        if(chosen[0])return variantDeal(chosen);
    }
    // Recovery rounds use approximately half the ordinary target length,
    // without changing board size, scoring, or accepted word length.
    unsigned baseLimit=limit>MAX_WORD?MAX_WORD:limit;
    int wanted=(int)baseLimit-(int)((variantRandom()>>8)%3);
#ifdef WP_LATIN_GROWTH
    // One in three eligible goals samples the active source-backed supplement
    // first. Bound I/O; the ordinary base target remains the fallback.
    if(S.library==LIB_FULL&&(langCur()!=LANG_EN||S.spelling==SPELL_BOTH)&&variantRandom()%3u==0){
        for(int len=wanted;len>=3;len--){
            for(unsigned tries=0;tries<3;tries++){
                if(dictExtraSampleWord(len,variantRandom()>>8,sample)&&strcmp(sample,previous)&&
                   vsFit(&variantShelf,sample)&&variantAccept(sample,(unsigned)len,NULL))
                    return variantDeal(sample);
            }
        }
    }
#endif
    for(int len=wanted;len>=3;len--){
        for(int tries=0;tries<16;tries++){
            if(dictSampleWord(len,variantRandom()>>8,sample)&&strcmp(sample,previous)&&
               vsFit(&variantShelf,sample)&&variantAccept(sample,(unsigned)len,NULL))
                return variantDeal(sample);
        }
    }
    // A validated theme/password is the deterministic fallback.
    for(int len=POOL_MAX_LEN;len>=POOL_MIN_LEN;len--)
        for(int theme=0;theme<poolThemeCount();theme++){
            int count=poolCount(theme,len);if(!count)continue;
            unsigned start=(variantRandom()>>8)%(unsigned)count;
            unsigned attempts=count<8?(unsigned)count:8u;
            for(unsigned k=0;k<attempts;k++){
                poolWord(theme,len,(int)((start+k)%(unsigned)count),sample);
                unsigned tiles=vsFit(&variantShelf,sample);
                if(tiles&&tiles<=limit&&strcmp(sample,previous)&&variantAccept(sample,(unsigned)len,NULL))
                    return variantDeal(sample);
            }
        }
    return previous[0]&&variantDeal(previous);
}
static bool variantEnter(unsigned size,uint32_t seed)
{
#ifdef WP_NATIVE_HUNT
    if(selectedLanguage()==LANG_RU||selectedLanguage()==LANG_UK){
        int locale=selectedLanguage()-LANG_RU;
        (void)langLoad(LANG_EN);
        gfxLoading(locale?"УКРАЇНСЬКА":"РУССКИЙ");
        if(!scriptPreviewOpenHunt(locale))return false;
        if(!chBegin(&cyrHunt,size,seed,&scriptPreviewDict,&scriptPreviewTiles)){
            scriptPreviewClose();return false;
        }
        G.chainLen=0;G.state=ST_CYR_HUNT;G.msg[0]=0;G.msgTimer=0;gfxFadeIn();musicMenu();return true;
    }
    if(selectedLanguage()>=LANG_ZH_HANS&&selectedLanguage()<LANG_PICK_COUNT){
        int locale=selectedLanguage()-LANG_ZH_HANS;
        (void)langLoad(LANG_EN);
        gfxLoading(cjkLocaleName(locale));
        if(!cjkHuntEnter(locale,size,seed,S.hand==HAND_LEFT,settingsPersistent()?settingsCfgPath():NULL)){
            if(!cjkAvailable(locale)){gameSetLanguage(LANG_EN);settingsSave();}
            return false;
        }
        G.chainLen=0;G.state=ST_NATIVE_HUNT;G.msg[0]=0;G.msgTimer=0;gfxFadeIn();musicMenu();return true;
    }
#endif
    if(selectedLanguage()>=LANG_COUNT)return false;
    const LangTables *t=langTables();VsRules rules;
    memcpy(rules.weight,t->weight,26);memcpy(rules.value,t->value,26);rules.qu=t->qu!=0;
    if(!vsBegin(&variantShelf,size,seed,&rules)||!variantPick())return false;
    G.chainLen=0;G.state=ST_VARIANT;G.msg[0]=0;G.msgTimer=0;gfxFadeIn();musicMenu();
    return true;
}
static void variantTraceInput(VsGame *v,u32 down,u32 held,const touchPosition *t,bool left,bool native)
{
    (void)native;
    unsigned before=v->len;
    if(down&KEY_UP)(void)vsCursorMove(v,0,-1);
    else if(down&KEY_DOWN)(void)vsCursorMove(v,0,1);
    else if(down&KEY_LEFT)(void)vsCursorMove(v,-1,0);
    else if(down&KEY_RIGHT)(void)vsCursorMove(v,1,0);
    else if(down&KEY_SELECT){
        if(v->cursorActive)(void)vsCursorSelect(v);
#ifdef WP_NATIVE_HUNT
        else if(native)(void)nhHint(&cyrHunt.game);
#endif
        else (void)vsHint(v);
    }
    else (void)vsTouch(v,(down&KEY_TOUCH)!=0,(held&KEY_TOUCH)!=0,t->px,t->py,left);
    if(v->len>before)musicSfx(SFX_TAP,(int)v->len);
    else if(v->len<before)musicSfx(SFX_UNTAP,(int)v->len);
}
static void variantAction(void)
{
    if(variantShelf.waiting){
        if(variantShelf.matched){if(!variantPick())variantDeal(variantShelf.target);}
        else (void)vsResumeSide(&variantShelf);
        return;
    }
    int result=vsSubmit(&variantShelf,variantAccept,NULL);
    if(result==VS_REJECTED){musicSfx(SFX_INVALID,0);return;}
    musicWord((int)strlen(variantShelf.last),(int)variantShelf.points,false);
    vhNote((unsigned)langCur(),variantShelf.size,(unsigned)strlen(variantShelf.last),variantShelf.score,result==VS_TARGET);
    if(vhPersistent())(void)vhFlush();
    if(vhCompactProgress()>=VS_UNLOCK_GOALS){
        variantLargeAvailable=true;
        if(!variantLargeSaved&&settingsPersistent())
            variantLargeSaved=vsUnlockWrite(settingsCfgPath());
    }
    gfxFlash();
}

// The results and fail cards ignore taps for their first frames (the stylus that made the last peel is still landing);
// a tap after CARD_QUEUE_FROM is remembered and applied when the gate opens.
#define CARD_QUEUE_FROM 10
static bool cardTapQueued;
static int trainingCardQueued;

int main(void)
{
    settingsInit();
#ifdef WP_LONG_CLASSIC
    longCareerLoad(settingsPersistent()?settingsCfgPath():NULL);
#endif
    legendAwards=legendSavedAwards=legendReadAwards(settingsPersistent()?settingsCfgPath():NULL);
    variantLargeAvailable=variantLargeSaved=vsUnlockRead(settingsPersistent()?settingsCfgPath():NULL);
    vhLoad(settingsPersistent()?settingsCfgPath():NULL);
    variantLargeAvailable|=vhCompactProgress()>=VS_UNLOCK_GOALS;
#ifdef WP_CYR_MAIN
    scriptCareerLoad(settingsPersistent()?settingsCfgPath():NULL);
#endif
    gfxInit();
    dictInit();
    poolsInit();
    langInit();                       // NitroFS; without it only English is available
#ifdef WP_CJK_MAIN
    cjkProbe();
#endif
    musicInit();
    memset(&G, 0, sizeof(G));
    G.state = ST_TITLE;
    G.shelf = 1;
    if (S.language != LANG_EN) {     // the saved language, if its files are on this ROM; English otherwise
        int want = S.language;
        S.language = LANG_EN;
#ifdef WP_CYR_MAIN
        if (want==LANG_RU || want==LANG_UK) S.language=(u8)want;
#ifdef WP_CJK_MAIN
        else if(want>=LANG_ZH_HANS&&want<LANG_PICK_COUNT&&pickerAvailable(want))S.language=(u8)want;
#endif
        else
#endif
        if (langAvailable(want) && langLoad(want)) S.language = (u8)langCur();
        if (S.language!=want) settingsSave();
    }
    boardNewShelf(&G);
    refreshClock();
    if (!S.languageChosen) {         // first boot: choose a language before the title (only when there is a choice)
        bool other = false;
        for (int i = 1; i < LANG_PICK_COUNT; i++) other = other || pickerAvailable(i);
        if (other) { G.langPick = selectedLanguage(); G.langFrom = ST_TITLE; G.state = ST_LANGPICK; }
    }
    unsigned seedCounter = 0;

    while (1) {
        gfxLateSample();
        scanKeys();
        u32 down = keysDown(), held = keysHeld();
        touchPosition t; touchRead(&t);
        seedCounter++;

        switch (G.state) {
            case ST_TITLE:
#if defined(WP_CYR_PREVIEW) && !defined(WP_CYR_MAIN)
                // Hold L+R, press Y: engineering-only Russian/Ukrainian DS
                // preview. Never enters the production language selector or
                // writes a partially translated locale into the save card.
                if ((down & KEY_Y) && (held & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) {
                    if (!enterScriptPreview(0, seedCounter, ST_TITLE))
                        setMsg("CYRILLIC DEMO FILES MISSING", 110);
                    break;
                }
#endif
                if((down&KEY_SELECT)&&(held&(KEY_L|KEY_R))==(KEY_L|KEY_R)){
                    bool unlocked=S.tutorDone||S.shelvesCleared;
                    unsigned cleared=S.shelvesCleared;
#ifdef WP_NATIVE_HUNT
                    int selected=selectedLanguage();
                    if(selected>=LANG_RU&&selected<LANG_PICK_COUNT){
                        unsigned nativeCleared=scriptCareer[selected-LANG_COUNT].cleared;
                        unlocked|=nativeCleared>0;
                        if(nativeCleared>=5)cleared=5;
                    }else
#endif
                    if(selectedLanguage()>=LANG_COUNT){setMsg("WORD HUNT UNAVAILABLE HERE",110);break;}
                    if(!unlocked){setMsg("FINISH TRAINING TO UNLOCK",110);break;}
                    variantLargeAvailable|=cleared>=5||(legendAwards&(1u<<3))!=0;
                    if(!variantEnter(VS_SMALL,seedCounter))setMsg("WORD HUNT UNAVAILABLE",110);
                    break;
                }
                if ((down & KEY_X) && (held & (KEY_L|KEY_R)) == (KEY_L|KEY_R) &&
                    (S.tutorDone || S.shelvesCleared>0)) {
                    legendStart(&legendShelf,0,seedCounter);G.state=ST_LEGEND;gfxFadeIn();break;
                }
                if (seedCounter % 60 == 0) refreshClock();   // midnight passes under an idle title
                if (down & KEY_TOUCH) {
                    // only the drawn buttons do anything; a stray tap elsewhere is ignored
                    srand(seedCounter ^ (t.px << 8) ^ t.py);
                    if (gfxInTitleOptions(t.px, t.py)) { G.state = ST_OPTIONS; G.optRow = 0; musicSfx(SFX_MENU, 0); }
                    else if (gfxInTitleDaily(t.px, t.py)) startSelectedGame(MODE_DAILY,false,seedCounter);
                    else if (gfxInTitleClassic(t.px, t.py)) startSelectedGame(MODE_CLASSIC,false,seedCounter);
                    else if (gfxInTitleTraining(t.px, t.py)) startSelectedGame(MODE_CLASSIC,true,seedCounter);
                    else if (gfxInTitleLedger(t.px, t.py)) { G.state = ST_STATS; musicSfx(SFX_MENU, 0); }
                    else if (gfxInTitleGuide(t.px, t.py)) openGuide(ST_TITLE);
                    else if (gfxInTitleLanguage(t.px, t.py)) { G.langPick = selectedLanguage(); G.langFrom = ST_TITLE; G.state = ST_LANGPICK; }
                } else if ((down & KEY_A) && (held & KEY_L)) startSelectedGame(MODE_CLASSIC,true,seedCounter);
                else if (down & (KEY_START | KEY_A)) { srand(seedCounter); startSelectedGame(MODE_CLASSIC,false,seedCounter); }
                else if (down & (KEY_LEFT | KEY_L)) { gfxTipFlip(-1); musicSfx(SFX_MENU, 0); }
                else if (down & (KEY_RIGHT | KEY_R)) { gfxTipFlip(1); musicSfx(SFX_MENU, 0); }
                else if (down & KEY_SELECT) startSelectedGame(MODE_DAILY,false,seedCounter);
                else if (down & KEY_Y) { G.state = ST_OPTIONS; G.optRow = 0; musicSfx(SFX_MENU, 0); }
                else if (down & KEY_X) { G.state = ST_STATS; musicSfx(SFX_MENU, 0); }
                else if (down & KEY_B) openGuide(ST_TITLE);
                break;
            case ST_LEGEND: {
                if (down & KEY_START) { G.state=ST_TITLE;gfxFadeIn();break; }
                if (down & KEY_X) { legendStart(&legendShelf,legendShelf.challenge,seedCounter);break; }
                if (down & (KEY_L|KEY_R)) {
                    unsigned k=(legendShelf.challenge+((down&KEY_R)?1:LEG_COUNT-1))%LEG_COUNT;
                    legendStart(&legendShelf,k,seedCounter);break;
                }
                if (down & KEY_Y) legendClear(&legendShelf);
                if (down & KEY_B) legendBack(&legendShelf);
                if (held & KEY_TOUCH) {
                    int x=(int)t.px-10,c=x>=0?x/27:-1;
                    if(c>=0&&c<LEG_COLS) {
                        int y=(int)t.py-9-(c&1)*5;
                        int r=y>=0?y/22:-1;
                        if(r>=0&&r<LEG_ROWS&&x%27<24&&y%22<19)
                            legendAdd(&legendShelf,(unsigned)(c*LEG_ROWS+r));
                    }
                }
                if ((down&KEY_A)||((down&KEY_TOUCH)&&t.px>=204&&t.py>=94&&t.py<126)) {
                    if (legendSubmit(&legendShelf)) {
                        unsigned bit=1u<<legendShelf.challenge;legendAwards|=bit;
                        if (settingsPersistent()&&legendWriteAward(settingsCfgPath(),legendShelf.challenge))
                            legendSavedAwards|=bit;
                        gfxFlash();
                    } else if (!legendShelf.won) gfxInvalidWord();
                }
                if ((down&KEY_TOUCH)&&t.px>=204&&t.py>=131&&t.py<160) legendClear(&legendShelf);
                break;
            }
#ifdef WP_NATIVE_HUNT
            case ST_CYR_HUNT: {
                VsGame *v=&cyrHunt.game.grid;
                int logPanel=vsPanelX(S.hand==HAND_LEFT);
                bool logTap=(down&KEY_TOUCH)&&t.px>=logPanel&&t.px<logPanel+46&&t.py<44;
                if(logTap||((down&KEY_SELECT)&&(held&KEY_DOWN))||
                   (v->logOpen&&(down&(KEY_B|KEY_START|KEY_A)))){
                    vsToggleLog(v);break;
                }
                if(v->logOpen)break;
                if(down&KEY_START){
                    if(vhPersistent())(void)vhFlush();
                    cyrHunt.dict=NULL;cyrHunt.tiles=NULL;scriptPreviewClose();
                    G.state=ST_TITLE;gfxFadeIn();musicMenu();break;
                }
                bool left=S.hand==HAND_LEFT;
                int panel=vsPanelX(left);
                bool tap=(down&KEY_TOUCH)&&t.px>=panel&&t.px<panel+46;
                if((down&(KEY_L|KEY_R))||(tap&&t.py>=48&&t.py<77)){
                    unsigned count=variantLargeAvailable?VS_SIZE_COUNT:VS_LARGE;
                    unsigned size=(v->size+((down&KEY_L)?count-1:1))%count;
                    // Keep the already validated pack; never reopen it for size changes.
                    if(!chBegin(&cyrHunt,size,seedCounter,&scriptPreviewDict,&scriptPreviewTiles)){
                        cyrHunt.dict=NULL;cyrHunt.tiles=NULL;scriptPreviewClose();
                        G.state=ST_TITLE;gfxFadeIn();setMsg("WORD HUNT UNAVAILABLE",110);
                    }
                    break;
                }
                if(tap&&t.py>=78&&t.py<93){(void)nhHint(&cyrHunt.game);break;}
                if(down&KEY_X){vsInputCancel(v);if(!v->waiting)(void)chRedeal(&cyrHunt);break;}
                if(down&KEY_B){vsInputCancel(v);if(vsBack(v))musicSfx(SFX_UNTAP,(int)v->len);}
                else if((down&KEY_Y)||(tap&&t.py>=131&&t.py<160)){vsInputCancel(v);vsClear(v);}
                else if((down&KEY_A)||(tap&&t.py>=94&&t.py<123)){
                    vsInputCancel(v);
                    if(v->waiting){
                        if(v->matched)(void)chNext(&cyrHunt);
                        else (void)vsResumeSide(v);
                    }else{
                        int result=chSubmit(&cyrHunt);
                        if(result!=VS_REJECTED){
                            (void)vhNote((unsigned)selectedLanguage(),v->size,cyrHunt.game.lastLen,v->score,result==VS_TARGET);
                            if(vhPersistent())(void)vhFlush();
                            if(vhCompactProgress()>=VS_UNLOCK_GOALS){
                                variantLargeAvailable=true;
                                if(!variantLargeSaved&&settingsPersistent())variantLargeSaved=vsUnlockWrite(settingsCfgPath());
                            }
                            musicWord((int)cyrHunt.game.lastLen,(int)v->points,false);gfxFlash();
                        }else musicSfx(SFX_INVALID,0);
                    }
                }else variantTraceInput(v,down,held,&t,left,true);
                break;
            }
#endif
            case ST_VARIANT: {
                int logPanel=vsPanelX(S.hand==HAND_LEFT);
                bool logTap=(down&KEY_TOUCH)&&t.px>=logPanel&&t.px<logPanel+46&&t.py<44;
                if(logTap||((down&KEY_SELECT)&&(held&KEY_DOWN))||
                   (variantShelf.logOpen&&(down&(KEY_B|KEY_START|KEY_A)))){
                    vsToggleLog(&variantShelf);break;
                }
                if(variantShelf.logOpen)break;
                if(down&KEY_START){if(vhPersistent())(void)vhFlush();G.state=ST_TITLE;gfxFadeIn();break;}
                bool left=S.hand==HAND_LEFT;
                int panel=vsPanelX(left);
                bool panelTap=(down&KEY_TOUCH)&&t.px>=panel&&t.px<panel+46;
                bool sizeTap=panelTap&&t.py>=48&&t.py<77;
                if((down&(KEY_L|KEY_R))||sizeTap){
                    unsigned count=variantLargeAvailable?VS_SIZE_COUNT:VS_LARGE;
                    unsigned size=(variantShelf.size+((down&KEY_L)?count-1:1))%count;
                    (void)variantEnter(size,seedCounter);break;
                }
                VsGame *v=&variantShelf;
                if(panelTap&&t.py>=78&&t.py<93){(void)vsHint(v);break;}
                if(down&KEY_X){vsInputCancel(v);if(!v->waiting)(void)variantDeal(v->target);break;}
                if(down&KEY_B){vsInputCancel(v);if(vsBack(v))musicSfx(SFX_UNTAP,(int)v->len);}
                else if((down&KEY_Y)||(panelTap&&t.py>=131&&t.py<160)){vsInputCancel(v);vsClear(v);}
                else if((down&KEY_A)||(panelTap&&t.py>=94&&t.py<123)){
                    vsInputCancel(v);variantAction();
                }else variantTraceInput(v,down,held,&t,left,false);
                break;
            }
            case ST_GUIDE: {     // eight pages: LEFT/RIGHT or L/R or the buttons or a page dot flip them; B, START or BACK leaves
                int hit = (down & KEY_TOUCH) ? gfxGuideHit(t.px, t.py) : GH_NONE, dir = 0;
                if (down & (KEY_TOUCH | KEY_A | KEY_B | KEY_X | KEY_Y | KEY_START | KEY_SELECT | KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_L | KEY_R)) gfxGuideSkip();   // any press finishes the typing (a page flip then starts the next page's)
                if ((down & (KEY_B | KEY_START)) || hit == GH_BACK) { G.state = G.guideFrom; break; }
                if (down & (KEY_RIGHT | KEY_R)) dir = 1;
                else if (down & (KEY_LEFT | KEY_L)) dir = -1;
                else if (down & KEY_A) { if (G.guidePage == GUIDE_PAGES - 1) { G.state = G.guideFrom; break; } dir = 1; }   // A reads on, and closes after the last page
                else if (hit == GH_NEXT) dir = 1;
                else if (hit == GH_PREV) dir = -1;
                else if (hit >= GH_DOT && hit < GH_DOT + GUIDE_PAGES) G.guidePage = hit - GH_DOT;
                if (dir) G.guidePage = (G.guidePage + GUIDE_PAGES + dir) % GUIDE_PAGES;
                break;
            }
            case ST_LANGPICK: {  // tap a language, or UP/DOWN and A; B backs out once a language has been chosen
                int hit = (down & KEY_TOUCH) ? gfxLangPickRowAt(t.px, t.py) : -1;
                if (down & KEY_UP)   G.langPick = pickerNextAvailable(G.langPick, -1);
                else if (down & KEY_DOWN) G.langPick = pickerNextAvailable(G.langPick, 1);
                else if(down&(KEY_LEFT|KEY_RIGHT)){
                    int next=gfxLangPickAcross(G.langPick,(down&KEY_LEFT)?-1:1);
                    if(next>=0&&pickerAvailable(next))G.langPick=next;
                }
                bool go = (down & (KEY_A | KEY_START)) != 0;
                if (hit >= 0 && pickerAvailable(hit)) { G.langPick = hit; go = true; }
                if ((down & KEY_B) && S.languageChosen) { G.state = G.langFrom; break; }
                if (go && pickerAvailable(G.langPick)) {
#ifdef WP_CYR_PREVIEW
                    if (G.langPick >= LANG_COUNT) {
#ifdef WP_CYR_MAIN
                        G.state=G.langFrom;
                        selectScriptLanguage(G.langPick);
                        musicSfx(SFX_MENU,0);
                        break;
#else
                        // A named beta board, not a release locale. Leave
                        // S.language and the save format completely untouched.
                        int which = G.langPick - LANG_COUNT;
                        if (enterScriptPreview(which, seedCounter, G.langFrom)) {
                            musicSfx(SFX_MENU, 0);
                        } else {
                            setMsg("RU/UK PREVIEW FILES MISSING", 110);
                        }
                        break;
#endif
                    }
#endif
                    G.state = G.langFrom;
                    gameSetLanguage(G.langPick);
                    if (langLoadFailed()) {       // a pack may disappear after initial probing
                        G.state = ST_LANGPICK;     // keep the load error visible; do not save a failed choice
                        G.langPick = langCur();
                    } else settingsSave();
                }
                break;
            }
            case ST_STATS:       // THE LEDGER: B, X, A, START or any tap leaves
                if (down & (KEY_B | KEY_X | KEY_A | KEY_START | KEY_TOUCH)) { G.state = ST_TITLE; musicSfx(SFX_MENU, 0); }
                break;
            case ST_OPTIONS: {
                // a touch gives row * 2 + (the right half): the left half steps a value back, the right half forwards
                int hit = (down & KEY_TOUCH) ? gfxOptionRowAt(t.px, t.py) : -1;
                if (hit == OPT_ROWS * 2 || (down & KEY_B)) { settingsSave(); G.state = ST_TITLE; musicSfx(SFX_MENU, 0); break; }
                if (hit >= 0) { int dir = (hit & 1) ? 1 : -1; G.optRow = hit >> 1; cycleOption(G.optRow, dir); gfxOptionNudge(dir); }
                if (down & KEY_UP)    { G.optRow = (G.optRow + OPT_ROWS - 1) % OPT_ROWS; musicSfx(SFX_MENU, 0); }
                if (down & KEY_DOWN)  { G.optRow = (G.optRow + 1) % OPT_ROWS; musicSfx(SFX_MENU, 0); }
                if ((down & KEY_A) && G.optRow == 8) { G.langPick = selectedLanguage(); G.langFrom = ST_OPTIONS; G.state = ST_LANGPICK; break; }   // A on LANGUAGE opens the chooser
                if (down & (KEY_RIGHT | KEY_A)) { cycleOption(G.optRow, 1); gfxOptionNudge(1); }
                if (down & KEY_LEFT)  { cycleOption(G.optRow, -1); gfxOptionNudge(-1); }
                break;
            }

#ifdef WP_CYR_PREVIEW
            case ST_SCRIPT_PREVIEW: {
                // Non-stylus actions must cancel any pending peel before
                // changing the board, language, help card or current word.
                const bool scriptKeyAction =
                    (down & (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_R |
                             KEY_SELECT | KEY_START)) != 0;
#ifdef WP_CYR_MAIN
                // Only a second fresh tap on the same recovery button
                // may confirm. Any other input cancels without a turn.
                if ((down & ~KEY_TOUCH) ||
                    ((down & KEY_TOUCH) && gfxScriptPlayAction(t.px,t.py)!=3))
                    scriptPreviewTouchRescue=0;
#endif
                if (scriptKeyAction || (down & KEY_TOUCH)) {
                    scriptPreviewCheckpointStatus = SCRIPT_CHECKPOINT_NONE;
                    scriptPreviewTrainingNotice = 0;
                }
                if (scriptKeyAction) {
#ifdef WP_CYR_MAIN
                    scriptPreviewTouchPeek=0;
#endif
                    scriptDropPeekStroke();
                    // A submitted word or Y clearing it while the stylus
                    // remains down must not start a second phantom chain.
                    if (held & KEY_TOUCH) scriptWordStrokeSuppressed = true;
                }
                // L+Y opens localized rules without losing a selected chain.
                // B closes the rules instead of unexpectedly quitting to title.
                if ((down & KEY_Y) && (held & KEY_L)) {
#ifdef WP_CYR_MAIN
                    // Same eight-page native-language guide as the title.
                    // Preserve the live dictionary, board, score and chain.
                    openGuide(ST_SCRIPT_PREVIEW);
#else
                    scriptPreviewHelp ^= 1;
#endif
                    break;
                }
                if (scriptPreviewHelp) {
                    if (down & (KEY_A | KEY_B | KEY_Y | KEY_TOUCH)) {
                        scriptPreviewHelp = 0;
                        break; // dismissal must not also submit or touch a tile
                    }
                    if (!(down & KEY_START)) break;
                }
#ifdef WP_CYR_MAIN
                // Read the same full guide with a stylus, in either mode.
                // Do not lose the chain, spend a turn or arm a peel.
                if ((down & KEY_TOUCH) && !scriptKeyAction &&
                    gfxScriptPlayAction(t.px,t.py)==5) {
                    scriptDropPeekStroke();
                    scriptWordStrokeSuppressed=true;
                    scriptPreviewTouchPeek=0;
                    openGuide(ST_SCRIPT_PREVIEW);
                    break;
                }
#endif
                // Visible practice button and controller shortcut. A fresh
                // contact never leaks into the newly generated lesson.
                if (!scriptPreviewHelp &&
                    (((down & KEY_X) && (held & KEY_L)) ||
                     ((down & KEY_TOUCH) && gfxScriptTrainingHit(t.px, t.py)))) {
                    scriptDropPeekStroke();
                    scriptWordStrokeSuppressed = true;
                    (void)scriptPreviewToggleTraining(seedCounter);
                    break;
                }
                if (scriptPreviewTraining && (down & KEY_TOUCH) && !scriptKeyAction) {
#ifdef WP_CYR_MAIN
                    int action=gfxScriptPlayAction(t.px,t.py);
#else
                    int action=gfxScriptPracticeAction(t.px,t.py);
#endif
                    if (action) {
                        int step=scriptPreviewTrainingStage();
                        scriptDropPeekStroke();
                        scriptWordStrokeSuppressed=true;
#ifdef WP_CYR_MAIN
                        scriptPreviewCursorHide();
                        if (action==4) {
                            if (step>=2 && step<=4) {
                                scriptPreviewTouchPeek=!scriptPreviewTouchPeek;
                                scriptBoardClearChain(&scriptPreviewBoard);
                            }
                            break;
                        }
                        scriptPreviewTouchPeek=0;
#endif
                        if (action==1) {
                            if (step==5) (void)scriptPreviewAdvance(seedCounter);
                            else if (scriptPreviewBoard.chainLen) (void)scriptPreviewSubmit();
                        } else if (action==2) {
                            if (step==5) (void)scriptPreviewNewPass(seedCounter);
                            else scriptBoardClearChain(&scriptPreviewBoard);
                        } else if (step==1 || step==4) (void)scriptPreviewHint();
                        break;
                    }
                }
#ifdef WP_CYR_MAIN
                if(!scriptPreviewTraining && (down & KEY_TOUCH) && !scriptKeyAction) {
                    int action=gfxScriptPlayAction(t.px,t.py);
                    if(action) {
                        scriptDropPeekStroke();
                        scriptWordStrokeSuppressed=true;
                        scriptPreviewCursorHide();
                        if(action==1) {
                            scriptPreviewTouchPeek=0;
                            if(scriptPreviewRules.status!=SCRIPT_RUNNING) {
                                if(scriptPreviewDaily) { leaveScriptPreview(); break; }
                                if(scriptPreviewRules.status==SCRIPT_PASSED)
                                    (void)scriptPreviewAdvance(seedCounter);
                                else (void)scriptPreviewNewPass(seedCounter);
                            } else if(scriptPreviewBoard.chainLen)
                                (void)scriptPreviewSubmit();
                        } else if(scriptPreviewRules.status==SCRIPT_RUNNING) {
                            if(action==2) {
                                scriptPreviewTouchPeek=0;
                                scriptBoardClearChain(&scriptPreviewBoard);
                            } else if(action==3) {
                                scriptPreviewTouchPeek=0;
                                if (scriptPreviewCanTouchRescue()) {
                                    if (scriptPreviewTouchRescue) {
                                        scriptPreviewTouchRescue=0;
                                        (void)scriptPreviewRescue();
                                    } else {
                                        scriptPreviewTouchRescue=1;
                                        scriptPreviewRescueError=0;
                                    }
                                } else {
                                    scriptPreviewTouchRescue=0;
                                    (void)scriptPreviewHint();
                                }
                            } else {
                                scriptPreviewTouchPeek=!scriptPreviewTouchPeek;
                                scriptBoardClearChain(&scriptPreviewBoard);
                            }
                        }
                        break;
                    }
                }
#endif
                // Deliberate preview-only shelf checkpoint commands. The
                // retail settings path supplies the FAT device/directory,
                // never the actual retail filename to write.
                if (!scriptPreviewHelp && (held & KEY_L) &&
                    (down & (KEY_START | KEY_B))) {
                    (void)scriptPreviewCheckpoint((down & KEY_START) != 0,
                        settingsPersistent() ? settingsCfgPath() : NULL);
                    break;
                }
                // B erases one controller-selected letter first. With no
                // active chain it preserves the existing exit shortcut.
                if (down & KEY_B) {
                    if (scriptPreviewCursorBacktrack()) break;
                    leaveScriptPreview();
                    break;
                }
                if (down & KEY_START) {
                    leaveScriptPreview();
                    break;
                }
                if (down & KEY_X) {
                    int next = scriptPreviewLanguage ^ 1;
                    bool wasDaily = scriptPreviewDaily != 0;
#ifdef WP_CYR_MAIN
                    bool wasTraining=scriptPreviewTraining!=0;
                    // Loading real dictionaries and committing the preference
                    // can take many scans. Show a clear transition and resample
                    // the released key before accepting the next action.
                    musicHush();
                    gfxLoading(next ? "УКРАЇНСЬКА" : "РУССКИЙ");
#endif
                    int date = scriptPreviewDailyDate;
                    if (!scriptPreviewOpen(next, seedCounter)) {
                        leaveScriptPreview();
                        setMsg("RU/UK PREVIEW FILES MISSING", 110);
                    } else if (wasDaily) {
                        // Keep deterministic practice in the newly selected
                        // language, but never carry score/ledger across it.
                        (void)scriptPreviewToggleDaily(date, seedCounter);
                    }
#ifdef WP_CYR_MAIN
                    if (G.state==ST_SCRIPT_PREVIEW) {
                        if (wasTraining) (void)scriptPreviewToggleTraining(seedCounter);
                        S.language=(u8)(LANG_COUNT+next);
                        settingsSave();
                    }
                    scanKeys(); // reconcile keypad state after synchronous I/O
#endif
                    break;
                }
                if (down & KEY_SELECT) {
                    if (held & KEY_L) {
                        // Deliberate two-key action, leaving normal SELECT
                        // re-deal and stylus-peel control unmodified.
                        (void)scriptPreviewToggleDaily(settingsToday(), seedCounter);
                    } else (void)scriptPreviewNewPass(seedCounter);
                    break;
                }
                if ((down & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) &&
                    !(held & KEY_TOUCH)) {
                    int dc = !!(down & KEY_RIGHT) - !!(down & KEY_LEFT);
                    int dr = !!(down & KEY_DOWN) - !!(down & KEY_UP);
                    scriptPreviewCursorMove(dc, dr);
                }
                if (down & KEY_Y) scriptBoardClearChain(&scriptPreviewBoard);
                if (down & KEY_R) {
                    if (held & KEY_L) (void)scriptPreviewRescue();
                    else (void)scriptPreviewHint();
                }
                if (down & KEY_A) {
                    if (scriptPreviewRules.status == SCRIPT_PASSED) {
#ifdef WP_CYR_MAIN
                        if (scriptPreviewDaily) { leaveScriptPreview(); break; }
#endif
                        (void)scriptPreviewAdvance(seedCounter);
                    }
                    else if (scriptPreviewRules.status == SCRIPT_FAILED) {
#ifdef WP_CYR_MAIN
                        if(scriptPreviewDaily) { leaveScriptPreview(); break; }
#endif
                        (void)scriptPreviewNewPass(seedCounter);
                    }
                    else if (scriptPreviewCursorActive) {
                        if (held & KEY_L) (void)scriptPreviewCursorPeel();
                        else (void)scriptPreviewCursorSelect();
                    } else if (!(held & KEY_L))
                        (void)scriptPreviewSubmit();
                }
                if (held & KEY_TOUCH) {
                    int col, row;
                    if (down & KEY_TOUCH) {
                        // A real stylus stroke takes focus away from D-pad
                        // selection without modifying the game board.
                        scriptPreviewCursorHide();
                        scriptWordStrokeActive = false;
                        // A physical touch that arrives together with a
                        // non-touch command cannot chain letters twice.
                        scriptWordStrokeSuppressed = scriptKeyAction;
                        // L at the beginning of the stroke determines the
                        // gesture: it must never turn into letter chaining
                        // after a cancelled peek or a released shoulder.
                        scriptPeekStroke = scriptPeekMode(held);
                        scriptPeelArmed = false;
                        if (scriptPeekStroke &&
                            gfxCellAt(t.px, t.py, &col, &row)) {
#ifdef WP_CYR_MAIN
                            if(scriptPreviewBoard.state[col][row]==SCRIPT_HOLE) {
                                (void)scriptPreviewFocusClue(col,row);
                            } else
#endif
                            {
                                scriptPeelArmed = true;
                                scriptPeelCol = col;
                                scriptPeelRow = row;
                            }
                        } else if (!scriptPeekStroke &&
                                   !scriptWordStrokeSuppressed &&
                                   gfxCellAt(t.px, t.py, &col, &row)) {
                            // Inspect a previously earned number without
                            // selecting or submitting letters. Center taps
                            // on a word tail still retain normal submission.
                            if (gfxScriptClueHit(t.px, t.py, col, row) &&
                                scriptPreviewFocusClue(col, row)) {
                                scriptWordStrokeSuppressed = true;
                            } else if (scriptPreviewTrySubmitTail(col, row)) {
                                // Only fresh contact on a valid word tail
                                // submits. Never retrace the cleared word.
                                scriptWordStrokeSuppressed = true;
                            }
                        }
                    }
                    if (scriptPeekStroke) {
                        // Moving away (even to another gem) or releasing L
                        // disarms permanently until a fresh stylus stroke.
                        if (scriptPeelArmed &&
                            (!scriptPeekMode(held) ||
                             !gfxCellAt(t.px, t.py, &col, &row) ||
                             col != scriptPeelCol || row != scriptPeelRow))
                            scriptPeelArmed = false;
                    } else if (scriptPeekMode(held)) {
                        // Grabbing peek partway through a word stroke
                        // suppresses the REST of that stroke. Releasing L
                        // must not start an accidental second word gesture.
                        scriptWordStrokeActive = false;
                        scriptWordStrokeSuppressed = true;
                    } else if (!scriptWordStrokeSuppressed) {
                        int valid = gfxCellAt(t.px, t.py, &col, &row);
                        // Up to 32 bounded 4px samples bridge real adjacent
                        // tiles crossed between video frames. Both endpoints
                        // must be inside the public board: returning from a
                        // panel button must never trace a phantom word.
                        if (valid && scriptWordStrokeActive &&
                            scriptPreviewBoard.chainLen) {
                            int fromC, fromR;
                            if (gfxCellAt(scriptWordLastTx, scriptWordLastTy,
                                          &fromC, &fromR)) {
                                int dx = t.px - scriptWordLastTx;
                                int dy = t.py - scriptWordLastTy;
                                int adx = dx < 0 ? -dx : dx;
                                int ady = dy < 0 ? -dy : dy;
                                int span = adx > ady ? adx : ady;
                                if (span > 10) {
                                    int steps = span / 4;
                                    if (steps > 32) steps = 32;
                                    for (int i = 1; i < steps; i++) {
                                        int sx = scriptWordLastTx + dx * i / steps;
                                        int sy = scriptWordLastTy + dy * i / steps;
                                        int cc, rr;
                                        if (gfxCellAt(sx, sy, &cc, &rr))
                                            (void)scriptPreviewChain(cc, rr);
                                    }
                                }
                            }
                        }
                        if (valid) (void)scriptPreviewChain(col, row);
                        scriptWordStrokeActive = true;
                        scriptWordLastTx = t.px;
                        scriptWordLastTy = t.py;
                    }
                } else if (keysUp() & KEY_TOUCH) {
                    // A real peel is a single irreversible turn; canceling a
                    // drag costs zero turns, heat or clues, like retail.
                    if (scriptPeekStroke && scriptPeelArmed && scriptPeekMode(held)) {
#ifdef WP_CYR_MAIN
                        int result=scriptPreviewPeel(scriptPeelCol,scriptPeelRow);
                        if(result>=0 || result==-2) scriptPreviewTouchPeek=0;
#else
                        (void)scriptPreviewPeel(scriptPeelCol,scriptPeelRow);
#endif
                    }
                    scriptDropPeekStroke();
                }
                break;
            }
#endif
#ifdef WP_CJK_MAIN
            case ST_CJK_PLAY:
#ifdef WP_NATIVE_HUNT
            case ST_NATIVE_HUNT:
#endif
                if(!cjkInput(down,held,keysUp(),&t)){
                    cjkLeave();G.state=ST_TITLE;musicMenu();
                }else{
                    CjAudioCue cue=cjkTakeAudio();
                    if(cue.kind==CJ_AUDIO_TAP)musicSfx(SFX_TAP,(int)cue.len);
                    else if(cue.kind==CJ_AUDIO_UNTAP)musicSfx(SFX_UNTAP,(int)cue.len);
                    else if(cue.kind==CJ_AUDIO_INVALID)musicSfx(SFX_INVALID,0);
                    else if(cue.kind==CJ_AUDIO_WORD)musicWord((int)cue.len,(int)(cue.points>1000000u?1000000u:cue.points),cue.burn);
                }
                break;
#endif
            case ST_PLAY:
                handlePlay(down, held, &t);
                updateCue(held);
                break;
            case ST_PASSED:
                G.stateTimer++;
                if (G.stateTimer == 1) { cardTapQueued=false; trainingCardQueued=0; }
                if (G.training) {
                    // Only the two displayed buttons accept touch input.
                    // Remember the intended choice during the card animation.
                    int action=(down & KEY_B) ? 2 :
                        (down & (KEY_A | KEY_START)) ? 1 :
                        (down & KEY_TOUCH) ? gfxTrainingResultHit(&G,t.px,t.py) : 0;
                    if (G.stateTimer > CARD_QUEUE_FROM && G.stateTimer <= CARD_GATE_PASSED && action)
                        trainingCardQueued=action;
                    if (G.stateTimer > CARD_GATE_PASSED) {
                        if (!action) action=trainingCardQueued;
                        if (action) {
                            trainingCardQueued=0;
                            // Remember successful onboarding, not practice scores.
                            // Abandoning or restarting a lesson never sets this.
                            if (!S.tutorDone) { S.tutorDone=1; settingsSave(); }
                            if (action==2) quitToTitle();
                            else { srand(seedCounter); newGame(MODE_CLASSIC); }
                        }
                    }
                    break;
                }
                // a tap once the card is up but before it takes input is kept and applied the moment it does (never dropped)
                if (G.stateTimer > CARD_QUEUE_FROM && G.stateTimer <= CARD_GATE_PASSED && (down & (KEY_TOUCH | KEY_START | KEY_A))) cardTapQueued = true;
                if (G.stateTimer > CARD_GATE_PASSED && ((down & (KEY_TOUCH | KEY_START | KEY_A)) || cardTapQueued)) {
                    cardTapQueued = false;
                    settingsSave();
                    if (G.mode == MODE_DAILY) { quitToTitle(); break; }
                    G.shelf++;
                    startShelf();
                    G.state = ST_PLAY;
                }
                break;
            case ST_FAIL:
                G.stateTimer++;
                if (G.stateTimer == 1) cardTapQueued = false;
                if (G.stateTimer > CARD_QUEUE_FROM && G.stateTimer <= CARD_GATE_FAIL && (down & (KEY_TOUCH | KEY_START | KEY_A))) cardTapQueued = true;
                if (G.stateTimer > CARD_GATE_FAIL && ((down & (KEY_TOUCH | KEY_START | KEY_A)) || cardTapQueued)) {
                    cardTapQueued = false;
                    settingsSave();
                    if (G.mode == MODE_DAILY || G.lives <= 0) { quitToTitle(); break; }   // no bookmark left: the run is over
                    G.score = G.shelfStartScore;
                    startShelf();
                    G.state = ST_PLAY;
                }
                break;
            case ST_PAUSE: {
                int ids[PAUSE_ROWS_MAX], n = pauseRows(&G, ids);
                if (G.pauseArm > 0) G.pauseArm--;
                if (down & (KEY_START | KEY_B)) { G.state = ST_PLAY; musicSfx(SFX_MENU, 0); break; }
                if (G.pauseRow >= n) G.pauseRow = n - 1;
                bool activate = (down & KEY_A) != 0;
                if (down & KEY_UP)   { G.pauseRow = (G.pauseRow + n - 1) % n; G.pauseArm = 0; musicSfx(SFX_MENU, 0); }
                if (down & KEY_DOWN) { G.pauseRow = (G.pauseRow + 1) % n; G.pauseArm = 0; musicSfx(SFX_MENU, 0); }
                int tapRow = (down & KEY_TOUCH) ? gfxPauseRowAt(t.px, t.py, n) : -1;
                if (tapRow >= 0) {      // a tap on the highlighted row activates it; on another row it only highlights it
                    if (tapRow == G.pauseRow) activate = true;
                    else { G.pauseRow = tapRow; G.pauseArm = 0; musicSfx(SFX_MENU, 0); }
                }
                if (activate) { musicSfx(SFX_MENU, 0); pauseActivate(ids[G.pauseRow]); }
                break;
            }
        }
        if (G.state != ST_PLAY) { G.cue = CUE_NONE; G.cueAge = 0; }
        if (G.msgTimer > 0 && --G.msgTimer == 0) {
            G.msg[0] = 0;
            if (pendingN) { setMsg(pendingMsg[0], pendingFrames[0]); pendingN--; memcpy(pendingMsg[0], pendingMsg[1], MSG_LEN); pendingFrames[0] = pendingFrames[1]; }
            else if (G.state == ST_PLAY || G.state == ST_PAUSE) tutorAfterMsg();     // the guide's next prompt, or its end
        }
        boardAnimate(&G);
        musicTick(&G);
        debugSync(&G);
        gfxFrame(&G);
    }
    return 0;
}

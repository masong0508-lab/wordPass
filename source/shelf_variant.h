#ifndef WORDPASS_SHELF_VARIANT_H
#define WORDPASS_SHELF_VARIANT_H
#include <stdbool.h>
#include <stdint.h>
enum { VS_SMALL,VS_STANDARD,VS_LARGE,VS_SIZE_COUNT };
enum { VS_CELLS=100,VS_WORD_MAX=64,VS_SPELL_BUF=2*VS_CELLS+1,VS_UNLOCK_GOALS=3, VS_HINT_MAX=3, VS_SIDE_LIMIT=8, VS_STREAK_MAX=5, VS_SWEEP_BONUS=400 };
enum { VS_SIDE_OK,VS_SIDE_REPEAT,VS_SIDE_FULL };
enum { VS_REJECTED,VS_SCORED,VS_TARGET };
typedef struct {
    uint8_t weight[26],value[26];
    bool qu;
} VsRules;
typedef struct {
    unsigned x,y,dx,dy,w,h,odd;
} VsLayout;
typedef struct {
    uint8_t tile[VS_CELLS],chain[VS_CELLS],solution[VS_CELLS];
    char target[VS_WORD_MAX+1],last[VS_WORD_MAX+1];
    VsRules rules;
    uint32_t rng,score,points;
    unsigned size,cols,rows,cells,len,targetTiles,goals,epoch;
    bool waiting,matched,rejected;
    // Transient input only, never part of career or settings files.
    int16_t touchX,touchY;
    uint8_t cursor;
    bool dragActive,cursorActive;
    uint8_t hintUses,hintCell;
    bool hintShown;
    // Exact side-word history, scoped to the current target. Never persisted.
    uint8_t sideCount,sideBlocked,streak;
    bool logOpen; // transient overlay; never persisted
    uint8_t sideLengths[VS_SIDE_LIMIT],sideWords[VS_SIDE_LIMIT][VS_WORD_MAX];
} VsGame;
typedef bool (*VsAccept)(const char *word,unsigned len,void *context);
extern VsGame variantShelf;
extern bool variantLargeAvailable,variantLargeSaved;
unsigned vsCapacity(unsigned size);
VsLayout vsLayout(unsigned size);
const char *vsName(unsigned size);
bool vsGridBegin(VsGame *s,unsigned size,uint32_t seed);
uint32_t vsRandom(VsGame *s);
// Plant an adjacent, non-revisiting route of n cells, resetting selection.
bool vsPlant(VsGame *s,unsigned n);
bool vsBegin(VsGame *s,unsigned size,uint32_t seed,const VsRules *rules);
unsigned vsFit(const VsGame *s,const char *word);
bool vsDeal(VsGame *s,const char *target);
// Temporary reservation mask belongs to one deal. The target is always protected.
enum { VS_BONUS_MAX=5 };
bool vsBonusMask(const VsGame *s,uint8_t reserved[VS_CELLS]);
unsigned vsBonusFree(const VsGame *s,const uint8_t reserved[VS_CELLS]);
bool vsBonusRoute(VsGame *s,uint8_t reserved[VS_CELLS],unsigned n,uint8_t route[VS_BONUS_MAX]);
bool vsPlantBonus(VsGame *s,uint8_t reserved[VS_CELLS],const char *word);
bool vsSideSeen(const VsGame *s,const void *word,unsigned bytes);
void vsToggleLog(VsGame *s);
unsigned vsReadSide(const VsGame *s,unsigned index,void *out,unsigned capacity);
bool vsAdjacent(const VsGame *s,unsigned a,unsigned b);
int vsHit(const VsGame *s,int x,int y);
int vsBoardOffset(bool left);
int vsPanelX(bool left);
int vsHitHand(const VsGame *s,int x,int y,bool left);
// Shared touch/physical-button input for all 21 language paths.
void vsInputCancel(VsGame *s);
bool vsTouch(VsGame *s,bool down,bool held,int x,int y,bool left);
// Internal held-stroke path: caller has checked the gesture is active.
void vsTraceMotion(VsGame *s,int x,int y,bool left);
#ifdef VS_TRACE_QA
extern unsigned vsTraceProbes;
#endif
bool vsCursorMove(VsGame *s,int dc,int dr);
bool vsCursorSelect(VsGame *s);
void vsMarks(const VsGame *s,uint8_t out[VS_CELLS]);
// Explicit help reveals the next planted route tile; it never selects it.
bool vsHint(VsGame *s);
// Reuse a spelling-valid alternate prefix if it can safely join the planted suffix.
bool vsHintPrefix(VsGame *s,unsigned spelledPrefix);
unsigned vsTargetBonus(const VsGame *s,unsigned letters);
// A byte key is ASCII spelling or a native uint16_t path (up to 40 bytes).
bool vsClaimSide(VsGame *s,const void *word,unsigned bytes);
void vsFinishScore(VsGame *s,unsigned base,unsigned letters,bool matched);
// Dismiss a side-word result without changing the board, RNG or target.
bool vsResumeSide(VsGame *s);
unsigned vsGoalLimit(const VsGame *s,bool native);
// Fourth round eases the target length, without restricting side words.
unsigned vsRoundLimit(const VsGame *s,bool native);
int vsOrder(const VsGame *s,unsigned cell);
bool vsAdd(VsGame *s,unsigned cell);
bool vsBack(VsGame *s);
void vsClear(VsGame *s);
unsigned vsSpell(const VsGame *s,char out[VS_SPELL_BUF]);
// Number of selected tiles spelling the target prefix (not route identity).
unsigned vsTargetPrefix(const VsGame *s);
int vsSubmit(VsGame *s,VsAccept accept,void *context);
bool vsUnlockRead(const char *cfg);
bool vsUnlockWrite(const char *cfg);
#endif

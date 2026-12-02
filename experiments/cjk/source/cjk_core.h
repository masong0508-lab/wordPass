#ifndef WORDPASS_CJK_CORE_H
#define WORDPASS_CJK_CORE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define CJ_COLS 6
#define CJ_ROWS 6
#define CJ_CELLS (CJ_COLS*CJ_ROWS)
#define CJ_MAX 6 /* published word/password and CJK1/2 record width */
#ifdef WP_NATIVE_LONG_WORDS
#define CJ_CHAIN_MAX 20
#else
#define CJ_CHAIN_MAX CJ_MAX
#endif
enum { CJ_FIRE_OFF=-1,CJ_FIRE_RELAXED=0,CJ_FIRE_NORMAL=1,CJ_FIRE_FAST=2 };
enum { CJ_LOSS_NONE=0,CJ_LOSS_FIRE=1 };
typedef struct {
    uint16_t text[CJ_MAX];
    uint8_t len;
    const char *reading, *meaning;
} CjWord;
typedef struct {
    const CjWord *words;
    uint16_t count;
    const uint16_t *order;
    uint16_t orderCount;
} CjLexicon;
typedef struct {
    const CjLexicon *lex;
    uint16_t tile[CJ_CELLS];
    uint16_t pass[CJ_MAX];
    uint8_t back[CJ_CELLS], opened[CJ_CELLS], surveyed[CJ_CELLS];
    uint8_t chain[CJ_CHAIN_MAX], len, passLen, foundMask;
    int8_t focus;
    uint16_t lastWord;
    uint32_t rng, score, turns;
    uint32_t dealSeed, bankedScore;
    uint16_t shelf;
    int8_t fireMode;
    uint8_t heat, heatLimit, burnEvery, burnTick, loss;
    uint8_t flame[CJ_CELLS];
    uint32_t words; // accepted words only; recovery and peels are separate
} CjGame;
bool cjAdjacent(int a,int b);
bool cjStart(CjGame *g,const CjLexicon *lex,uint32_t seed);
bool cjStartMode(CjGame *g,const CjLexicon *lex,uint32_t seed,int mode,unsigned shelf,uint32_t score);
bool cjNextShelf(CjGame *g);
bool cjRetryShelf(CjGame *g);
int cjWordHeat(int len);
int cjHeatCost(const CjGame *g,int base);
bool cjPeelBlocked(const CjGame *g,int cell);
bool cjEnded(const CjGame *g);
int cjLookup(const CjLexicon *lex,const uint16_t *text,int len);
#ifdef CJ_LOOKUP_TEST
extern unsigned cjLookupComparisons;
#endif
int cjSelected(const CjGame *g);
// An optional supplemental lookup sees only a validated playable tile path.
// IDs remain the original base indices, followed by 32-bit supplemental
// ordinals. The old uint16_t lastWord field stays untouched in base play;
// supplemental accepted IDs are returned to the caller, not truncated there.
typedef int (*CjExtraLookup)(void *context,const uint16_t *tiles,unsigned len);
int cjSelectedWith(const CjGame *g,CjExtraLookup extra,void *context);
int cjSubmitWith(CjGame *g,CjExtraLookup extra,void *context);
bool cjAdd(CjGame *g,int cell);
// A supplemental frontend may opt into longer chains; base modes stay at six.
bool cjAddWithLimit(CjGame *g,int cell,unsigned limit);
bool cjSubmit(CjGame *g);
int cjClue(const CjGame *g,int cell);
// Read only an already-public clue; do not count uncovered diamonds twice.
bool cjEvidence(const CjGame *g,int cell,int *remaining,int *covered);
// Locate another visible, actionable clue for free; -1 if none exists.
int cjNextUsefulClue(const CjGame *g,int after);
int cjPeel(CjGame *g,int cell);
bool cjHint(CjGame *g);
// Fire-free contextual tutorial step (1..4); 0 for ordinary/ended play.
int cjTrainingStep(const CjGame *g);
// Preserve the original Daily vocabulary for dates already released.
unsigned cjDailyVocabulary(unsigned count,int date);
unsigned cjDailyVocabularyForLocale(unsigned locale,unsigned count,int date);
#ifdef CJ_HINT_TEST
extern unsigned cjHintVisits;
#endif
// Paid rescue only when no bounded hint exists; leaves password evidence intact.
bool cjRecover(CjGame *g);
bool cjComplete(const CjGame *g);
#endif

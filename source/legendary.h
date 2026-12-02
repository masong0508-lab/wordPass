#ifndef WORDPASS_LEGENDARY_H
#define WORDPASS_LEGENDARY_H
#include <stdbool.h>
#include <stdint.h>
enum { LEG_COLS=7, LEG_ROWS=8, LEG_CELLS=56, LEG_COUNT=4 };
typedef struct {
    char tile[LEG_CELLS], target[LEG_CELLS+1];
    uint8_t chain[LEG_CELLS], solution[LEG_CELLS];
    unsigned count, length, challenge, epoch;
    bool won, rejected;
} LegendShelf;
extern LegendShelf legendShelf;
extern unsigned legendAwards,legendSavedAwards;
const char *legendName(unsigned challenge);
const char *legendText(unsigned challenge);
void legendStart(LegendShelf *s,unsigned challenge,uint32_t seed);
bool legendAdd(LegendShelf *s,unsigned cell);
bool legendBack(LegendShelf *s);
void legendClear(LegendShelf *s);
bool legendSubmit(LegendShelf *s);
bool legendAdjacent(unsigned a,unsigned b);
int legendOrder(const LegendShelf *s,unsigned cell);
unsigned legendReadAwards(const char *cfgPath);
bool legendWriteAward(const char *cfgPath,unsigned challenge);
#endif

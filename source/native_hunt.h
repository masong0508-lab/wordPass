#ifndef WORDPASS_NATIVE_HUNT_H
#define WORDPASS_NATIVE_HUNT_H
#include "shelf_variant.h"
enum { NH_MAX=20 };
typedef struct {
    VsGame grid; // Shared geometry, chain and scores. Latin tile buffers unused.
    uint16_t tiles[VS_CELLS], target[NH_MAX], last[NH_MAX];
    unsigned lastLen;
    int lastId;
} NhGame;
typedef uint16_t (*NhDraw)(uint32_t seed,void *context);
typedef int (*NhLookup)(const uint16_t *word,unsigned len,void *context);
bool nhBegin(NhGame *g,unsigned size,uint32_t seed);
bool nhDeal(NhGame *g,const uint16_t *target,unsigned len,NhDraw draw,void *context);
bool nhPlantBonus(NhGame *g,uint8_t reserved[VS_CELLS],const uint16_t *word,unsigned n);
unsigned nhSpell(const NhGame *g,uint16_t out[VS_CELLS]);
unsigned nhTargetPrefix(const NhGame *g);
bool nhHint(NhGame *g);
int nhSubmit(NhGame *g,NhLookup lookup,void *context);
#endif

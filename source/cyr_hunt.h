#ifndef WORDPASS_CYR_HUNT_H
#define WORDPASS_CYR_HUNT_H
#include "native_hunt.h"
#include "dict_v4.h"
#include "tiles_v2.h"
typedef struct {
    NhGame game;
    const V4Dict *dict;
    const V4Tiles *tiles;
    uint32_t targetMask,lastMask;
    uint32_t sideMasks[VS_SIDE_LIMIT]; // transient orthography for the accepted word log
} CyrHunt;
extern CyrHunt cyrHunt;
bool chBegin(CyrHunt *h,unsigned size,uint32_t seed,const V4Dict *dict,const V4Tiles *tiles);
bool chNext(CyrHunt *h);
bool chRedeal(CyrHunt *h);
int chSubmit(CyrHunt *h);
#endif

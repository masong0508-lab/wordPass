#ifndef WORDPASS_SHELF_HUD_H
#define WORDPASS_SHELF_HUD_H
#include "shelf_variant.h"
// Each signature describes one physical 48-row region, including
// content that crosses its edges. The log replaces the whole display.
enum { VS_HUD_LATIN,VS_HUD_CYR,VS_HUD_NATIVE };
typedef struct {
    unsigned flavor,locale,prefix;
    uint32_t palette,target,record,footer,definition;
} VsHudInfo;
static inline uint32_t vsHudMix(uint32_t h,uint32_t value){
    return (h^value)*16777619u;
}
static inline uint32_t vsHudBytes(const void *data,unsigned bytes){
    const unsigned char *p=data;
    uint32_t h=2166136261u;
    for(unsigned i=0;i<bytes;i++)h=vsHudMix(h,p[i]);
    return h;
}
// One implementation is shared by the two renderer translation units.
void vsHudSignatures(const VsGame *v,const VsHudInfo *i,uint32_t out[4]);
#endif

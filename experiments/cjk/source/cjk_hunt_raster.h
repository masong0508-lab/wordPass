#ifndef WORDPASS_CJK_HUNT_RASTER_H
#define WORDPASS_CJK_HUNT_RASTER_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
enum { CJ_HUNT_RASTER_CELLS=100 };
/* Exact nearest-neighbor sampling of a 16x16 bitmap. No ARM9
 * variable division inside the smaller glyph's pixel loop. */
static inline const uint8_t *cjHuntMap(unsigned side){
    static const uint8_t map12[]={0,1,2,4,5,6,8,9,10,12,13,14};
    static const uint8_t map10[]={0,1,3,4,6,8,9,11,12,14};
    return side==12?map12:side==10?map10:0;
}
typedef struct {
    uint16_t tile[CJ_HUNT_RASTER_CELLS],panel;
    uint8_t style[CJ_HUNT_RASTER_CELLS],size;
    bool valid,left;
} CjHuntRaster;
static inline bool cjHuntRasterBegin(CjHuntRaster *cache,unsigned size,bool left,bool force){
    bool full=force||!cache->valid||cache->size!=size||cache->left!=left;
    cache->valid=true;cache->size=(uint8_t)size;cache->left=left;
    return full;
}
static inline bool cjHuntRasterCell(CjHuntRaster *cache,unsigned cell,uint16_t tile,uint8_t style,bool full){
    if(!cache)return true;
    if(cell>=CJ_HUNT_RASTER_CELLS)return false;
    bool changed=full||cache->tile[cell]!=tile||cache->style[cell]!=style;
    cache->tile[cell]=tile;cache->style[cell]=style;
    return changed;
}
static inline bool cjHuntRasterPanel(CjHuntRaster *cache,unsigned signature,bool full){
    if(!cache)return true;
    bool changed=full||cache->panel!=(uint16_t)signature;
    cache->panel=(uint16_t)signature;
    return changed;
}
#endif

#ifndef WORDPASS_SHELF_RASTER_H
#define WORDPASS_SHELF_RASTER_H
#include <stdbool.h>
#include <stdint.h>
enum { VS_RASTER_CELLS=100 };
/* One cache for each physical lower LCD bank, shared by all Hunt modes.
 * Compare actual codepoints and style, not a probabilistic hash. */
typedef struct VsRaster {
    uint16_t tile[VS_RASTER_CELLS],panel;
    uint8_t style[VS_RASTER_CELLS],size;
    bool valid,left;
    uint8_t language;
    uint16_t accent,light,dark;
} VsRaster;
static inline bool vsRasterBegin(VsRaster *cache,unsigned size,bool left,bool force){
    bool full=force||!cache->valid||cache->size!=size||cache->left!=left;
    cache->valid=true;cache->size=(uint8_t)size;cache->left=left;
    return full;
}
static inline bool vsRasterTheme(VsRaster *cache,unsigned language,uint16_t accent,uint16_t light,uint16_t dark){
    bool changed=cache->language!=language||cache->accent!=accent||cache->light!=light||cache->dark!=dark;
    cache->language=(uint8_t)language;cache->accent=accent;cache->light=light;cache->dark=dark;
    return changed;
}
static inline bool vsRasterCell(VsRaster *cache,unsigned cell,uint16_t tile,uint8_t style,bool full){
    if(!cache)return true;
    if(cell>=VS_RASTER_CELLS)return false;
    bool changed=full||cache->tile[cell]!=tile||cache->style[cell]!=style;
    cache->tile[cell]=tile;cache->style[cell]=style;
    return changed;
}
static inline bool vsRasterPanel(VsRaster *cache,unsigned signature,bool full){
    if(!cache)return true;
    bool changed=full||cache->panel!=(uint16_t)signature;
    cache->panel=(uint16_t)signature;
    return changed;
}
#endif

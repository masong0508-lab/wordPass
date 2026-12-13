#ifndef WORDPASS_CJK_HUNT_RASTER_H
#define WORDPASS_CJK_HUNT_RASTER_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "../../../source/shelf_raster.h"
/* Exact nearest-neighbor sampling of a 16x16 bitmap. No ARM9
 * variable division inside the smaller glyph's pixel loop. */
static inline const uint8_t *cjHuntMap(unsigned side){
    static const uint8_t map12[]={0,1,2,4,5,6,8,9,10,12,13,14};
    static const uint8_t map10[]={0,1,3,4,6,8,9,11,12,14};
    return side==12?map12:side==10?map10:0;
}
#endif

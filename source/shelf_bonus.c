#include "shelf_variant.h"
#include <string.h>

// Bonus placement is bounded work at deal time, so it can use compact Thumb
// code without changing the ARM touch, adjacency, or rendering loops.
static const uint8_t columns[]={5,7,10},rows[]={5,8,10};
bool vsBonusMask(const VsGame *s,uint8_t reserved[VS_CELLS]){
    if(!s||!reserved||s->size>=VS_SIZE_COUNT||s->cols!=columns[s->size]||
       s->rows!=rows[s->size]||s->cells!=vsCapacity(s->size)||!s->targetTiles||
       s->targetTiles>s->cells)return false;
    memset(reserved,0,VS_CELLS);
    for(unsigned i=0;i<s->targetTiles;i++){
        unsigned cell=s->solution[i];
        if(cell>=s->cells||reserved[cell]||(i&&!vsAdjacent(s,s->solution[i-1],cell)))return false;
        reserved[cell]=1;
    }
    return true;
}
// The free-cell mask is tiny (100 cells maximum). Avoid scanning
// every possible path on a nearly full shelf.
unsigned vsBonusFree(const VsGame *s,const uint8_t reserved[VS_CELLS]){
    if(!s||!reserved||s->cells>VS_CELLS)return 0;
    unsigned n=0;
    for(unsigned i=0;i<s->cells;i++)n+=!reserved[i];
    return n;
}
// Only used when the six straight directions cannot fit. A depth-five
// search with a shared 256-node budget finds small bent corridors without
// walking the whole board repeatedly. Mark only unused cells, restoring
// every tentative mark on failure. No further RNG calls are required.
static bool bonusBent(const VsGame *s,uint8_t reserved[VS_CELLS],
                      unsigned cell,unsigned depth,unsigned n,unsigned dir,
                      uint8_t route[VS_BONUS_MAX],unsigned *budget){
    if(!*budget||reserved[cell])return false;
    --*budget;
    route[depth]=(uint8_t)cell;reserved[cell]=1;
    if(depth+1==n)return true;
    int col=(int)(cell/s->rows),row=(int)(cell%s->rows);
    int shift=(col&1)?1:-1;
    const int dc[6]={0,1,1,0,-1,-1};
    const int dr[6]={1,0,shift,-1,0,shift};
    unsigned heading=dir;
    for(unsigned i=0;i<6&&*budget;i++){
        int c=col+dc[heading],r=row+dr[heading];
        if(c>=0&&r>=0&&c<(int)s->cols&&r<(int)s->rows){
            unsigned next=(unsigned)c*s->rows+(unsigned)r;
            if(!reserved[next]&&bonusBent(s,reserved,next,depth+1,n,heading,route,budget))return true;
        }
        if(++heading==6)heading=0;
    }
    reserved[cell]=0;
    return false;
}
bool vsBonusRoute(VsGame *s,uint8_t reserved[VS_CELLS],unsigned n,uint8_t route[VS_BONUS_MAX]){
    if(!s||!reserved||!route||n<2||n>VS_BONUS_MAX||s->size>=VS_SIZE_COUNT||
       s->cols!=columns[s->size]||s->rows!=rows[s->size]||s->cells!=vsCapacity(s->size))return false;
    if(vsBonusFree(s,reserved)<n)return false;
    unsigned start=(vsRandom(s)>>8)%s->cells,dir=(vsRandom(s)>>8)&3u;
    static const int dc[]={0,1,0,-1},dr[]={1,0,-1,0};
    // Keep the original four directions first, so successful old placements
    // retain the same order. Bounds and reservation checks precede writes.
    for(unsigned pass=0;pass<2;pass++){
        unsigned cell=start;
        for(unsigned k=0;k<s->cells;k++){
            if(!reserved[cell]){
                int startCol=(int)(cell/s->rows),startRow=(int)(cell%s->rows);
                unsigned directions=pass?2u:4u;
                for(unsigned d=0;d<directions;d++){
                    unsigned heading=(dir+d)&3u;
                    int stepCol=pass?((dir+d)&1u?1:-1):dc[heading];
                    int stepRow=pass?0:dr[heading];
                    int col=startCol,row=startRow;
                    int next=(int)cell;
                    unsigned i=0;
                    for(;i<n;i++){
                        if(col<0||row<0||col>=(int)s->cols||row>=(int)s->rows||
                           reserved[next])break;
                        route[i]=(uint8_t)next;
                        // The slanted edge changes row according to column
                        // parity on the existing offset hex geometry.
                        int dy=pass?((col&1)?1:-1):stepRow;
                        col+=stepCol;row+=dy;
                        next+=stepCol*(int)s->rows+dy;
                    }
                    if(i==n){
                        for(i=0;i<n;i++)reserved[route[i]]=1;
                        return true;
                    }
                }
            }
            if(++cell==s->cells)cell=0;
        }
    }
    // Every successful old placement remains identical. Only boards
    // with no usable straight route reach this bounded fallback.
    unsigned budget=256,cell=start;
    for(unsigned k=0;k<s->cells&&budget;k++){
        if(!reserved[cell]&&bonusBent(s,reserved,cell,0,n,dir,route,&budget))return true;
        if(++cell==s->cells)cell=0;
    }
    return false;
}

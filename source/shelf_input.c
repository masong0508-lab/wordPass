#include "shelf_variant.h"
#include <string.h>

// One sampled stylus motion is at most a screen diagonal; no allocation or
// unbounded search. Do not jump over a touched, nonadjacent cell.
static bool screenPoint(int x,int y){return x>=0&&x<256&&y>=0&&y<192;}
void vsInputCancel(VsGame *s){if(s)s->dragActive=false;}
bool vsTouch(VsGame *s,bool down,bool held,int x,int y,bool left){
    if(!s)return false;
    unsigned epoch=s->epoch;
    if(!held||s->waiting||!screenPoint(x,y)){vsInputCancel(s);return false;}
    if(down){
        s->dragActive=false;
        int cell=vsHitHand(s,x,y,left);
        if(cell<0)return false;
        if(s->cursorActive){s->cursorActive=false;s->epoch++;}
        // A fresh tap can deliberately truncate to an earlier selected tile.
        bool added=vsAdd(s,(unsigned)cell);
        s->dragActive=added||(s->len&&s->chain[s->len-1]==(unsigned)cell);
        s->touchX=(int16_t)x;s->touchY=(int16_t)y;
        return s->epoch!=epoch;
    }
    if(!s->dragActive)return false;
    int ax=s->touchX,ay=s->touchY;
    if(!screenPoint(ax,ay)){vsInputCancel(s);return false;}
    int dx=x>ax?x-ax:ax-x,dy=y>ay?y-ay:ay-y;
    int sx=ax<x?1:-1,sy=ay<y?1:-1,err=dx-dy;
    int previous=vsHitHand(s,ax,ay,left);
    while(ax!=x||ay!=y){
        int twice=2*err;
        if(twice>-dy){err-=dy;ax+=sx;}
        if(twice<dx){err+=dx;ay+=sy;}
        int cell=vsHitHand(s,ax,ay,left);
        if(cell==previous)continue;
        previous=cell;
        if(cell<0)continue; // ordinary gutters between adjacent cells
        if(s->len){
            unsigned tail=s->chain[s->len-1];
            if(tail==(unsigned)cell)continue;
            if(!vsAdjacent(s,tail,(unsigned)cell)){vsInputCancel(s);break;}
        }
        (void)vsAdd(s,(unsigned)cell);
    }
    s->touchX=(int16_t)x;s->touchY=(int16_t)y;
    return s->epoch!=epoch;
}
bool vsCursorMove(VsGame *s,int dc,int dr){
    if(!s||s->waiting||!s->cells||!s->cols||!s->rows||
       !((dc==0&&(dr==1||dr==-1))||(dr==0&&(dc==1||dc==-1))))return false;
    vsInputCancel(s);
    if(!s->cursorActive){
        s->cursor=(uint8_t)(s->len?s->chain[s->len-1]:(s->cols/2)*s->rows+s->rows/2);
        s->cursorActive=true;s->epoch++;return true;
    }
    int col=(int)(s->cursor/s->rows)+dc,row=(int)(s->cursor%s->rows)+dr;
    if(col<0||row<0||col>=(int)s->cols||row>=(int)s->rows)return false;
    s->cursor=(uint8_t)((unsigned)col*s->rows+(unsigned)row);
    s->epoch++;return true;
}
bool vsCursorSelect(VsGame *s){
    if(!s||s->waiting||!s->cursorActive||s->cursor>=s->cells)return false;
    vsInputCancel(s);return vsAdd(s,s->cursor);
}
void vsMarks(const VsGame *s,uint8_t out[VS_CELLS]){
    memset(out,0,VS_CELLS);
    if(!s||s->len>VS_CELLS||s->cells>VS_CELLS)return;
    for(unsigned i=0;i<s->len;i++)if(s->chain[i]<s->cells)out[s->chain[i]]=(uint8_t)(i+1);
}

#include "cyr_hunt.h"
#include <string.h>

CyrHunt cyrHunt;
_Static_assert((int)NH_MAX==(int)WPD4_MAX_WORD,"Cyrillic word capacity");
static uint16_t drawTile(uint32_t seed,void *context){
    const CyrHunt *h=context;
    unsigned pick=(seed>>8)%WPL2_BAG_SIZE;
    for(unsigned i=0;i<h->tiles->symbols;i++){
        unsigned weight=h->tiles->weight[i];
        if(pick<weight)return (uint16_t)h->dict->alphabet[i];
        pick-=weight;
    }
    return 0;
}
static int lookup(const uint16_t *key,unsigned n,void *context){
    CyrHunt *h=context;uint8_t ids[WPD4_MAX_WORD];uint32_t mask=0;
    if(n<WPD4_MIN_WORD||n>WPD4_MAX_WORD)return -1;
    for(unsigned i=0;i<n;i++){
        int id=v4DictSymbol(h->dict,key[i]);
        if(id<0||!h->tiles->weight[id])return -1;
        ids[i]=(uint8_t)id;
    }
    int tier=v4DictLookupSpellingIds(h->dict,ids,(int)n,&mask);
    if(!tier)return -1;
    h->lastMask=mask;return tier;
}
static bool sample(CyrHunt *h,int len,uint32_t id,uint16_t out[NH_MAX],uint32_t *mask){
    uint8_t ids[WPD4_MAX_WORD];
    if(!v4DictSampleIds(h->dict,len,id,ids,mask))return false;
    for(int i=0;i<len;i++){
        if(!h->tiles->weight[ids[i]])return false;
        out[i]=(uint16_t)h->dict->alphabet[ids[i]];
    }
    return true;
}
static bool deal(CyrHunt *h,const uint16_t *key,unsigned n){
    if(!nhDeal(&h->game,key,n,drawTile,h))return false;
    uint8_t reserved[VS_CELLS];
    if(!vsBonusMask(&h->game.grid,reserved))return true;
    uint16_t words[4][VS_BONUS_MAX],candidate[NH_MAX];
    unsigned lengths[4],planted=0,goal=2u+h->game.grid.size;
    uint32_t mask;
    unsigned freeCells=vsBonusFree(&h->game.grid,reserved);
    for(unsigned i=0;i<24&&planted<goal&&freeCells>=3;i++){
        unsigned choices=freeCells>=5?3u:freeCells-2u;
        int len=3+(int)((vsRandom(&h->game.grid)>>8)%choices);
        unsigned count=h->dict->count[len];if(!count)continue;
        unsigned id=(vsRandom(&h->game.grid)>>8)%count;
        if(!sample(h,len,id,candidate,&mask))continue;
        bool duplicate=false;
        for(unsigned j=0;j<planted;j++)
            if(lengths[j]==(unsigned)len&&!memcmp(words[j],candidate,(size_t)len*sizeof *candidate))duplicate=true;
        if(!duplicate&&nhPlantBonus(&h->game,reserved,candidate,(unsigned)len)){
            lengths[planted]=(unsigned)len;
            memcpy(words[planted++],candidate,(size_t)len*sizeof *candidate);
            freeCells-=(unsigned)len;
        }
    }
    return true;
}
bool chNext(CyrHunt *h){
    if(!h||!h->dict||!h->tiles)return false;
    unsigned previous=h->game.grid.targetTiles;
    int cap=(int)vsRoundLimit(&h->game.grid,true);
    uint16_t key[NH_MAX];uint32_t mask;
    // Longer fields get longer dictionary goals; vary the length as well as
    // the source ordinal. All sampled targets remain real WPD4 entries.
    int want=cap-(int)((vsRandom(&h->game.grid)>>8)%3);
    if(want<WPD4_MIN_WORD)want=WPD4_MIN_WORD;
    for(int pass=0;pass<2;pass++){
        for(int len=pass?cap:want;len>=WPD4_MIN_WORD;len--){
            uint32_t count=h->dict->count[len];if(!count)continue;
            uint32_t start=(vsRandom(&h->game.grid)>>8)%count;
            unsigned attempts=count<32?count:32;
            for(unsigned k=0;k<attempts;k++){
                uint32_t id=(start+k)%count;
                if(!sample(h,len,id,key,&mask))continue;
                if(!pass&&previous==(unsigned)len&&!memcmp(key,h->game.target,(size_t)len*sizeof *key))continue;
                if(!deal(h,key,(unsigned)len))return false;
                h->targetMask=mask;return true;
            }
        }
    }
    // Keep a sparse or temporarily unusable dictionary playable after
    // a successful earlier deal, without ever inventing a target.
    return previous&&chRedeal(h);
}
bool chBegin(CyrHunt *h,unsigned size,uint32_t seed,const V4Dict *dict,const V4Tiles *tiles){
    if(!h||!dict||!dict->image||!tiles||!tiles->valid||dict->symbols!=tiles->symbols||
       dict->symbols<2||dict->symbols>WPD4_MAX_SYMBOLS)return false;
    unsigned total=0;
    for(unsigned i=0;i<dict->symbols;i++){
        if(!dict->alphabet[i]||dict->alphabet[i]>0xffff||dict->alphabet[i]!=tiles->alphabet[i])return false;
        total+=tiles->weight[i];
    }
    if(total!=WPL2_BAG_SIZE||!nhBegin(&h->game,size,seed))return false;
    h->dict=dict;h->tiles=tiles;h->targetMask=h->lastMask=0;
    memset(h->sideMasks,0,sizeof h->sideMasks);
    return chNext(h);
}
bool chRedeal(CyrHunt *h){
    return h&&h->dict&&deal(h,h->game.target,h->game.grid.targetTiles);
}
int chSubmit(CyrHunt *h){
    if(!h||!h->dict||!h->tiles)return VS_REJECTED;
    int result=nhSubmit(&h->game,lookup,h);
    unsigned count=h->game.grid.sideCount;
    if(result==VS_SCORED&&count&&count<=VS_SIDE_LIMIT)h->sideMasks[count-1]=h->lastMask;
    return result;
}

#include "native_hunt.h"
#include <string.h>

bool nhBegin(NhGame *g,unsigned size,uint32_t seed){
    if(!g||!vsGridBegin(&g->grid,size,seed))return false;
    memset(g->tiles,0,sizeof g->tiles);memset(g->target,0,sizeof g->target);
    memset(g->last,0,sizeof g->last);g->lastLen=0;g->lastId=-1;
    return true;
}
bool nhDeal(NhGame *g,const uint16_t *target,unsigned len,NhDraw draw,void *context){
    if(!g||!target||!draw||len<2||len>NH_MAX||len>g->grid.cells||g->grid.cells>VS_CELLS)return false;
    bool same=!g->grid.matched&&g->grid.targetTiles==len&&!memcmp(g->target,target,len*sizeof *target);
    unsigned hints=same?g->grid.hintUses:0;
    uint16_t keys[NH_MAX],fresh[VS_CELLS];
    for(unsigned i=0;i<len;i++){if(!target[i])return false;keys[i]=target[i];}
    for(unsigned i=0;i<g->grid.cells;i++){
        fresh[i]=draw(vsRandom(&g->grid),context);if(!fresh[i])return false;
    }
    if(!vsPlant(&g->grid,len))return false;
    g->grid.hintUses=(uint8_t)hints;
    if(!same)g->grid.sideCount=0;
    memcpy(g->target,keys,len*sizeof *keys);
    memcpy(g->tiles,fresh,g->grid.cells*sizeof *fresh);
    for(unsigned i=0;i<len;i++)g->tiles[g->grid.solution[i]]=keys[i];
    return true;
}
bool nhPlantBonus(NhGame *g,uint8_t reserved[VS_CELLS],const uint16_t *word,unsigned n){
    if(!g||!word||n<2||n>VS_BONUS_MAX||
       (n==g->grid.targetTiles&&!memcmp(word,g->target,n*sizeof *word))||
       vsSideSeen(&g->grid,word,n*sizeof *word))return false;
    for(unsigned i=0;i<n;i++)if(!word[i])return false;
    uint8_t route[VS_BONUS_MAX];
    if(!vsBonusRoute(&g->grid,reserved,n,route))return false;
    for(unsigned i=0;i<n;i++)g->tiles[route[i]]=word[i];
    return true;
}
unsigned nhSpell(const NhGame *g,uint16_t out[VS_CELLS]){
    if(!g||!out||g->grid.len>g->grid.cells||g->grid.cells>VS_CELLS)return 0;
    bool used[VS_CELLS]={false};
    for(unsigned i=0;i<g->grid.len;i++){
        unsigned cell=g->grid.chain[i];
        if(cell>=g->grid.cells||used[cell]||!g->tiles[cell]||
           (i&&!vsAdjacent(&g->grid,g->grid.chain[i-1],cell)))return 0;
        used[cell]=true;out[i]=g->tiles[cell];
    }
    return g->grid.len;
}
unsigned nhTargetPrefix(const NhGame *g){
    if(!g)return 0;
    const VsGame *v=&g->grid;
    if(v->cells>VS_CELLS||v->len>v->cells||!v->targetTiles||
       v->targetTiles>NH_MAX||v->targetTiles>v->cells)return 0;
    if(v->waiting&&v->matched)return v->targetTiles;
    unsigned n=0;
    while(n<v->len&&n<v->targetTiles){
        unsigned cell=v->chain[n];
        if(cell>=v->cells||!g->target[n]||g->tiles[cell]!=g->target[n])break;
        n++;
    }
    return n;
}
bool nhHint(NhGame *g){return g&&vsHintPrefix(&g->grid,nhTargetPrefix(g));}
int nhSubmit(NhGame *g,NhLookup lookup,void *context){
    if(!g||g->grid.waiting)return VS_REJECTED;
    VsGame *v=&g->grid;uint16_t keys[VS_CELLS];
    unsigned n=nhSpell(g,keys);
    if(n<2||n>NH_MAX||!lookup)goto reject;
    int id=lookup(keys,n,context);
    if(id<0)goto reject;
    bool matched=n==v->targetTiles&&!memcmp(keys,g->target,n*sizeof *keys);
    if(!matched&&!vsClaimSide(v,keys,n*sizeof *keys))goto reject;
    memcpy(g->last,keys,n*sizeof *keys);g->lastLen=n;g->lastId=id;
    vsFinishScore(v,15*n*n,n,matched);
    return matched?VS_TARGET:VS_SCORED;
reject:
    if(!v->rejected){v->rejected=true;v->epoch++;}
    return VS_REJECTED;
}

#include "cyr_hunt.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *readFile(const char *path,size_t *bytes){
    FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));
    long n=ftell(f);assert(n>0&&!fseek(f,0,SEEK_SET));
    uint8_t *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n&&!fclose(f));
    *bytes=(size_t)n;return p;
}
static void exercise(const V4Dict *d,const V4Tiles *t,bool uk){
    CyrHunt h={0};
    unsigned tested=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<256;seed++){
        assert(chBegin(&h,size,seed,d,t));
        VsGame *v=&h.game.grid;unsigned n=v->targetTiles;
        assert(n>=3&&n<=NH_MAX&&v->cells==vsCapacity(size));
        uint8_t ids[NH_MAX];bool seen[VS_CELLS]={false};
        for(unsigned i=0;i<n;i++){
            unsigned cell=v->solution[i];assert(cell<v->cells&&!seen[cell]);
            seen[cell]=true;
            if(i)assert(vsAdjacent(v,v->solution[i-1],cell));
            assert(h.game.tiles[cell]==h.game.target[i]&&vsAdd(v,cell));
            int id=v4DictSymbol(d,h.game.target[i]);assert(id>=0&&t->weight[id]);
            ids[i]=(uint8_t)id;
        }
        uint32_t mask=0;assert(v4DictLookupSpellingIds(d,ids,(int)n,&mask)>0&&mask==h.targetMask);
        assert(chSubmit(&h)==VS_TARGET&&v->goals==1&&v->waiting&&h.lastMask==mask);
        assert(h.game.lastLen==n&&!memcmp(h.game.last,h.game.target,n*sizeof(uint16_t)));
        uint32_t score=v->score;assert(chNext(&h)&&v->score==score&&v->goals==1);
        uint16_t prior[NH_MAX];n=v->targetTiles;memcpy(prior,h.game.target,n*sizeof *prior);mask=h.targetMask;
        assert(chRedeal(&h)&&v->targetTiles==n&&!memcmp(prior,h.game.target,n*sizeof *prior)&&mask==h.targetMask);
        assert(chSubmit(&h)==VS_REJECTED&&v->score==score);
        tested++;
    }
    if(uk){
        // Explicitly exercise the attested Ukrainian word пʼять: the
        // apostrophe is metadata, not a fifth selectable tile.
        assert(chBegin(&h,VS_SMALL,1,d,t)&&nhBegin(&h.game,VS_SMALL,9));
        const uint16_t keys[]={0x041f,0x042f,0x0422,0x042c};
        memcpy(h.game.target,keys,sizeof keys);h.game.grid.targetTiles=4;h.targetMask=2;
        for(unsigned i=0;i<4;i++){h.game.tiles[i]=keys[i];assert(vsAdd(&h.game.grid,i));}
        assert(chSubmit(&h)==VS_TARGET&&h.game.lastLen==4&&h.lastMask==2);
        assert(nhBegin(&h.game,VS_SMALL,9));
        h.game.grid.targetTiles=3;
        for(unsigned i=0;i<4;i++){h.game.tiles[i]=keys[i];assert(vsAdd(&h.game.grid,i));}
        assert(chSubmit(&h)==VS_SCORED&&h.game.grid.sideCount==1&&h.sideMasks[0]==2);
        assert(vsResumeSide(&h.game.grid));
        for(unsigned i=0;i<4;i++)assert(vsAdd(&h.game.grid,i));
        assert(chSubmit(&h)==VS_REJECTED&&h.sideMasks[0]==2&&h.game.grid.sideCount==1);
    }
    printf("CYR HUNT %s: %u boards, exact WPD4 target, score, same-target redeal and orthography\n",uk?"UK":"RU",tested);
}
int main(int argc,char **argv){
    assert(argc==5);
    for(int i=0;i<2;i++){
        size_t dn,tn;uint8_t *db=readFile(argv[1+i],&dn),*tb=readFile(argv[3+i],&tn);
        V4Dict d;V4Tiles t;assert(v4DictOpen(&d,db,dn)&&v4TilesOpen(&t,tb,tn,&d));
        exercise(&d,&t,i==1);free(db);free(tb);
    }
    return 0;
}

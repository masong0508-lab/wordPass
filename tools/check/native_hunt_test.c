#include "native_hunt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint16_t word[NH_MAX];unsigned len,calls; } Fixture;
static uint16_t draw(uint32_t seed,void *ctx){
    Fixture *f=ctx;return f->word[(seed>>8)%f->len];
}
static int lookup(const uint16_t *word,unsigned len,void *ctx){
    Fixture *f=ctx;f->calls++;
    if(len==f->len&&!memcmp(word,f->word,len*sizeof *word))return 100000;
    if(len==2&&word[0]==f->word[0]&&word[1]==f->word[1])return 0;
    return -1;
}
int main(void){
    NhGame g={0};unsigned tested=0;
    // Eight representative tile alphabets; fixtures exercise IDs, not word data.
    static const uint16_t starts[]={0x4e00,0x5700,0x3041,0xac00,0xe000,97,0x131,0x3b1};
    for(unsigned lang=0;lang<8;lang++)for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<128;seed++){
        Fixture f={.len=2+seed%19};
        for(unsigned i=0;i<f.len;i++)f.word[i]=(uint16_t)(starts[lang]+i%5);
        assert(nhBegin(&g,size,seed));
        assert(nhDeal(&g,f.word,f.len,draw,&f));
        assert(g.grid.cells==vsCapacity(size)&&g.grid.targetTiles==f.len);
        bool used[VS_CELLS]={false};
        for(unsigned i=0;i<f.len;i++){
            unsigned cell=g.grid.solution[i];assert(cell<g.grid.cells&&!used[cell]);used[cell]=true;
            if(i)assert(vsAdjacent(&g.grid,g.grid.solution[i-1],cell));
            assert(g.tiles[cell]==f.word[i]&&vsAdd(&g.grid,cell));
            assert(nhTargetPrefix(&g)==i+1);
        }
        uint16_t word[VS_CELLS];assert(nhSpell(&g,word)==f.len&&!memcmp(word,f.word,f.len*sizeof *word));
        assert(vsBack(&g.grid)&&vsAdd(&g.grid,g.grid.solution[f.len-1]));
        assert(nhSubmit(&g,lookup,&f)==VS_TARGET&&g.lastId==100000&&g.grid.goals==1&&nhTargetPrefix(&g)==f.len);
        assert(g.lastLen==f.len&&!memcmp(g.last,f.word,f.len*sizeof *word));
        unsigned score=g.grid.score;assert(score==15*f.len*f.len+500+20*f.len);
        assert(nhSubmit(&g,lookup,&f)==VS_REJECTED&&g.grid.score==score&&f.calls==1);
        assert(nhDeal(&g,g.target,g.grid.targetTiles,draw,&f)&&g.grid.goals==1&&g.grid.score==score);
        assert(vsAdd(&g.grid,g.grid.solution[0])&&vsAdd(&g.grid,g.grid.solution[1]));
        if(f.len>2)assert(nhSubmit(&g,lookup,&f)==VS_SCORED&&g.grid.goals==1&&g.lastId==0);
        tested++;
    }
    // Exercise planted native side words through actual scoring and resume.
    unsigned bonusCases=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<256;seed++){
        Fixture bonus={.word={0x4e00,0x4e01,0x4e02,0x4e03,0x4e04},.len=5};
        assert(nhBegin(&g,size,seed)&&nhDeal(&g,bonus.word,5,draw,&bonus));
        uint8_t reserved[VS_CELLS],prior[VS_CELLS];uint16_t tiles[VS_CELLS];
        assert(vsBonusMask(&g.grid,reserved));memcpy(prior,reserved,sizeof prior);
        memcpy(tiles,g.tiles,sizeof tiles);
        assert(nhPlantBonus(&g,reserved,bonus.word,2));
        unsigned first=VS_CELLS,second=VS_CELLS,added=0;
        for(unsigned i=0;i<g.grid.cells;i++){
            if(prior[i])assert(g.tiles[i]==tiles[i]);
            if(reserved[i]&&!prior[i]){
                added++;
                if(g.tiles[i]==bonus.word[0])first=i;
                if(g.tiles[i]==bonus.word[1])second=i;
            }
        }
        assert(added==2&&first<g.grid.cells&&second<g.grid.cells);
        assert(vsAdjacent(&g.grid,first,second)&&vsAdd(&g.grid,first)&&vsAdd(&g.grid,second));
        assert(nhSubmit(&g,lookup,&bonus)==VS_SCORED&&g.grid.sideCount==1);
        assert(vsResumeSide(&g.grid)&&!nhPlantBonus(&g,reserved,bonus.word,2));
        for(unsigned i=0;i<g.grid.targetTiles;i++)assert(vsAdd(&g.grid,g.grid.solution[i]));
        assert(nhSubmit(&g,lookup,&bonus)==VS_TARGET&&g.grid.goals==1);
        bonusCases++;
    }
    printf("NATIVE BONUS QA: %u seeded placements, score, resume and target preservation\\n",bonusCases);
    Fixture f={.word={0x4e00,0x4e01},.len=2};
    assert(nhBegin(&g,VS_LARGE,7)&&nhDeal(&g,f.word,2,draw,&f));
    unsigned alternate=(g.grid.solution[0]+1)%g.grid.cells;
    g.tiles[alternate]=f.word[0];assert(vsAdd(&g.grid,alternate)&&nhTargetPrefix(&g)==1);
    assert(vsBack(&g.grid)&&!nhTargetPrefix(&g));
    for(unsigned c=0;c<g.grid.cols;c++)for(unsigned row=0;row<g.grid.rows;row++)
        assert(vsAdd(&g.grid,c*g.grid.rows+((c&1)?g.grid.rows-1-row:row)));
    uint16_t word[VS_CELLS];assert(nhSpell(&g,word)==100);
    assert(nhSubmit(&g,lookup,&f)==VS_REJECTED&&!f.calls);
    g.grid.chain[1]=g.grid.chain[0];assert(!nhSpell(&g,word));
    assert(nhSubmit(&g,lookup,&f)==VS_REJECTED&&!f.calls);
    printf("NATIVE HUNT QA: %u seeded boards, 2-20 tile keys, 100-cell selection, large ordinal, duplicate rejection\n",tested);
    return 0;
}

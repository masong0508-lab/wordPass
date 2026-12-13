#include "shelf_variant.h"
#include "native_hunt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool latin(const char *word,unsigned len,void *ctx){
    (void)ctx;return (len==6&&!strcmp(word,"quartz"))||(len==4&&!strcmp(word,"book"));
}
static const uint16_t target[]={0x4e00,0x4e01,0x4e02,0x4e03,0x4e04};
static uint16_t draw(uint32_t seed,void *ctx){(void)ctx;return target[seed%5];}
static int lookup(const uint16_t *word,unsigned len,void *ctx){
    (void)ctx;
    return (len==5&&!memcmp(word,target,sizeof target))?100000:(len==2&&!memcmp(word,target,2*sizeof *word))?0:-1;
}
static void firstHint(VsGame *v){
    unsigned wrong=(v->solution[0]+1)%v->cells;
    assert(vsAdd(v,wrong)&&vsHintPrefix(v,0));
    assert(!v->len&&v->hintUses==1&&v->hintShown&&v->hintCell==v->solution[0]);
    unsigned epoch=v->epoch;
    assert(vsHint(v)&&v->hintUses==1&&v->epoch==epoch);
    assert(vsAdd(v,v->hintCell)&&v->len==1&&!v->hintShown);
}
static void finishHints(VsGame *v){
    assert(v->hintUses==1&&!v->len&&!v->hintShown);
    for(unsigned i=0;i<2;i++){
        assert(vsHint(v)&&v->hintCell==v->solution[i]&&v->hintUses==i+2);
        assert(vsAdd(v,v->hintCell)&&!v->hintShown);
    }
    assert(!vsHint(v)&&v->hintUses==3);
    for(unsigned i=v->len;i<v->targetTiles;i++)assert(vsAdd(v,v->solution[i]));
    assert(!vsHint(v));
}
// Independent former implementation of the alternate-join search. This
// intentionally repeats prefix and suffix walks so it can serve as an
// exact oracle for the new one-pass algorithm.
static unsigned slowKeep(const VsGame *g,unsigned candidate,unsigned prefix){
    for(;candidate>prefix;candidate--){
        bool used[VS_CELLS]={0},valid=true;
        for(unsigned i=0;i<candidate;i++){
            unsigned p=g->chain[i];
            if(p>=g->cells||used[p]||(i&&!vsAdjacent(g,g->chain[i-1],p))){valid=false;break;}
            used[p]=true;
        }
        if(!valid||!vsAdjacent(g,g->chain[candidate-1],g->solution[candidate]))continue;
        for(unsigned i=candidate;i<g->targetTiles;i++){
            unsigned p=g->solution[i];
            if(p>=g->cells||used[p]||(i>candidate&&!vsAdjacent(g,g->solution[i-1],p))){valid=false;break;}
            used[p]=true;
        }
        if(valid)return candidate;
    }
    return prefix;
}
static void compareJoin(VsGame *g,unsigned candidate){
    unsigned prefix=0;
    while(prefix<g->len&&prefix<g->targetTiles&&g->chain[prefix]==g->solution[prefix])prefix++;
    assert(candidate<g->targetTiles&&candidate<=g->len&&prefix<g->targetTiles);
    unsigned keep=slowKeep(g,candidate,prefix);
    unsigned cell=g->solution[keep],epoch=g->epoch;
    bool expected=cell<g->cells&&(!keep||vsAdjacent(g,g->chain[keep-1],cell));
    VsGame before=*g;
    assert(vsHintPrefix(g,candidate)==expected);
    if(expected){
        assert(g->len==keep&&g->hintCell==cell&&g->hintShown&&g->hintUses==1&&g->epoch==epoch+1);
        assert(!memcmp(g->chain,before.chain,sizeof g->chain));
        assert(!memcmp(g->solution,before.chain,keep));
        assert(!memcmp(g->solution+keep,before.solution+keep,g->targetTiles-keep));
        assert(g->score==before.score&&g->rng==before.rng);
    }else assert(!memcmp(g,&before,sizeof before));
}
static unsigned joinRegression(void){
    VsGame g={0},alt={0};
    unsigned cases=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<1024;seed++){
        assert(vsGridBegin(&g,size,seed)&&vsGridBegin(&alt,size,seed^0xa5a5a5a5u));
        unsigned n=4+vsRandom(&g)%(g.cells-3);
        assert(vsPlant(&g,n)&&vsPlant(&alt,g.cells));
        unsigned candidate=1+vsRandom(&g)%(n-1);
        memcpy(g.chain,alt.solution,candidate);g.len=candidate;
        // Compare both ordinary alternate routes and a valid selected
        // prefix with an invalid suffix. Never use malformed paths as
        // gameplay content; these are isolated host fault fixtures.
        VsGame base=g;
        compareJoin(&g,candidate);cases++;
        g=base;
        if(candidate>1)g.chain[candidate-1]=g.chain[0];
        compareJoin(&g,candidate);cases++;
        g=base;
        g.solution[n-1]=(uint8_t)g.cells;
        compareJoin(&g,candidate);cases++;
    }
    return cases;
}

int main(void){
    VsGame g={0};NhGame nh={0};VsRules rules={.qu=true};
    for(unsigned i=0;i<26;i++)rules.weight[i]=rules.value[i]=1;
    unsigned cases=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<128;seed++){
        assert(vsBegin(&g,size,seed,&rules)&&vsDeal(&g,"quartz"));
        firstHint(&g);assert(vsDeal(&g,g.target));finishHints(&g);
        assert(vsSubmit(&g,latin,NULL)==VS_TARGET&&g.points==255&&g.goals==1);
        assert(!vsHint(&g)&&vsDeal(&g,g.target)&&!g.hintUses);
        firstHint(&g);vsClear(&g);
        for(unsigned i=0;i<4;i++){g.tile[i]=(uint8_t)("book"[i]-'a');assert(vsAdd(&g,i));}
        assert(vsSubmit(&g,latin,NULL)==VS_SCORED&&g.points==40);
        assert(vsDeal(&g,g.target)&&g.hintUses==1&&!g.hintShown);
        assert(vsDeal(&g,"book")&&!g.hintUses);
        cases++;
        assert(nhBegin(&nh,size,seed)&&nhDeal(&nh,target,5,draw,NULL));
        firstHint(&nh.grid);assert(nhDeal(&nh,nh.target,5,draw,NULL));finishHints(&nh.grid);
        assert(nhSubmit(&nh,lookup,NULL)==VS_TARGET&&nh.grid.points==525&&nh.lastId==100000);
        assert(nhDeal(&nh,nh.target,5,draw,NULL)&&!nh.grid.hintUses);
        firstHint(&nh.grid);vsClear(&nh.grid);
        nh.tiles[0]=target[0];nh.tiles[1]=target[1];
        assert(vsAdd(&nh.grid,0)&&vsAdd(&nh.grid,1));
        assert(nhSubmit(&nh,lookup,NULL)==VS_SCORED&&nh.grid.points==60);
        assert(nhDeal(&nh,nh.target,5,draw,NULL)&&nh.grid.hintUses==1);
        cases++;
    }
    // Fixed alternate path: both starts reach the same remaining three tiles.
    // The hint must retain the correct alternate start and not charge twice.
    assert(vsBegin(&g,VS_SMALL,1,&rules)&&vsDeal(&g,"book"));
    const uint8_t original[]={0,1,2,3},alternative[]={5,1,2,3};
    memcpy(g.solution,original,sizeof original);
    for(unsigned i=0;i<4;i++)g.tile[original[i]]=(uint8_t)("book"[i]-'a');
    g.tile[5]='b'-'a';
    assert(vsAdd(&g,5)&&vsTargetPrefix(&g)==1);
    assert(vsHint(&g)&&g.len==1&&g.hintCell==1&&g.solution[0]==5&&g.hintUses==1);
    assert(vsHint(&g)&&g.hintUses==1);
    for(unsigned i=1;i<4;i++)assert(vsAdd(&g,alternative[i]));
    assert(!vsHint(&g)&&g.hintUses==1);
    assert(vsSubmit(&g,latin,NULL)==VS_TARGET);
    assert(nhBegin(&nh,VS_SMALL,1)&&nhDeal(&nh,target,5,draw,NULL));
    const uint8_t nr[]={0,1,2,3,4};
    memcpy(nh.grid.solution,nr,sizeof nr);
    for(unsigned i=0;i<5;i++)nh.tiles[nr[i]]=target[i];
    nh.tiles[5]=target[0];
    assert(vsAdd(&nh.grid,5)&&nhHint(&nh)&&nh.grid.len==1&&nh.grid.solution[0]==5);
    assert(nh.grid.hintCell==1&&nh.grid.hintUses==1);
    for(unsigned i=1;i<5;i++)assert(vsAdd(&nh.grid,nr[i]));
    assert(!nhHint(&nh)&&nhSubmit(&nh,lookup,NULL)==VS_TARGET);
    // Full target plus an accidental extra tile: free correction even
    // after all paid hints are used. Preserve a valid alternate prefix.
    for(unsigned alternate=0;alternate<2;alternate++){
        assert(vsBegin(&g,VS_SMALL,7,&rules)&&vsDeal(&g,"book"));
        memcpy(g.solution,original,sizeof original);
        for(unsigned i=0;i<4;i++)g.tile[original[i]]=(uint8_t)("book"[i]-'a');
        g.tile[5]='b'-'a';g.tile[4]='x'-'a';
        const uint8_t *path=alternate?alternative:original;
        for(unsigned i=0;i<4;i++)assert(vsAdd(&g,path[i]));
        assert(vsAdd(&g,4)&&vsTargetPrefix(&g)==4);
        g.hintUses=VS_HINT_MAX;g.rejected=true;g.dragActive=true;
        unsigned epoch=g.epoch;uint32_t score=g.score;
        assert(vsHint(&g)&&g.len==4&&g.hintUses==VS_HINT_MAX);
        assert(!g.rejected&&!g.dragActive&&g.epoch==epoch+1&&g.score==score);
        assert(!memcmp(g.chain,path,4)&&!vsHint(&g));
        assert(vsSubmit(&g,latin,NULL)==VS_TARGET);
        assert(nhBegin(&nh,VS_SMALL,7)&&nhDeal(&nh,target,5,draw,NULL));
        memcpy(nh.grid.solution,nr,sizeof nr);
        for(unsigned i=0;i<5;i++)nh.tiles[nr[i]]=target[i];
        nh.tiles[5]=target[0];
        assert(vsAdd(&nh.grid,alternate?5:0));
        for(unsigned i=1;i<5;i++)assert(vsAdd(&nh.grid,nr[i]));
        // Even column 0, row 4 -> odd column 1, row 3.
        assert(vsAdd(&nh.grid,8)&&nhTargetPrefix(&nh)==5);
        nh.grid.hintUses=VS_HINT_MAX;
        assert(nhHint(&nh)&&nh.grid.len==5&&nh.grid.hintUses==VS_HINT_MAX);
        assert(nh.grid.chain[0]==(alternate?5:0)&&!nhHint(&nh));
        assert(nhSubmit(&nh,lookup,NULL)==VS_TARGET);
    }
    const unsigned starts[]={8,20,40},ends[]={25,56,64},nativeStarts[]={4,6,12},nativeEnds[]={8,14,20};
    for(unsigned size=0;size<VS_SIZE_COUNT;size++){
        assert(vsGridBegin(&g,size,0));
        assert(vsGoalLimit(&g,false)==starts[size]&&vsGoalLimit(&g,true)==nativeStarts[size]);
        unsigned a=0,b=0;
        for(unsigned goals=0;goals<100;goals++){
            g.goals=goals;unsigned x=vsGoalLimit(&g,false),y=vsGoalLimit(&g,true);
            assert(x>=a&&y>=b&&x<=ends[size]&&y<=nativeEnds[size]);a=x;b=y;
            unsigned rx=vsRoundLimit(&g,false),ry=vsRoundLimit(&g,true);
            if(goals%4u==3u){
                unsigned shortCap=x>20?20:x;
                assert(rx==(shortCap>6?(shortCap+1)/2:shortCap));
                assert(ry==((y+1)/2<3?3:(y+1)/2));
            }else assert(rx==x&&ry==y);
        }
        assert(a==ends[size]&&b==nativeEnds[size]);
    }
    printf("WORD HUNT JOIN QA: %u reference-equivalent alternate-route searches\n",joinRegression());
    printf("WORD HUNT HINT QA: %u seeded Latin/native rounds, bounded hints, redeals, score and difficulty caps\n",cases);
    return 0;
}

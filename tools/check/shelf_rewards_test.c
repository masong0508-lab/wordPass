#include "shelf_variant.h"
#include "native_hunt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *const side[]={"book","bark","bead","bore","bake","back","bold","bond","bowl"};
static const uint16_t target[]={0x4e00,0x4e01,0x4e02,0x4e03,0x4e04};
static bool known(const char *word,unsigned n,void *context){
    (void)context;
    if(n==6&&!strcmp(word,"quartz"))return true;
    if(n==4)for(unsigned i=0;i<9;i++)if(!strcmp(word,side[i]))return true;
    return false;
}
static uint16_t draw(uint32_t seed,void *context){(void)context;return target[seed%5];}
static int lookup(const uint16_t *word,unsigned n,void *context){
    (void)context;
    if(n==5&&!memcmp(word,target,sizeof target))return 100000;
    if(n==2&&word[0]==0x4e00&&word[1]>=0x4e10&&word[1]<=0x4e18)return (int)word[1];
    return -1;
}
static void path(VsGame *g){
    for(unsigned i=0;i<g->targetTiles;i++)assert(vsAdd(g,g->solution[i]));
}
static void resumeSide(VsGame *v){
    assert(v->waiting&&!v->matched);
    VsGame expected;memcpy(&expected,v,sizeof expected);
    expected.waiting=false;expected.len=0;
    expected.dragActive=expected.cursorActive=false;
    expected.rejected=expected.hintShown=false;expected.sideBlocked=VS_SIDE_OK;
    expected.epoch++;
    assert(vsResumeSide(v)&&!memcmp(&expected,v,sizeof expected));
    assert(!vsResumeSide(v)&&!memcmp(&expected,v,sizeof expected));
}
static void latinSide(VsGame *g,unsigned i){
    vsClear(g);
    for(unsigned j=0;j<4;j++){g->tile[j]=(uint8_t)(side[i][j]-'a');assert(vsAdd(g,j));}
}
static void nativeSide(NhGame *g,unsigned i){
    vsClear(&g->grid);g->tiles[0]=0x4e00;g->tiles[1]=(uint16_t)(0x4e10+i);
    assert(vsAdd(&g->grid,0)&&vsAdd(&g->grid,1));
}
int main(void){
    VsGame g={0};NhGame nh={0};VsRules rules={.qu=true};unsigned cases=0;
    for(unsigned i=0;i<26;i++)rules.weight[i]=rules.value[i]=1;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<128;seed++){
        assert(vsBegin(&g,size,seed,&rules)&&vsDeal(&g,"quartz"));
        assert(nhBegin(&nh,size,seed)&&nhDeal(&nh,target,5,draw,NULL));
        for(unsigned i=0;i<VS_SIDE_LIMIT;i++){
            latinSide(&g,i);assert(vsSubmit(&g,known,NULL)==VS_SCORED&&g.sideCount==i+1);
            char logWord[VS_WORD_MAX];
            assert(vsReadSide(&g,i,logWord,sizeof logWord)==4&&!memcmp(logWord,side[i],4));
            assert(!vsReadSide(&g,i,logWord,3)&&!vsReadSide(&g,i+1,logWord,sizeof logWord));
            VsGame logBefore;memcpy(&logBefore,&g,sizeof g);
            vsToggleLog(&g);assert(g.logOpen);
            vsToggleLog(&g);assert(!g.logOpen);
            logBefore.epoch+=2;logBefore.dragActive=false;
            assert(!memcmp(&logBefore,&g,sizeof g));
            resumeSide(&g);
            // Explicit redeals still work, and preserve the earned side-word history.
            assert(vsDeal(&g,g.target)&&g.sideCount==i+1);
            nativeSide(&nh,i);assert(nhSubmit(&nh,lookup,NULL)==VS_SCORED&&nh.grid.sideCount==i+1);
            uint16_t before[VS_CELLS];memcpy(before,nh.tiles,sizeof before);
            uint16_t nativeLog[NH_MAX];
            assert(vsReadSide(&nh.grid,i,nativeLog,sizeof nativeLog)==4);
            assert(nativeLog[0]==0x4e00&&nativeLog[1]==0x4e10+i);
            resumeSide(&nh.grid);
            assert(!memcmp(before,nh.tiles,sizeof before));
            assert(nhDeal(&nh,nh.target,5,draw,NULL)&&nh.grid.sideCount==i+1);
            uint32_t ls=g.score,ns=nh.grid.score;
            latinSide(&g,i);assert(vsSubmit(&g,known,NULL)==VS_REJECTED&&g.sideBlocked==VS_SIDE_REPEAT&&g.score==ls);
            nativeSide(&nh,i);assert(nhSubmit(&nh,lookup,NULL)==VS_REJECTED&&nh.grid.sideBlocked==VS_SIDE_REPEAT&&nh.grid.score==ns);
            vsClear(&g);vsClear(&nh.grid);assert(!g.sideBlocked&&!nh.grid.sideBlocked);
        }
        latinSide(&g,8);assert(vsSubmit(&g,known,NULL)==VS_REJECTED&&g.sideBlocked==VS_SIDE_FULL);
        nativeSide(&nh,8);assert(nhSubmit(&nh,lookup,NULL)==VS_REJECTED&&nh.grid.sideBlocked==VS_SIDE_FULL);
        assert(vsDeal(&g,g.target)&&g.sideCount==8);
        assert(nhDeal(&nh,nh.target,5,draw,NULL)&&nh.grid.sideCount==8);
        for(unsigned clear=1;clear<=7;clear++){
            path(&g);path(&nh.grid);
            unsigned streak=clear<VS_STREAK_MAX?clear:VS_STREAK_MAX;
            assert(vsSubmit(&g,known,NULL)==VS_TARGET&&g.streak==streak&&g.points==720+100*(streak-1)+(clear==1?VS_SWEEP_BONUS:0));
            assert(nhSubmit(&nh,lookup,NULL)==VS_TARGET&&nh.grid.streak==streak&&nh.grid.points==975+100*(streak-1)+(clear==1?VS_SWEEP_BONUS:0));
            assert(!vsResumeSide(&g)&&!vsResumeSide(&nh.grid));
            assert(vsDeal(&g,g.target)&&!g.sideCount&&g.streak==streak);
            assert(nhDeal(&nh,nh.target,5,draw,NULL)&&!nh.grid.sideCount&&nh.grid.streak==streak);
        }
        assert(vsHint(&g)&&vsHint(&nh.grid));path(&g);path(&nh.grid);
        assert(vsSubmit(&g,known,NULL)==VS_TARGET&&!g.streak&&g.points==565);
        assert(nhSubmit(&nh,lookup,NULL)==VS_TARGET&&!nh.grid.streak&&nh.grid.points==825);
        cases+=2;
    }
    assert(vsGridBegin(&g,VS_LARGE,1));
    unsigned char a[VS_WORD_MAX],b[VS_WORD_MAX];memset(a,1,sizeof a);memcpy(b,a,sizeof b);b[sizeof b-1]=2;
    assert(vsClaimSide(&g,a,sizeof a)&&vsClaimSide(&g,b,sizeof b));
    assert(!vsClaimSide(&g,a,sizeof a)&&g.sideBlocked==VS_SIDE_REPEAT);
    assert(!vsClaimSide(&g,a,sizeof a+1));
    unsigned char log[VS_WORD_MAX];
    assert(vsReadSide(&g,1,log,sizeof log)==sizeof b&&!memcmp(log,b,sizeof b));
    assert(!vsReadSide(&g,VS_SIDE_LIMIT,log,sizeof log)&&!vsReadSide(&g,0,NULL,sizeof log));
    // Bonus is granted only on target completion, not on a side word or redeal.
    g.sideCount=VS_SIDE_LIMIT;g.hintUses=3;g.streak=2;
    vsFinishScore(&g,100,5,false);assert(g.points==100&&!g.matched);
    vsFinishScore(&g,100,5,true);assert(g.points==100+150+VS_SWEEP_BONUS&&!g.streak);
    printf("WORD HUNT REWARD QA: %u seeded Latin/native runs, exact side-word limits, clean streaks and hint reset\n",cases);
    return 0;
}

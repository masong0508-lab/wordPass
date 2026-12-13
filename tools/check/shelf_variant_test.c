#include "shelf_variant.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char *const compact="electroencephalography";
static const char *const longWord="osseocarnisanguineoviscericartilaginonervomedullary";
static const char *const grandWord="lentokonesuihkuturbiinimoottoriapumekaanikkoaliupseerioppilas";
static bool known(const char *word,unsigned len,void *context){
    (void)context;
    return len==strlen(word)&&(!strcmp(word,compact)||!strcmp(word,longWord)||!strcmp(word,grandWord)||!strcmp(word,"quartz")||!strcmp(word,"book"));
}
static VsRules rules(void){
    VsRules r={0};r.qu=true;
    for(unsigned i=0;i<26;i++)r.weight[i]=r.value[i]=1;
    return r;
}
static void complete(VsGame *g){
    bool seen[VS_CELLS]={0};
    for(unsigned i=0;i<g->targetTiles;i++){
        unsigned cell=g->solution[i];
        assert(cell<g->cells&&!seen[cell]);
        if(i)assert(vsAdjacent(g,g->solution[i-1],cell));
        seen[cell]=true;assert(vsAdd(g,cell));
        assert(vsTargetPrefix(g)==i+1);
    }
}
int main(void){
    VsGame g={0};VsRules r=rules();
    const unsigned capacities[]={25,56,100};
    unsigned tested=0,adjacencyCases=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++){
        assert(vsGridBegin(&g,size,0));
        for(unsigned from=0;from<g.cells;from++)for(unsigned to=0;to<g.cells;to++){
            int ac=(int)(from/g.rows),ar=(int)(from%g.rows);
            int bc=(int)(to/g.rows),br=(int)(to%g.rows),dc=bc-ac,dr=br-ar;
            bool expected=from!=to&&(!dc?(dr==1||dr==-1):
                (dc==1||dc==-1)&&(dr==0||dr==((ac&1)?1:-1)));
            assert(vsAdjacent(&g,from,to)==expected);adjacencyCases++;
        }
        assert(!vsAdjacent(&g,g.cells,0)&&!vsAdjacent(&g,0,g.cells));
    }
    printf("ADJACENCY QA: %u exhaustive cell pairs\\n",adjacencyCases);
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<256;seed++){
        const char *word=size==VS_SMALL?compact:longWord;
        assert(vsBegin(&g,size,seed,&r)&&g.cells==capacities[size]);
        assert(vsDeal(&g,word)&&g.targetTiles==strlen(word));
        VsLayout l=vsLayout(size);
        for(unsigned c=0;c<g.cols;c++)for(unsigned row=0;row<g.rows;row++){
            int x=(int)(l.x+c*l.dx+l.w/2),y=(int)(l.y+row*l.dy+(c&1)*l.odd+l.h/2);
            assert(x<206&&y<192&&vsHit(&g,x,y)==(int)(c*g.rows+row));
            int mx=x+vsBoardOffset(true);
            assert(mx>=52&&mx<256&&vsHitHand(&g,mx,y,true)==(int)(c*g.rows+row));
            assert(vsHitHand(&g,x,y,false)==(int)(c*g.rows+row));
            assert(vsHitHand(&g,vsPanelX(true)+23,y,true)<0);
            assert(vsHitHand(&g,vsPanelX(false)+23,y,false)<0);
        }
        assert(vsHit(&g,-1,0)<0&&vsHit(&g,206,94)<0&&vsHit(&g,255,191)<0);
        assert(vsSubmit(&g,known,NULL)==VS_REJECTED&&g.rejected);
        complete(&g);char spelled[VS_SPELL_BUF];
        assert(vsSpell(&g,spelled)==strlen(word)&&!strcmp(spelled,word));
        assert(vsBack(&g)&&vsSubmit(&g,known,NULL)==VS_REJECTED);
        assert(vsAdd(&g,g.solution[g.targetTiles-1]));
        assert(vsSubmit(&g,known,NULL)==VS_TARGET&&g.goals==1&&g.waiting&&g.score==g.points);
        assert(!strcmp(g.last,word)&&!g.len&&!vsAdd(&g,0));
        uint32_t score=g.score;
        assert(vsDeal(&g,g.target)&&g.score==score&&g.goals==1&&!g.waiting);
        tested++;
    }
    // Hidden bonus placement must preserve every planted target cell.
    unsigned bonusCases=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned seed=0;seed<256;seed++){
        assert(vsBegin(&g,size,seed,&r)&&vsDeal(&g,"quartz"));
        uint8_t reserved[VS_CELLS],before[VS_CELLS];
        assert(vsBonusMask(&g,reserved));memcpy(before,g.tile,sizeof before);
        assert(vsPlantBonus(&g,reserved,"book"));
        unsigned marked=0;
        for(unsigned i=0;i<g.cells;i++)marked+=reserved[i]!=0;
        assert(marked==g.targetTiles+4);
        for(unsigned i=0;i<g.targetTiles;i++)assert(g.tile[g.solution[i]]==before[g.solution[i]]);
        assert(!vsPlantBonus(&g,reserved,"quartz"));
        assert(vsClaimSide(&g,"book",4)&&!vsPlantBonus(&g,reserved,"book"));
        complete(&g);assert(vsSubmit(&g,known,NULL)==VS_TARGET);
        bonusCases++;
    }
    printf("BONUS BOARD QA: %u target-preserving seeded boards\n",bonusCases);
    // A diagonal-only corridor cannot fit a cardinal route. It must
    // preserve every reserved cell and follow the staggered hex edges.
    assert(vsGridBegin(&g,VS_SMALL,9));
    uint8_t narrow[VS_CELLS],route[VS_BONUS_MAX];
    memset(narrow,1,sizeof narrow);
    const unsigned diag[]={2,6,12,16,22};
    for(unsigned i=0;i<5;i++)narrow[diag[i]]=0;
    assert(vsBonusFree(&g,narrow)==5&&vsBonusRoute(&g,narrow,5,route));
    for(unsigned i=1;i<5;i++)assert(vsAdjacent(&g,route[i-1],route[i]));
    assert(!vsBonusFree(&g,narrow)&&!vsBonusRoute(&g,narrow,2,route));
    memset(narrow,1,sizeof narrow);narrow[0]=0;
    uint32_t unchanged=g.rng;
    assert(!vsBonusRoute(&g,narrow,2,route)&&g.rng==unchanged);
    // A five-cell pocket with a bend: no full straight route exists.
    // Every seed must find the valid corridor without touching the rest.
    const unsigned bent[]={0,1,2,7,12};
    for(unsigned seed=0;seed<256;seed++){
        assert(vsGridBegin(&g,VS_SMALL,seed));
        memset(narrow,2,sizeof narrow);
        for(unsigned i=0;i<5;i++)narrow[bent[i]]=0;
        assert(vsBonusRoute(&g,narrow,5,route));
        bool used[VS_CELLS]={0};
        for(unsigned i=0;i<5;i++){
            assert(route[i]<g.cells&&!used[route[i]]&&narrow[route[i]]==1);
            if(i)assert(vsAdjacent(&g,route[i-1],route[i]));
            used[route[i]]=true;
        }
        for(unsigned i=0;i<g.cells;i++)assert(narrow[i]==(used[i]?1:2));
    }
    // Disconnected pockets cannot form a five-cell word. All tentative
    // reservations must be rolled back even after unsuccessful branches.
    memset(narrow,2,sizeof narrow);
    const unsigned disconnected[]={0,1,12,13,24};
    for(unsigned i=0;i<5;i++)narrow[disconnected[i]]=0;
    uint8_t originalMask[VS_CELLS];memcpy(originalMask,narrow,sizeof narrow);
    assert(!vsBonusRoute(&g,narrow,5,route));
    assert(!memcmp(originalMask,narrow,sizeof narrow));
    puts("BONUS BENT QA: 256 seeded bent corridors and exact failure rollback");

    assert(vsBegin(&g,VS_SMALL,10,&r)&&!vsDeal(&g,longWord));
    assert(!vsFit(&g,"qatar")&&vsFit(&g,"quartz")==5);
    assert(vsDeal(&g,"quartz"));
    // Different cell identity, same spelling: count QU as one physical tile.
    unsigned alternate=(g.solution[0]+1)%g.cells;g.tile[alternate]='q'-'a';
    assert(vsAdd(&g,alternate)&&vsTargetPrefix(&g)==1);
    assert(vsBack(&g)&&!vsTargetPrefix(&g));
    assert(vsDeal(&g,"quartz"));complete(&g);
    assert(vsSubmit(&g,known,NULL)==VS_TARGET&&!strcmp(g.last,"quartz")&&vsTargetPrefix(&g)==5);
    assert(vsDeal(&g,"book"));complete(&g);
    g.chain[1]=g.chain[0];assert(vsSubmit(&g,known,NULL)==VS_REJECTED&&!g.waiting);
    vsClear(&g);assert(!g.len&&!g.rejected);
    // A genuine 61-letter challenge requires the unlockable Grand field.
    assert(strlen(grandWord)==61);
    for(unsigned seed=0;seed<256;seed++){
        assert(vsBegin(&g,VS_STANDARD,seed,&r)&&!vsFit(&g,grandWord)&&!vsDeal(&g,grandWord));
        assert(vsBegin(&g,VS_LARGE,seed,&r)&&vsFit(&g,grandWord)==61);
        assert(vsDeal(&g,grandWord));complete(&g);
        char word[VS_SPELL_BUF];
        assert(vsSpell(&g,word)==61&&!strcmp(word,grandWord));
        assert(vsSubmit(&g,known,NULL)==VS_TARGET&&g.goals==1&&!strcmp(g.last,grandWord));
    }
    // Full 100-cell selection and the worst-case two-letter tile expansion.
    assert(vsBegin(&g,VS_LARGE,123,&r)&&vsDeal(&g,longWord));
    for(unsigned i=0;i<g.cells;i++)g.tile[i]='q'-'a';
    for(unsigned c=0;c<g.cols;c++)for(unsigned i=0;i<g.rows;i++)
        assert(vsAdd(&g,c*g.rows+((c&1)?g.rows-1-i:i)));
    char spelled[VS_SPELL_BUF];assert(g.len==100&&vsSpell(&g,spelled)==200&&strlen(spelled)==200);
    assert(vsSubmit(&g,known,NULL)==VS_REJECTED&&!g.score);
    assert(vsAdd(&g,g.chain[49])&&g.len==50);
    vsClear(&g);assert(!g.len);
    // Valid non-target words earn points but never unlock the next board.
    assert(vsDeal(&g,longWord));
    g.tile[0]='b'-'a';g.tile[1]='o'-'a';g.tile[2]='o'-'a';g.tile[3]='k'-'a';
    for(unsigned i=0;i<4;i++)assert(vsAdd(&g,i));
    assert(vsSubmit(&g,known,NULL)==VS_SCORED&&g.goals==0&&g.score>0);
    // The immutable unlock marker survives reboot independently of WPS2.
    const char *cfg="variant-test.cfg";
    unlink("variant-test.cfg.wide");unlink("variant-test.cfg.wide.tmp");
    FILE *f=fopen(cfg,"wb");assert(f&&fwrite("legacy",1,6,f)==6&&!fclose(f));
    assert(!vsUnlockRead(cfg)&&!vsUnlockWrite(NULL));
    assert(vsUnlockWrite(cfg)&&vsUnlockWrite(cfg)&&vsUnlockRead(cfg));
    char data[7]={0};f=fopen(cfg,"rb");assert(f&&fread(data,1,6,f)==6&&!fclose(f)&&!strcmp(data,"legacy"));
    f=fopen("variant-test.cfg.wide","wb");assert(f&&fwrite("bad",1,3,f)==3&&!fclose(f));
    assert(!vsUnlockRead(cfg)&&vsUnlockWrite(cfg)&&vsUnlockRead(cfg));
    unlink(cfg);unlink("variant-test.cfg.wide");unlink("variant-test.cfg.wide.tmp");
    printf("WORD HUNT QA: %u seeded boards; 25/56/100 tiles, touch bounds, Qu, score and unlock recovery\n",tested);
    return 0;
}

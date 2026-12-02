// Host regression for the optional full-field Classic rules, not a ROM test.
#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Game g;
static const char *const word="osseocarnisanguineoviscericartilaginonervomedullary";
static void place(const char *w)
{
    // Vertical serpentine path, adjacent under the production hex rules.
    for(int c=0;c<COLS;c++)for(int r=0;r<ROWS;r++){
        Cell *cl=&g.cell[c][r];memset(cl,0,sizeof *cl);
        cl->state=CELL_TILE;cl->letter='x'-'a';
    }
    for(unsigned i=0;w[i];i++){
        unsigned c=i/ROWS,r=i%ROWS;if(c&1)r=ROWS-1-r;
        g.cell[c][r].letter=(u8)(w[i]-'a');
    }
    g.chainLen=0;g.fail=FAIL_NONE;
}
static void selectRoute(unsigned count)
{
    for(unsigned i=0;i<count;i++){
        unsigned c=i/ROWS,r=i%ROWS;if(c&1)r=ROWS-1-r;
        (void)boardChainCursor(&g,(int)c,(int)r);
    }
}
static void init(void)
{
    memset(&g,0,sizeof g);
    g.state=ST_PLAY;g.mode=MODE_CLASSIC;g.shelf=1;g.heatThreshold=99;g.burnEvery=99;
    g.passLen=4;memcpy(g.pass,"book",5);
    S.library=LIB_FULL;S.spelling=SPELL_BOTH;
    boardSeed(123);boardBagReset();
}
int main(void)
{
    assert(LIVE_CHAIN_MAX==56&&LIVE_WORD_MAX==64&&MAX_WORD==20&&MAX_CHAIN==20);
    // Minimal valid base image containing only BED, packed as 5-bit letters.
    static u8 dict[80];
    memcpy(dict,"WPD3",4);dict[4]=1;
    unsigned packed=((1u<<10)|(4u<<5)|3u)<<17;
    dict[76]=(u8)(packed>>24);dict[77]=(u8)(packed>>16);
    dict[78]=(u8)(packed>>8);dict[79]=(u8)packed;
    langInitEnglish();
    assert(dictSetForLanguage(dict,sizeof dict,LANG_EN));
    assert(dictLookup("bed",3)==1&&dictLookup(word,51)==2);
    init();place(word);
    assert(boardHasWords(&g));
    selectRoute(51);assert(g.chainLen==51);
    char spelled[WORD_BUF];boardChainWord(&g,spelled);assert(!strcmp(spelled,word));
    int preview=boardChainScore(&g);assert(preview>0);
    S.longestLen=4;strcpy(S.longestWord,"book");
    S.bestWordPts=100;strcpy(S.bestWordTxt,"book");
    assert(boardSubmit(&g)==preview);
    assert(g.lastWordLen==51&&!strcmp(g.lastWord,word)&&!strcmp(g.bestWord,word));
    assert(g.ledgerN==1&&!strcmp(g.ledger[0],word)&&g.turn==1&&!g.chainLen);
    assert(S.longestLen==4&&!strcmp(S.longestWord,"book")&&S.bestWordPts==100);
    place(word);selectRoute(51);assert(boardSubmit(&g)>0&&g.lastWordRepeat);
    init();place(word);g.mode=MODE_DAILY;selectRoute(51);assert(g.chainLen==20);
    init();place(word);g.training=true;selectRoute(51);assert(g.chainLen==20);
    init();place(word);S.library=LIB_COMMON;selectRoute(51);assert(g.chainLen==20);
    init();place(word);S.spelling=SPELL_US;selectRoute(51);assert(g.chainLen==20);
    init();place(word);selectRoute(51);S.library=LIB_COMMON;
    Game before=g;assert(!boardSubmit(&g)&&!memcmp(&g,&before,sizeof g));
    init();char qs[57];memset(qs,'q',56);qs[56]=0;place(qs);selectRoute(56);
    assert(g.chainLen==56);boardChainWord(&g,spelled);
    assert(strlen(spelled)==112&&!boardSubmit(&g));
    init();place("");assert(!boardHasWords(&g));
    puts("LONG CLASSIC QA: 51-tile scoring, full live ledger, repeat, mode exclusions, Qu buffer and legacy record safety");
    return 0;
}

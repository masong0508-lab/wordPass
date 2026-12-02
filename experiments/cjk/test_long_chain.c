// Synthetic callback for core mechanics only, not real vocabulary.
#include "cjk_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int lookup(void *context,const uint16_t *word,unsigned len){
    const uint16_t *expected=context;
    return len==20&&!memcmp(expected,word,20*sizeof *word)?70000:-1;
}
int main(void){
    const CjWord base[]={{{'a','b'},2,"ab","test"}};
    const CjLexicon lex={base,1,NULL,0};
    const int cells[]={0,1,2,3,4,5,11,10,9,8,7,6,12,13,14,15,16,17,23,22};
    uint16_t expected[20];
    CjGame g;
    assert(CJ_CHAIN_MAX==20&&CJ_MAX==6);
    assert(cjStart(&g,&lex,123));
    for(unsigned i=0;i<20;i++){expected[i]=(uint16_t)('a'+i);g.tile[cells[i]]=expected[i];}
    for(unsigned i=0;i<6;i++)assert(cjAdd(&g,cells[i]));
    assert(!cjAdd(&g,cells[6])&&g.len==6);
    for(unsigned i=6;i<20;i++)assert(cjAddWithLimit(&g,cells[i],20));
    assert(g.len==20&&!cjAddWithLimit(&g,21,20));
    assert(cjSelected(&g)==-1&&cjSelectedWith(&g,lookup,expected)==70001);
    assert(cjAddWithLimit(&g,cells[17],20)&&g.len==18);
    assert(cjSelectedWith(&g,lookup,expected)==-1);
    assert(cjAddWithLimit(&g,cells[18],20)&&cjAddWithLimit(&g,cells[19],20));
    g.chain[19]=g.chain[0];
    assert(cjSelectedWith(&g,lookup,expected)==-1);
    g.chain[19]=(uint8_t)cells[19];
    assert(cjSubmitWith(&g,lookup,expected)==70001);
    assert(g.words==1&&g.turns==1&&g.score==600&&g.len==0);
    assert(g.lastWord==UINT16_MAX&&g.focus==22&&g.surveyed[22]);
    assert(g.passLen==2);
    puts("LONG CHAIN QA: base limit, 20-tile chain, backtrack, duplicate rejection, score and clue");
    return 0;
}

#include "cjk_core.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The released order deliberately differs from numeric tile order, and one
 * spelling is repeated after the old Daily cap. Searching an arbitrary equal
 * index, or comparing little-endian bytes, must not change its original ID. */
static void lookupAndDaily(void){
    const CjWord words[]={
        {{0x0100,0x2000},2,"old","original"},
        {{0x00ff,0x2000},2,"first","low"},
        {{0x0100,0x2000,0x3000},3,"long","longer"},
        {{0x0100,0x2000},2,"new","duplicate"},
        {{0x0200,0x2000},2,"added","new spelling"}
    };
    const uint16_t order[]={1,0,3,2,4};
    CjLexicon indexed={words,5,order,5},linear={words,5,NULL,0};
    for(unsigned i=0;i<5;i++)
        assert(cjLookup(&indexed,words[i].text,words[i].len)==cjLookup(&linear,words[i].text,words[i].len));
    indexed.count=linear.count=3;
    assert(cjLookup(&indexed,words[3].text,2)==0);
    assert(cjLookup(&indexed,words[4].text,2)==-1);
    assert(cjLookup(&indexed,words[2].text,3)==2);
    for(unsigned seed=1;seed<=256;seed++){
        CjGame a,b;
        assert(cjStartMode(&a,&indexed,seed,CJ_FIRE_NORMAL,1,0));
        assert(cjStartMode(&b,&linear,seed,CJ_FIRE_NORMAL,1,0));
        a.lex=b.lex=NULL;
        assert(!memcmp(&a,&b,sizeof a));
    }
}

static void largeIndex(void){
    const unsigned n=32768;
    CjWord *words=calloc(n,sizeof *words);
    uint16_t *order=malloc(n*sizeof *order);
    assert(words&&order);
    for(unsigned i=0;i<n;i++){
        words[i].text[0]=(uint16_t)(0x1000+i/256);
        words[i].text[1]=(uint16_t)(0x4000+i%256);
        words[i].len=2;order[i]=(uint16_t)i;
    }
    CjLexicon lex={words,(uint16_t)n,order,(uint16_t)n};
    assert(cjLookup(&lex,words[n-1].text,2)==(int)n-1);
    assert(cjLookupComparisons<=17);
    const uint16_t absent[]={0xffff,0xffff};
    assert(cjLookup(&lex,absent,2)==-1);
    assert(cjLookupComparisons<=17);
    lex.count=252;
    assert(cjLookup(&lex,words[251].text,2)==251);
    assert(cjLookup(&lex,words[252].text,2)==-1);
    assert(cjLookupComparisons<=17);
    free(order);free(words);
}
int main(void){
    lookupAndDaily();largeIndex();
    puts("INDEX OK: numeric lower bound, earliest duplicates, Daily prefixes, 32768 words in <=17 comparisons");
    return 0;
}

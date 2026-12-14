#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const u8 *dict_bin,*variants_bin;
extern unsigned long dictLookupProbes;
static const u8 wide[21]={0,0,0,4,4,4,4,5,6,7,7,8,8,9,9,10,11,11,12,13,13};
static const u8 tight[21]={0,0,0,2,3,4,4,5,6,6,7,7,8,9,9,10,11,11,12,12,13};
static unsigned queries;

// Independent bit-by-bit fixture writer covers every supported record width.
static size_t fixture(u8 out[1024],const char *magic,char middle,unsigned tier){
    const u8 *width=!memcmp(magic,"WPC3",4)?tight:wide;
    memset(out,0,1024);memcpy(out,magic,4);
    size_t at=76;
    for(int n=3;n<=MAX_WORD;n++){
        out[4+4*(n-3)]=3;
        const char letters[3]={'a',middle,'z'};
        for(unsigned k=0;k<3;k++){
            unsigned letter=(unsigned)(letters[k]-'a');
            for(int i=0;i<n;i++)for(unsigned bit=0;bit<5;bit++)
                if(letter&(1u<<(4-bit))){
                    unsigned pos=5u*(unsigned)i+bit;
                    out[at+pos/8]|=(u8)(1u<<(7-pos%8));
                }
            out[at+width[n]-1]|=(u8)(k==1?tier-1:0);
            at+=width[n];
        }
    }
    return at;
}
static void word(char out[MAX_WORD+1],int n,char c){memset(out,c,(size_t)n);out[n]=0;}
static void cached(const char *key,int n,int tier,int (*lookup)(const char *,int)){
    unsigned long before=dictLookupProbes;
    assert(lookup(key,n)==tier);
    assert(dictLookupProbes>before);
    before=dictLookupProbes;
    char upper[MAX_WORD+1];
    for(int i=0;i<n;i++)upper[i]=(char)(key[i]-'a'+'A');
    upper[n]=0;
    // Emulate a held selection, including the render/debug/submit callers.
    for(unsigned i=0;i<120;i++){
        assert(lookup(i&1?upper:key,n)==tier);queries++;
    }
    assert(dictLookupProbes==before);
    // A bulk lookup neither consumes nor evicts the live selection cache.
    char other[MAX_WORD+1];word(other,n,'a');
    if(lookup==dictLookupCached){assert(dictLookup(other,n)>=0);}
    else {assert(dictSpelling(other,n)>=0);}
    assert(dictLookupProbes>before);before=dictLookupProbes;
    assert(lookup(key,n)==tier&&dictLookupProbes==before);
}
static u8 *load(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");assert(f);
    assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);
    u8 *p=malloc((size_t)n);assert(p);
    assert(fread(p,1,(size_t)n,f)==(size_t)n);assert(!fclose(f));
    *size=(size_t)n;return p;
}
int main(void){
    u8 base[1024],spelling[1024];char key[MAX_WORD+1];
    fixture(spelling,"WPV1",'m',1);variants_bin=spelling;
    for(unsigned compact=0;compact<2;compact++){
        const char *magic=compact?"WPC3":"WPD3";
        size_t bytes=fixture(base,magic,'m',2);dict_bin=base;dictInit();
        for(int n=3;n<=MAX_WORD;n++){
            word(key,n,'m');cached(key,n,2,dictLookupCached);
            // The spelling table must not inherit the dictionary's rare tier.
            cached(key,n,1,dictSpellingCached);
            word(key,n,'q');cached(key,n,0,dictLookupCached);
            word(key,n,'a');cached(key,n,1,dictLookupCached);
        }
        // Reload the same address with a different table, testing stale hits
        // and misses without relying on pointer identity for invalidation.
        word(key,7,'q');cached(key,7,0,dictLookupCached);
        bytes=fixture(base,magic,'q',1);
        assert(dictSetForLanguage(base,bytes,LANG_EN));
        cached(key,7,1,dictLookupCached);
        word(key,7,'m');cached(key,7,0,dictLookupCached);
        word(key,7,'q');assert(dictLookupCached(key,7)==1);
        assert(!dictSetForLanguage(base,bytes-1,LANG_EN));
        assert(dictLookupCached(key,7)==0);
        assert(!dictSetForLanguage(NULL,0,LANG_EN));
        assert(dictLookupCached(key,7)==0);
        assert(dictSetForLanguage(base,bytes,LANG_EN));
        cached(key,7,1,dictLookupCached);
        assert(dictLookupCached(NULL,7)==0&&dictLookupCached(key,2)==0);
        // dictInit must invalidate both tables, even at the same addresses.
        word(key,7,'m');assert(dictSpellingCached(key,7)==1);
        fixture(spelling,"WPV1",'m',2);dictInit();
        cached(key,7,2,dictSpellingCached);
        fixture(spelling,"WPV1",'m',1);
    }
    // Real dictionaries: sample all length buckets in all eleven locales.
    const char *codes[]={"en","es","fr","de","it","pt","nl","sv","pl","da","fi"};
    unsigned real=0;
    for(unsigned lang=0;lang<LANG_COUNT;lang++){
        char path[80];size_t bytes;
        if(!lang)strcpy(path,"data/dict.bin");
        else snprintf(path,sizeof path,"data/lang/%s/dict.bin",codes[lang]);
        u8 *data=load(path,&bytes);
        assert(dictSetForLanguage(data,bytes,(int)lang));
        for(int n=3;n<=MAX_WORD;n++)for(unsigned seed=0;seed<5;seed++){
            if(!dictSampleWord(n,seed*7919u,key))continue;
            int tier=dictLookupCached(key,n);assert(tier==1||tier==2);
            unsigned long before=dictLookupProbes;
            for(unsigned i=0;i<120;i++){assert(dictLookupCached(key,n)==tier);queries++;}
            assert(dictLookupProbes==before);real++;
        }
        assert(!dictSet(NULL,0));free(data);
    }
    printf("DICT CACHE QA: %u repeated validations with zero binary-search probes; %u real samples across 11 locales; exact tiers, WPD3/WPC3 widths, misses, case, spelling isolation and reloads\n",queries,real);
    return 0;
}

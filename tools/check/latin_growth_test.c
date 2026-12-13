// Exercise every real added path through the same streamed reader as the DS.
#include "game.h"
#include "dict_bin.h"
#include "pools_bin.h"
#include "variants_bin.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

// Count actual file seeks made by the same reader used on ARM9. The
// original reader made one seek per binary-search probe.
static unsigned long long seekCalls;
extern off_t __real_lseek(int fd,off_t off,int whence);
off_t __wrap_lseek(int fd,off_t off,int whence){
    seekCalls++;
    return __real_lseek(fd,off,whence);
}
static unsigned referenceProbes(u32 count,u32 index){
    u32 lo=0,hi=count;unsigned probes=0;
    while(lo<hi){
        u32 mid=lo+(hi-lo)/2;probes++;
        if(mid==index)return probes;
        if(mid<index)lo=mid+1;else hi=mid;
    }
    assert(0);return 0;
}

static const int widths[21] = {0,0,0,4,4,4,4,5,6,7,7,8,8,9,9,10,11,11,12,13,13};
static const char *codes[] = {"es","fr","de","it","pt","nl","sv","pl","da"};
static u32 le32(const u8 *p) { return p[0] | ((u32)p[1]<<8) | ((u32)p[2]<<16) | ((u32)p[3]<<24); }
static u8 *load(const char *path, size_t *size)
{
    FILE *f=fopen(path,"rb"); assert(f);
    assert(!fseek(f,0,SEEK_END)); long n=ftell(f); assert(n>0);
    rewind(f); u8 *p=malloc((size_t)n); assert(p);
    assert(fread(p,1,(size_t)n,f)==(size_t)n); fclose(f); *size=(size_t)n; return p;
}
static void decode(const u8 *p,int n,char *w)
{
    for(int i=0;i<n;i++) {
        unsigned c=0;
        for(int b=0;b<5;b++) { int at=i*5+b; c=(c<<1)|((p[at/8]>>(7-at%8))&1u); }
        assert(c<26); w[i]=(char)('a'+c);
    }
    w[n]=0;
}
static void samplePlay(const char *word)
{
    Game g={0}; g.state=ST_PLAY; g.shelf=1; g.mode=MODE_CLASSIC;
    g.heatThreshold=99; g.burnEvery=99; g.practice=true;
    strcpy(g.pass,"test"); g.passLen=4;
    for(int c=0;c<COLS;c++)for(int r=0;r<ROWS;r++) {
        g.cell[c][r].state=CELL_TILE;g.cell[c][r].letter=(u8)('a'-'a');
    }
    int len=(int)strlen(word);
    for(int r=0;r<len;r++) {
        g.cell[0][r].letter=(u8)(word[r]-'a');
        boardTryAddToChain(&g,0,r);
    }
    assert(g.chainLen==len);
    S.library=LIB_COMMON; assert(!boardChainScore(&g)&&!boardSubmit(&g));
    S.library=LIB_FULL; g.mode=MODE_DAILY; assert(!boardChainScore(&g)&&!boardSubmit(&g));
    g.mode=MODE_CLASSIC; g.training=true; assert(!boardChainScore(&g)&&!boardSubmit(&g));
    g.training=false;
    Game before=g; int score=boardChainScore(&g);
    assert(score>0 && score==boardChainScore(&g) && !memcmp(&before,&g,sizeof g));
    assert(boardSubmit(&g)==score&&g.turn==1&&g.lastWordTier==2&&g.rareWords==1&&g.ledgerN==1);
    assert(!strcmp(g.lastWord,word)&&g.score==score);
}
int main(int argc,char **argv)
{
    assert(argc==2);
    size_t n;dict_bin=load("data/dict.bin",&n);pools_bin=load("data/pools.bin",&n);
    variants_bin=load("data/variants.bin",&n); dictInit(); poolsInit();
    S.library=LIB_FULL;S.spelling=SPELL_BOTH;
    unsigned total=0;
    unsigned long long originalSeeks=0,actualSeeks=0;
    for(int lang=0;lang<9;lang++) {
        char path[4096];size_t nd,np,nl,ns;
        snprintf(path,sizeof path,"%s/%s/dict.bin",argv[1],codes[lang]);u8 *d=load(path,&nd);
        snprintf(path,sizeof path,"%s/%s/pools.bin",argv[1],codes[lang]);u8 *p=load(path,&np);
        snprintf(path,sizeof path,"%s/%s/letters.bin",argv[1],codes[lang]);u8 *l=load(path,&nl);
        assert(langApply(lang+1,d,nd,p,np,l,nl));
        snprintf(path,sizeof path,"%s/%s/supplement.bin",argv[1],codes[lang]);u8 *s=load(path,&ns);
        assert(dictExtraOpen(path));
        unsigned count=0;size_t off=76;char sample[21]={0};
        for(int len=3;len<=20;len++)for(u32 i=0;i<le32(s+4+4*(len-3));i++) {
            char word[21];decode(s+off,len,word);off+=widths[len];
            assert(!dictLookup(word,len));
            unsigned long long beforeSeek=seekCalls;
            assert(dictExtraLookup(word,len)==2);
            unsigned probes=referenceProbes(le32(s+4+4*(len-3)),i);
            unsigned long long actual=seekCalls-beforeSeek;
            assert(actual<=probes);
            originalSeeks+=probes;actualSeeks+=actual;
            if(i==0||i%997u==0){
                char picked[21];assert(dictExtraSampleWord(len,i,picked)&&!strcmp(word,picked));
                beforeSeek=seekCalls;
                assert(dictExtraLookup(picked,len)==2&&seekCalls==beforeSeek);
            }
            if (!sample[0] && len>=3 && len<=8 && !strchr(word,'q'))strcpy(sample,word);
            count++;
        }
        assert(off==ns&&count==100000&&sample[0]);
        char upper[21];strcpy(upper,sample);for(char *c=upper;*c;c++)*c=(char)(*c-32);
        assert(dictExtraLookup(upper,(int)strlen(upper))==2);
        assert(dictExtraLookup("a!a",3)==0&&dictExtraLookup(sample,2)==0&&dictExtraLookup(sample,21)==0);
        assert(dictExtraLookup("zzzzzzzzzzzzzzzzzzzz",20)==0);
        samplePlay(sample);
        // Save the real length count before deliberately corrupting header bytes.
        int sampleLen=(int)strlen(sample);
        u32 nwords=le32(s+4+4*(sampleLen-3));
        assert(nwords);
        // Truncation and a bogus count must fail closed and clear the last hit.
        char tmp[]="/tmp/wordpass-growth-XXXXXX";int fd=mkstemp(tmp);assert(fd>=0);
        assert(write(fd,s,75)==75);close(fd);
        assert(!dictExtraOpen(tmp)&&!dictExtraLookup(sample,(int)strlen(sample)));
        fd=open(tmp,O_WRONLY|O_TRUNC);assert(fd>=0);s[4]=s[5]=s[6]=s[7]=255;
        assert(write(fd,s,76)==76);close(fd);assert(!dictExtraOpen(tmp));unlink(tmp);
        assert(dictExtraOpen(path)&&dictExtraLookup(sample,(int)strlen(sample))==2);
        // Cold lookup immediately after sampling another length: keep the
        // original comparison path but avoid rereading the sampled record.
        assert(dictExtraOpen(path));
        u32 ordinal=nwords/2;
        char picked[21];assert(dictExtraSampleWord(sampleLen,ordinal,picked));
        unsigned long long beforeSeek=seekCalls;
        assert(dictExtraLookup(picked,sampleLen)==2&&seekCalls==beforeSeek);
        // Reopening invalidates the pinned record and block.
        assert(dictExtraOpen(path));
        beforeSeek=seekCalls;
        assert(dictExtraLookup(picked,sampleLen)==2&&seekCalls>beforeSeek);
        assert(langApply(0,NULL,0,NULL,0,NULL,0));
        assert(!dictExtraLookup(sample,(int)strlen(sample)));
        free(d);free(p);free(l);free(s);total+=count;
        printf("%s: %u exact lookups; rare Classic scoring, Daily/common/tutorial exclusion and lifecycle OK (%s)\n",codes[lang],count,sample);fflush(stdout);
    }
    assert(total==900000&&actualSeeks*10<originalSeeks*9);
    printf("LATIN GROWTH I/O QA: %llu actual seeks vs %llu original binary probes\n",actualSeeks,originalSeeks);
    printf("LATIN GROWTH OK: %u real new word paths\n",total);
    return 0;
}

// Validate the actual published packs and supplemental files, never synthetic
// vocabulary. Run both a cold Greek load and Greek after every other locale.
#include "cjk_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const unsigned totals[]={79244,79115,200000,26577,20392,20171,142135,200000};
static void check(const char *baseDir,const char *extraDir,unsigned locale,CjPack *p,CjStream *s){
    char base[512],extra[512];
    assert(snprintf(base,sizeof base,"%s/%u.bin",baseDir,locale)>0);
    assert(snprintf(extra,sizeof extra,"%s/%u.cjx",extraDir,locale)>0);
    if(!cjPackOpen(p,base,locale,32)){
        fprintf(stderr,"locale %u error %u phase %u item %u\n",locale,(unsigned)p->error,(unsigned)p->phase,p->item);
        assert(0);
    }
    assert(p->phase==CJ_LOAD_READY&&p->sourceStamp!=0);
    assert(cjStreamOpen(s,extra,p,p->sourceStamp,locale));
    assert(s->count+p->lex.count==totals[locale]);
    for(unsigned seed=0;seed<32;seed++){
        CjGame g;
        assert(cjStartMode(&g,&p->lex,seed,CJ_FIRE_NORMAL,1,0));
        assert(g.passLen>=2&&g.passLen<=CJ_MAX);
        assert(cjLookup(&p->lex,g.pass,g.passLen)>=0);
    }
    for(unsigned i=0;i<1024;i++){
        unsigned index=(i*2654435761u)%s->count;
        uint16_t key[CJ_STREAM_MAX];
        unsigned len=cjStreamKey(s,index,key);
        assert(len>=2&&len<=CJ_STREAM_MAX&&cjStreamFind(s,key,len)==(int)index);
        const char *reading,*meaning;
        assert(cjStreamText(s,index,&reading,&meaning)&&reading&&meaning&&*meaning);
    }
    unsigned lengths=0;
    for(unsigned len=2;len<=CJ_STREAM_MAX;len++){
        uint16_t key[CJ_STREAM_MAX];
        if(!s->lengthEnds[len][0]){
            assert(!s->lengthEnds[len][1]&&!cjStreamLengthKey(s,len,false,key));
            continue;
        }
        assert(s->lengthEnds[len][0]<=s->lengthEnds[len][1]);
        for(unsigned k=0;k<2;k++){
            assert(cjStreamLengthKey(s,len,k!=0,key)==len);
            assert(cjStreamFind(s,key,len)==(int)(s->lengthEnds[len][k]-1));
        }
        lengths++;
    }
    printf("REAL PACK %u: %u supplemental tile lengths indexed\n",locale,lengths);
    for(unsigned i=0;i<s->fenceCount;i++){
        unsigned index=(i+1)*s->fenceStep;
        for(unsigned j=index-1;j<=index+1&&j<s->count;j++){
            uint16_t key[CJ_STREAM_MAX];unsigned len=cjStreamKey(s,j,key);
            assert(len&&cjStreamFind(s,key,len)==(int)j);
        }
    }
    printf("REAL PACK %u: %u base + %lu supplement; load, deal, sampled keys, metadata and fence boundaries OK\n",locale,p->lex.count,(unsigned long)s->count);
    fflush(stdout);cjStreamClose(s);cjPackClose(p);
    assert(!p->file&&!p->data&&!p->lex.words&&!s->file);
}
int main(int argc,char **argv){
    assert(argc==3);
    CjPack p={0};CjStream s={0};
    check(argv[1],argv[2],7,&p,&s);
    for(unsigned locale=0;locale<8;locale++)check(argv[1],argv[2],locale,&p,&s);
    return 0;
}

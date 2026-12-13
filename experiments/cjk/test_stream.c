#include "cjk_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef CJ_STREAM_IO_TEST
static unsigned long long seekCalls;
extern int __real_fseek(FILE *,long,int);
int __wrap_fseek(FILE *f,long offset,int whence){
    seekCalls++;
    return __real_fseek(f,offset,whence);
}
static unsigned referenceProbes(const CjStream *s,unsigned index){
    if(index&&index%s->fenceStep==0&&index/s->fenceStep<=s->fenceCount)return 0;
    unsigned block=index/s->fenceStep;
    unsigned lo=block?block*s->fenceStep+1:0;
    unsigned hi=block<s->fenceCount?(block+1)*s->fenceStep:s->count;
    unsigned probes=0;
    while(lo<hi){
        unsigned mid=lo+(hi-lo)/2;probes++;
        if(mid==index)return probes;
        if(mid<index)lo=mid+1;else hi=mid;
    }
    assert(0);return 0;
}
#endif
static void path(char *out,const char *dir,const char *file){int n=snprintf(out,512,"%s/%s",dir,file);assert(n>0&&n<512);}
static uint32_t stamp(const char *p){FILE *f=fopen(p,"rb");assert(f);uint32_t h=2166136261u;int c;while((c=fgetc(f))!=EOF)h=(h^(unsigned)c)*16777619u;assert(!ferror(f));fclose(f);return h;}
int main(int argc,char **argv){
    assert(argc==2);char file[512];CjPack base={0};CjStream stream={0};
    path(file,argv[1],"base.bin");assert(cjPackOpen(&base,file,5,1));uint32_t sig=stamp(file);
    assert(base.sourceStamp==sig);
    path(file,argv[1],"extra.cjx");
    assert(cjStreamBegin(&stream,file,&base,sig,5));
    const uint16_t pendingKey[]={'a','a','a','a'};
    assert(!stream.file&&!stream.count&&cjStreamProgress(&stream)==0);
    assert(cjStreamAdvance(&stream,0)==CJ_STREAM_LOADING);
    assert(cjStreamAdvance(&stream,1)==CJ_STREAM_LOADING);
    uint16_t endpoint[CJ_STREAM_MAX];
    assert(!cjStreamLengthKey(&stream,4,false,endpoint));
    assert(cjStreamFind(&stream,pendingKey,4)==-1&&!stream.file);
    cjStreamClose(&stream);assert(!stream.load.file&&!stream.file);
    assert(cjStreamBegin(&stream,file,&base,sig,5));
    unsigned progress=0;int status;
    do{
        status=cjStreamAdvance(&stream,17);
        unsigned next=cjStreamProgress(&stream);assert(next>=progress);progress=next;
        if(status==CJ_STREAM_LOADING)assert(!stream.file&&!stream.count);
    }while(status==CJ_STREAM_LOADING);
    assert(status==CJ_STREAM_READY&&progress==100&&stream.count==100000);
    const char *r,*m;
    assert(stream.fenceStep==(100000+63)/64&&stream.fenceCount==63);
    assert(stream.lengthEnds[4][0]==1&&stream.lengthEnds[4][1]==100000);
    assert(cjStreamLengthKey(&stream,4,false,endpoint)==4&&cjStreamFind(&stream,endpoint,4)==0);
    assert(cjStreamLengthKey(&stream,4,true,endpoint)==4&&cjStreamFind(&stream,endpoint,4)==99999);
    assert(!cjStreamLengthKey(&stream,3,false,endpoint)&&!cjStreamLengthKey(&stream,21,false,endpoint));
    assert(!cjStreamLengthKey(&stream,4,false,NULL));
#ifdef CJ_STREAM_IO_TEST
    unsigned long long originalSeeks=0,actualSeeks=0;
#endif
    for(unsigned i=0;i<100000;i++){
        uint16_t key[4];unsigned v=i;
        for(int j=3;j>=0;j--){key[j]=(uint16_t)('a'+v%26);v/=26;}
#ifdef CJ_STREAM_IO_TEST
        unsigned long long beforeSeek=seekCalls;
#endif
        assert(cjStreamFind(&stream,key,4)==(int)i);
#ifdef CJ_STREAM_IO_TEST
        unsigned expected=referenceProbes(&stream,i);
        assert(seekCalls-beforeSeek<=expected);
        actualSeeks+=seekCalls-beforeSeek;originalSeeks+=expected;
#endif
        if(i%997==0||i==99999){assert(cjStreamText(&stream,i,&r,&m));assert(!*r&&!strcmp(m,"Synthetic fixture"));}
    }
#ifdef CJ_STREAM_IO_TEST
    assert(actualSeeks<originalSeeks);
    printf("CJX1 SEEK QA: %llu actual seeks vs %llu uncached probes\n",actualSeeks,originalSeeks);
    unsigned long long beforeSeek=seekCalls;
    stream.recordCount=0;
    assert(cjStreamKey(&stream,4,endpoint)==4&&seekCalls==beforeSeek+1);
    beforeSeek=seekCalls;
    for(unsigned i=5;i<8;i++)assert(cjStreamKey(&stream,i,endpoint)==4);
    assert(seekCalls==beforeSeek);
    // A definition read moves the FILE position but does not invalidate
    // the unrelated record block.
    assert(cjStreamText(&stream,6,&r,&m)&&!*r&&!strcmp(m,"Synthetic fixture"));
    beforeSeek=seekCalls;
    assert(cjStreamKey(&stream,4,endpoint)==4&&seekCalls==beforeSeek);
#endif
    const uint16_t missing[]={122,122,122,122},old[]={97,97};
    assert(cjStreamFind(&stream,missing,4)==-1&&cjStreamFind(&stream,old,2)==-1);
    assert(cjLookup(&base.lex,old,2)==0);
    assert(!cjStreamText(&stream,100000,&r,&m)&&!r&&!m);
    assert(!cjStreamOpen(&stream,file,&base,sig^1,5)&&!stream.file);
    const char *bad[]={"wrong-base.cjx","truncated.cjx","bad-checksum.cjx","duplicate.cjx","bad-offset.cjx"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){path(file,argv[1],bad[i]);assert(!cjStreamOpen(&stream,file,&base,sig,5)&&!stream.file);}
    // A bad checksum must never publish a usable dictionary, even after
    // many successful partial batches.
    path(file,argv[1],"bad-checksum.cjx");
    assert(cjStreamBegin(&stream,file,&base,sig,5));
    do{status=cjStreamAdvance(&stream,13);assert(!stream.file);}while(status==CJ_STREAM_LOADING);
    assert(status==CJ_STREAM_FAILED&&!stream.load.file&&!stream.count);
    path(file,argv[1],"long.cjx");
#ifdef WP_NATIVE_LONG_WORDS
    assert(cjStreamOpen(&stream,file,&base,sig,5)&&stream.width==20&&stream.count==3);
    uint16_t key20[21];
    for(unsigned i=0;i<20;i++)key20[i]=(uint16_t)(97+i);
    key20[20]=122;
    assert(cjStreamFind(&stream,key20,2)==0);
    assert(cjStreamFind(&stream,key20,6)==-1);
    assert(cjStreamFind(&stream,key20,7)==1);
    assert(cjStreamFind(&stream,key20,20)==2);
    assert(cjStreamLengthKey(&stream,2,false,endpoint)==2&&cjStreamFind(&stream,endpoint,2)==0);
    assert(cjStreamLengthKey(&stream,7,true,endpoint)==7&&cjStreamFind(&stream,endpoint,7)==1);
    assert(cjStreamLengthKey(&stream,20,false,endpoint)==20&&cjStreamFind(&stream,endpoint,20)==2);
    assert(!cjStreamLengthKey(&stream,19,false,endpoint));
    // Use the real mixed-width file with a deliberately reordered synthetic
    // base index: prefix-only matches are allowed; exact overlap is rejected.
    CjPack indexed=base;
    CjWord words[]={
        {{'a','c'},2,NULL,NULL},
        {{'a','a'},2,NULL,NULL},
        {{'a','b','c'},3,NULL,NULL}
    };
    const uint16_t order[]={1,2,0};
    indexed.lex=(CjLexicon){words,3,order,3};
    CjStream probe={0};
    assert(cjStreamOpen(&probe,file,&indexed,sig,5));
    cjStreamClose(&probe);
    words[2].len=2;words[2].text[2]=0; // exact "ab" overlaps the supplement
    assert(!cjStreamOpen(&probe,file,&indexed,sig,5)&&!probe.file);
    indexed.lex.order=NULL;indexed.lex.orderCount=0;
    assert(!cjStreamOpen(&probe,file,&indexed,sig,5)&&!probe.file);
    uint16_t sampled[CJ_STREAM_MAX];
    assert(cjStreamKey(&stream,2,sampled)==20&&!memcmp(sampled,key20,20*sizeof *sampled));
    assert(cjStreamKey(&stream,0,sampled)==2&&!memcmp(sampled,key20,2*sizeof *sampled));
    assert(!cjStreamKey(&stream,3,sampled));
    assert(cjStreamFind(&stream,key20,21)==-1);
    assert(cjStreamText(&stream,2,&r,&m)&&!*r&&!strcmp(m,"twenty fixture"));
    const char *badLong[]={"long-bad-offset.cjx","long-gap.cjx"};
    for(unsigned i=0;i<sizeof badLong/sizeof *badLong;i++){
        path(file,argv[1],badLong[i]);assert(!cjStreamOpen(&stream,file,&base,sig,5)&&!stream.file);
    }
    path(file,argv[1],"long-capacity.cjx");
    assert(cjStreamOpen(&stream,file,&base,sig,5)&&stream.count==200000);
    assert(stream.fenceStep==3125&&stream.fenceCount==63);
    assert(stream.lengthEnds[20][0]==1&&stream.lengthEnds[20][1]==200000);
    assert(cjStreamLengthKey(&stream,20,true,endpoint)==20&&cjStreamFind(&stream,endpoint,20)==199999);
    // All sparse boundaries and their neighbors must resolve to the original
    // ordinals. Exact fences require no file seek, even with a cold query cache.
    for(unsigned block=1;block<=stream.fenceCount;block++){
        unsigned id=block*stream.fenceStep;
        for(int delta=-1;delta<=1;delta++){
            unsigned ordinal=(unsigned)((int)id+delta),v=ordinal;
            for(int j=3;j>=0;j--){key20[j]=(uint16_t)('a'+v%26);v/=26;}
            for(unsigned j=4;j<20;j++)key20[j]=122;
            stream.queryValid=false;long position=ftell(stream.file);
            assert(position>=0&&cjStreamFind(&stream,key20,20)==(int)ordinal);
            if(delta==0)assert(ftell(stream.file)==position);
        }
    }
    const unsigned ids[]={0,65535,65536,131071,199999};
    for(unsigned i=0;i<sizeof ids/sizeof *ids;i++){
        unsigned v=ids[i];
        for(int j=3;j>=0;j--){key20[j]=(uint16_t)('a'+v%26);v/=26;}
        for(unsigned j=4;j<20;j++)key20[j]=122;
        assert(cjStreamFind(&stream,key20,20)==(int)ids[i]);
        assert(cjStreamFind(&stream,key20,19)==-1);
        assert(cjStreamText(&stream,ids[i],&r,&m)&&!*r&&!strcmp(m,"Synthetic capacity fixture"));
    }
    assert(!cjStreamText(&stream,200000,&r,&m)&&!r&&!m);
#ifdef CJ_STREAM_IO_TEST
    originalSeeks=actualSeeks=0;
    for(unsigned ordinal=0;ordinal<stream.count;ordinal++){
        unsigned v=ordinal;
        for(int j=3;j>=0;j--){key20[j]=(uint16_t)('a'+v%26);v/=26;}
        for(unsigned j=4;j<20;j++)key20[j]=122;
        unsigned long long prior=seekCalls;
        assert(cjStreamFind(&stream,key20,20)==(int)ordinal);
        unsigned expected=referenceProbes(&stream,ordinal);
        assert(seekCalls-prior<=expected);
        actualSeeks+=seekCalls-prior;originalSeeks+=expected;
    }
    assert(actualSeeks<originalSeeks);
    printf("CJX2 SEEK QA: %llu actual seeks vs %llu uncached probes across 200000 entries\n",actualSeeks,originalSeeks);
#endif
    puts("CJX2 QA: mixed lengths, 200000-record capacity, large ordinals and malformed offsets/padding");
#else
    assert(!cjStreamOpen(&stream,file,&base,sig,5)&&!stream.file);
#endif
    cjStreamClose(&stream);assert(!stream.fenceCount&&!stream.fenceStep&&!stream.queryValid&&!stream.recordCount);cjPackClose(&base);
    printf("CJX1 QA OK: 100000 exact disk lookups, >65535 indices, text and corruption checks; %zu-byte reader state (host ABI, excludes stdio)\n",sizeof stream);
    return 0;
}

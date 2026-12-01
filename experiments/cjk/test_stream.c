#include "cjk_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void path(char *out,const char *dir,const char *file){int n=snprintf(out,512,"%s/%s",dir,file);assert(n>0&&n<512);}
static uint32_t stamp(const char *p){FILE *f=fopen(p,"rb");assert(f);uint32_t h=2166136261u;int c;while((c=fgetc(f))!=EOF)h=(h^(unsigned)c)*16777619u;assert(!ferror(f));fclose(f);return h;}
int main(int argc,char **argv){
    assert(argc==2);char file[512];CjPack base={0};CjStream stream={0};
    path(file,argv[1],"base.bin");assert(cjPackOpen(&base,file,5,1));uint32_t sig=stamp(file);
    path(file,argv[1],"extra.cjx");assert(cjStreamOpen(&stream,file,&base,sig,5));assert(stream.count==100000);
    const char *r,*m;
    for(unsigned i=0;i<100000;i++){
        uint16_t key[4];unsigned v=i;
        for(int j=3;j>=0;j--){key[j]=(uint16_t)('a'+v%26);v/=26;}
        assert(cjStreamFind(&stream,key,4)==(int)i);
        if(i%997==0||i==99999){assert(cjStreamText(&stream,i,&r,&m));assert(!*r&&!strcmp(m,"Synthetic fixture"));}
    }
    const uint16_t missing[]={122,122,122,122},old[]={97,97};
    assert(cjStreamFind(&stream,missing,4)==-1&&cjStreamFind(&stream,old,2)==-1);
    assert(cjLookup(&base.lex,old,2)==0);
    assert(!cjStreamText(&stream,100000,&r,&m)&&!r&&!m);
    assert(!cjStreamOpen(&stream,file,&base,sig^1,5)&&!stream.file);
    const char *bad[]={"wrong-base.cjx","truncated.cjx","bad-checksum.cjx","duplicate.cjx","bad-offset.cjx"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){path(file,argv[1],bad[i]);assert(!cjStreamOpen(&stream,file,&base,sig,5)&&!stream.file);}
    cjStreamClose(&stream);cjPackClose(&base);
    printf("CJX1 QA OK: 100000 exact disk lookups, >65535 indices, text and corruption checks; %zu-byte reader state (host ABI, excludes stdio)\n",sizeof stream);
    return 0;
}

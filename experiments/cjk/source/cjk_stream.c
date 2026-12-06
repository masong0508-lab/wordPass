#include "cjk_stream.h"
#include <string.h>
#include <stdlib.h>

enum { HEAD=20, ENTRY_MAX=2*CJ_STREAM_MAX+8, MAX_COUNT=250000, MAX_SIZE=32*1024*1024 };
static unsigned r16(const unsigned char *p){return p[0]|((unsigned)p[1]<<8);}
static uint32_t r32(const unsigned char *p){return r16(p)|((uint32_t)r16(p+2)<<16);}
static uint32_t hash(uint32_t h,const unsigned char *p,size_t n){while(n--)h=(h^*p++)*16777619u;return h;}
static bool readAll(FILE *f,void *p,size_t n){return fread(p,1,n,f)==n;}
static bool glyph(const CjPack *base,unsigned cp){
    unsigned lo=0,hi=base->glyphCount;
    while(lo<hi){unsigned m=lo+(hi-lo)/2;if(base->glyphs[m].code<cp)lo=m+1;else hi=m;}
    if(lo==base->glyphCount||base->glyphs[lo].code!=cp)return false;
    for(unsigned y=0;y<16;y++)if(base->glyphs[lo].rows[y])return true;
    return false;
}
static bool tileOK(unsigned locale,unsigned cp){
    switch(locale){
    case 0:case 1:case 2:return cp>=0x3000&&!(cp>=0xd800&&cp<=0xdfff);
    case 3:return cp>=0xac00&&cp<=0xd7a3;
    case 4:return cp>=0xe000&&cp<0xf000;
    case 5:return cp>='a'&&cp<='z';
    case 6:return (cp>='a'&&cp<='z')||cp==0xe7||cp==0x11f||cp==0x131||cp==0xf6||cp==0x15f||cp==0xfc||cp==0xe2||cp==0xee||cp==0xfb;
    case 7:return cp>=0x370&&cp<=0x3ff;
    default:return false;
    }
}
static int keyCompare(const uint16_t *a,const uint16_t *b,unsigned width){
    for(unsigned i=0;i<width;i++)if(a[i]!=b[i])return a[i]<b[i]?-1:1;
    return 0;
}
static int compare(const unsigned char *a,const uint16_t *b,unsigned width){
    for(unsigned i=0;i<width;i++){
        unsigned c=r16(a+2*i);if(c!=b[i])return c<b[i]?-1:1;
    }
    return 0;
}
void cjStreamClose(CjStream *s){if(s->file)fclose(s->file);memset(s,0,sizeof *s);}
bool cjStreamOpen(CjStream *s,const char *path,const CjPack *base,uint32_t stamp,unsigned locale){
    cjStreamClose(s);
    if(!base||!base->lex.words||!base->glyphs||locale>7)return false;
    FILE *f=s->file=fopen(path,"rb");if(!f)return false;
    unsigned char raw[ENTRY_MAX],fallback[960];
    unsigned char *scratch=NULL,*chunk=fallback;
    size_t capacity=sizeof fallback;
    if(fseek(f,0,SEEK_END))goto fail;
    long size=ftell(f);
    if(size<HEAD||size>MAX_SIZE||fseek(f,0,SEEK_SET)||!readAll(f,raw,HEAD))goto fail;
    uint32_t n=r32(raw+4),text=r32(raw+12),expected=r32(raw+16);
    unsigned width=0;
    if(!memcmp(raw,"CJX1",4))width=CJ_MAX;
#ifdef WP_NATIVE_LONG_WORDS
    else if(!memcmp(raw,"CJX2",4))width=CJ_STREAM_MAX;
#endif
    unsigned fields=2*width,stride=fields+8;
    if(!width||r32(raw+8)!=stamp||!n||n>MAX_COUNT||!text||
       text>MAX_SIZE||HEAD+stride*n+text!=(uint32_t)size)goto fail;
    // A multiple of both on-disk record widths (20/48). Keep the
    // small stack buffer as a fallback when the DS heap is tight.
    scratch=malloc(7680);
    if(scratch){chunk=scratch;capacity=7680;}
    uint32_t h=2166136261u,at=0;
    uint16_t prev[CJ_STREAM_MAX]={0},validated[128]={0};
    unsigned step=(n+CJ_STREAM_FENCES-1)/CJ_STREAM_FENCES,nextFence=step;
    s->fenceStep=step;
    unsigned batch=0,offset=0,baseCursor=0;
    // Both the supplement and the validated base index are sorted by tile
    // sequence. Merge their short keys once instead of binary-searching
    // the whole base for every record. Legacy unindexed packs still use
    // the exact original lookup.
    bool indexed=base->lex.order&&base->lex.orderCount==base->lex.count;
    for(uint32_t i=0;i<n;i++){
        if(!batch){
            batch=(unsigned)(n-i);
            if(batch>capacity/stride)batch=(unsigned)(capacity/stride);
            unsigned bytes=batch*stride;
            if(!readAll(f,chunk,bytes))goto fail;
            h=hash(h,chunk,bytes);offset=0;
        }
        memcpy(raw,chunk+offset,stride);offset+=stride;batch--;
        if(i&&compare(raw,prev,width)<=0)goto fail;
        unsigned len=0;
        for(unsigned j=0;j<width;j++){
            unsigned cp=r16(raw+2*j);prev[j]=(uint16_t)cp;
            if(cp){
                if(j!=len)goto fail;
                unsigned slot=cp&127u;
                if(validated[slot]!=cp){
                    if(!tileOK(locale,cp)||!glyph(base,cp))goto fail;
                    validated[slot]=(uint16_t)cp;
                }
                len++;
            }
        }
        if(len<2)goto fail;
        if(len<=CJ_MAX){
            if(indexed){
                while(baseCursor<base->lex.orderCount){
                    unsigned id=base->lex.order[baseCursor];
                    if(id>=base->lex.count)goto fail;
                    const CjWord *word=&base->lex.words[id];
                    if(word->len<2||word->len>CJ_MAX)goto fail;
                    unsigned common=word->len<len?word->len:len;
                    int cmp=keyCompare(word->text,prev,common);
                    if(!cmp)cmp=(int)word->len-(int)len;
                    if(cmp==0)goto fail;
                    if(cmp>0)break;
                    baseCursor++;
                }
            }else if(cjLookup(&base->lex,prev,(int)len)>=0)goto fail;
        }
        if(i==nextFence){
            if(s->fenceCount>=CJ_STREAM_FENCES)goto fail;
            memcpy(s->fences[s->fenceCount++],prev,sizeof prev);
            nextFence+=step;
        }
        unsigned bytes=r16(raw+fields+4);
        if(r32(raw+fields)!=at||r16(raw+fields+6)||bytes<3||bytes>sizeof s->cache||bytes>text-at)goto fail;
        at+=bytes;
    }
    if(at!=text)goto fail;
    while(at){size_t bytes=at<capacity?at:capacity;if(!readAll(f,chunk,bytes))goto fail;h=hash(h,chunk,bytes);at-=bytes;}
    if(h!=expected||fgetc(f)!=EOF||ferror(f))goto fail;
    s->base=base;s->count=n;s->width=width;s->textStart=HEAD+stride*n;s->textBytes=text;s->textIndex=n;free(scratch);return true;
fail:
    free(scratch);cjStreamClose(s);return false;
}
bool cjStreamOpenMatching(CjStream *s,const char *path,const CjPack *base,const char *basePath,unsigned locale){
    cjStreamClose(s);
    FILE *probe=fopen(path,"rb");if(!probe)return false;fclose(probe);
    FILE *f=fopen(basePath,"rb");if(!f)return false;
    unsigned char chunk[512];size_t n,total=0;uint32_t h=2166136261u;
    while((n=fread(chunk,1,sizeof chunk,f))){
        total+=n;if(total>4*1024*1024){fclose(f);return false;}
        h=hash(h,chunk,n);
    }
    bool ok=!ferror(f);fclose(f);
    return ok&&cjStreamOpen(s,path,base,h,locale);
}
static bool entry(CjStream *s,unsigned index,unsigned char *raw){
    unsigned stride=2*s->width+8;
    return s->file&&index<s->count&&!fseek(s->file,(long)(HEAD+stride*index),SEEK_SET)&&readAll(s->file,raw,stride);
}
unsigned cjStreamKey(CjStream *s,unsigned index,uint16_t out[CJ_STREAM_MAX]){
    if(!s||!out||!s->file||s->width>CJ_STREAM_MAX||s->width<2)return 0;
    unsigned char raw[ENTRY_MAX];if(!entry(s,index,raw))return 0;
    unsigned n=0;bool padding=false;
    for(unsigned i=0;i<s->width;i++){
        unsigned cp=r16(raw+2*i);
        if(!cp){padding=true;continue;}
        if(padding)return 0;
        out[n++]=(uint16_t)cp;
    }
    return n>=2?n:0;
}
int cjStreamFind(CjStream *s,const uint16_t *tiles,unsigned len){
    if(!s->file||!tiles||len<2||len>s->width)return -1;
    uint16_t key[CJ_STREAM_MAX]={0};
    for(unsigned i=0;i<len;i++){if(!tiles[i])return -1;key[i]=tiles[i];}
    if(s->queryValid&&!memcmp(s->query,key,sizeof key))return s->queryResult;
    s->queryValid=false;
    // Locate the one possible interval using the validated RAM checkpoints.
    // Equality at a fence is already an exact match and needs no disk read.
    unsigned fl=0,fh=s->fenceCount;
    int result=-1;
    while(fl<fh){
        unsigned m=fl+(fh-fl)/2;int cmp=keyCompare(s->fences[m],key,s->width);
        if(!cmp){result=(int)((m+1)*s->fenceStep);break;}
        if(cmp<0)fl=m+1;else fh=m;
    }
    unsigned lo=fl?fl*s->fenceStep+1:0,hi=fl<s->fenceCount?(fl+1)*s->fenceStep:s->count;
    unsigned char raw[ENTRY_MAX];
    while(result<0&&lo<hi){
        unsigned m=lo+(hi-lo)/2;if(!entry(s,m,raw))return -1;
        int cmp=compare(raw,key,s->width);if(!cmp){result=(int)m;break;}
        if(cmp<0)lo=m+1;else hi=m;
    }
    memcpy(s->query,key,sizeof key);s->queryResult=result;s->queryValid=true;
    return result;
}
int cjStreamLookup(void *context,const uint16_t *tiles,unsigned len){
    return context?cjStreamFind((CjStream *)context,tiles,len):-1;
}
static bool readingOK(const CjPack *base,const unsigned char *p,const unsigned char *end){
    while(p<end){
        unsigned cp=*p++,n,min;
        if(cp<128){if(cp<32||cp>126)return false;continue;}
        if(cp>=0xc2&&cp<=0xdf){cp&=31;n=1;min=160;}
        else if(cp>=0xe0&&cp<=0xef){cp&=15;n=2;min=0x800;}
        else return false;
        if((size_t)(end-p)<n)return false;
        while(n--){if((*p&0xc0)!=0x80)return false;cp=(cp<<6)|(*p++&63);}
        if(cp<min||(cp>=0xd800&&cp<=0xdfff)||!glyph(base,cp))return false;
    }
    return true;
}
bool cjStreamText(CjStream *s,unsigned index,const char **reading,const char **meaning){
    *reading=*meaning=NULL;
    if(!s->file||index>=s->count)return false;
    if(index==s->textIndex&&s->meaningOffset){
        *reading=(const char *)s->cache;*meaning=(const char *)s->cache+s->meaningOffset;return true;
    }
    s->textIndex=index;s->meaningOffset=0;
    unsigned char raw[ENTRY_MAX];if(!entry(s,index,raw))return false;
    unsigned fields=2*s->width;
    uint32_t off=r32(raw+fields);unsigned n=r16(raw+fields+4);
    if(n<3||n>sizeof s->cache||off>s->textBytes||n>s->textBytes-off||
       fseek(s->file,(long)(s->textStart+off),SEEK_SET)||!readAll(s->file,s->cache,n))return false;
    unsigned char *p=s->cache,*sep=memchr(p,0,n),*end=p+n-1;
    if(!sep||sep-p>63||end<=sep+1||end-sep-1>255||*end||!readingOK(s->base,p,sep))return false;
    for(unsigned char *q=sep+1;q<end;q++)if(*q<32||*q>126)return false;
    s->meaningOffset=(unsigned)(sep+1-p);
    *reading=(const char *)p;*meaning=(const char *)sep+1;return true;
}

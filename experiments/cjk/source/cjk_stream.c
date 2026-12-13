#include "cjk_stream.h"
#include <string.h>

enum { HEAD=20, ENTRY_MAX=2*CJ_STREAM_MAX+8, MAX_COUNT=250000, MAX_SIZE=32*1024*1024,
       RECORD_BLOCK=4 };
_Static_assert(RECORD_BLOCK*ENTRY_MAX<=sizeof(((CjStreamLoad *)0)->entries),"record cache capacity");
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
void cjStreamClose(CjStream *s){
    if(s->file)fclose(s->file);
    if(s->load.file)fclose(s->load.file);
    memset(s,0,sizeof *s);
}
bool cjStreamBegin(CjStream *s,const char *path,const CjPack *base,uint32_t stamp,unsigned locale){
    cjStreamClose(s);
    if(!base||!base->lex.words||!base->glyphs||locale>7)return false;
    CjStreamLoad *l=&s->load;
    FILE *f=l->file=fopen(path,"rb");if(!f)return false;
    unsigned char raw[HEAD];
    if(fseek(f,0,SEEK_END))goto fail;
    long size=ftell(f);
    if(size<HEAD||size>MAX_SIZE||fseek(f,0,SEEK_SET)||!readAll(f,raw,HEAD))goto fail;
    uint32_t n=r32(raw+4),text=r32(raw+12),expected=r32(raw+16);
    unsigned width=0;
    if(!memcmp(raw,"CJX1",4))width=CJ_MAX;
#ifdef WP_NATIVE_LONG_WORDS
    else if(!memcmp(raw,"CJX2",4))width=CJ_STREAM_MAX;
#endif
    unsigned stride=2*width+8;
    if(!width||r32(raw+8)!=stamp||!n||n>MAX_COUNT||!text||
       text>MAX_SIZE||HEAD+stride*n+text!=(uint32_t)size)goto fail;
    s->base=base;
    l->count=n;l->text=l->textLeft=text;l->expected=expected;
    l->hash=2166136261u;l->width=width;l->locale=locale;
    s->fenceStep=(n+CJ_STREAM_FENCES-1)/CJ_STREAM_FENCES;
    l->nextFence=s->fenceStep;
    l->indexed=base->lex.order&&base->lex.orderCount==base->lex.count;
    return true;
fail:
    cjStreamClose(s);return false;
}
unsigned cjStreamProgress(const CjStream *s){
    if(s->file)return 100;
    const CjStreamLoad *l=&s->load;
    if(!l->file)return 0;
    uint32_t stride=2*l->width+8,total=l->count*stride+l->text;
    uint32_t done=l->index*stride+l->text-l->textLeft;
    unsigned percent=(unsigned)(100u*done/total);
    return percent<100?percent:99;
}
int cjStreamAdvance(CjStream *s,unsigned batches){
    CjStreamLoad *l=&s->load;
    if(!l->file)return s->file?CJ_STREAM_READY:CJ_STREAM_FAILED;
    FILE *f=l->file;
    const CjPack *base=s->base;
    unsigned char chunk[960];
    unsigned width=l->width,fields=2*width,stride=fields+8;
    while(batches--){
        if(l->index<l->count){
            unsigned batch=(unsigned)(l->count-l->index);
            if(batch>sizeof chunk/stride)batch=sizeof chunk/stride;
            unsigned bytes=batch*stride;
            if(!readAll(f,chunk,bytes))goto fail;
            l->hash=hash(l->hash,chunk,bytes);
            for(unsigned k=0;k<batch;k++,l->index++){
                const unsigned char *raw=chunk+k*stride;
                unsigned len=0;int cmp=0;
                // Decode and compare the sorted key in one pass; the old
                // validator decoded every key twice and copied every record.
                for(unsigned j=0;j<width;j++){
                    unsigned cp=r16(raw+2*j);
                    if(!cmp&&cp!=l->prev[j])cmp=cp<l->prev[j]?-1:1;
                    l->prev[j]=(uint16_t)cp;
                    if(cp){
                        if(j!=len)goto fail;
                        unsigned slot=cp&127u;
                        if(l->validated[slot]!=cp){
                            if(!tileOK(l->locale,cp)||!glyph(base,cp))goto fail;
                            l->validated[slot]=(uint16_t)cp;
                        }
                        len++;
                    }
                }
                if((l->index&&cmp<=0)||len<2)goto fail;
                if(len<=CJ_MAX){
                    if(l->indexed){
                        while(l->baseCursor<base->lex.orderCount){
                            unsigned id=base->lex.order[l->baseCursor];
                            if(id>=base->lex.count)goto fail;
                            const CjWord *word=&base->lex.words[id];
                            if(word->len<2||word->len>CJ_MAX)goto fail;
                            unsigned common=word->len<len?word->len:len;
                            int order=keyCompare(word->text,l->prev,common);
                            if(!order)order=(int)word->len-(int)len;
                            if(!order)goto fail;
                            if(order>0)break;
                            l->baseCursor++;
                        }
                    }else if(cjLookup(&base->lex,l->prev,(int)len)>=0)goto fail;
                }
                if(l->index==l->nextFence){
                    if(s->fenceCount>=CJ_STREAM_FENCES)goto fail;
                    memcpy(s->fences[s->fenceCount++],l->prev,sizeof l->prev);
                    l->nextFence+=s->fenceStep;
                }
                unsigned length=r16(raw+fields+4);
                if(r32(raw+fields)!=l->at||r16(raw+fields+6)||length<3||
                   length>sizeof s->cache||length>l->text-l->at)goto fail;
                l->at+=length;
                // Retain two compact representatives for every length.
                // These ordinals are not exposed before checksum validation.
                uint32_t ordinal=l->index+1;
                if(!s->lengthEnds[len][0])s->lengthEnds[len][0]=ordinal;
                s->lengthEnds[len][1]=ordinal;
            }
            if(l->index==l->count&&l->at!=l->text)goto fail;
        }else if(l->textLeft){
            size_t bytes=l->textLeft<sizeof chunk?l->textLeft:sizeof chunk;
            if(!readAll(f,chunk,bytes))goto fail;
            l->hash=hash(l->hash,chunk,bytes);l->textLeft-=(uint32_t)bytes;
        }else break;
    }
    if(l->index<l->count||l->textLeft)return CJ_STREAM_LOADING;
    if(l->hash!=l->expected||fgetc(f)!=EOF||ferror(f))goto fail;
    s->count=l->count;s->width=l->width;
    s->textStart=HEAD+stride*l->count;s->textBytes=l->text;s->textIndex=l->count;
    s->file=f;l->file=NULL;memset(l,0,sizeof *l);
    return CJ_STREAM_READY;
fail:
    cjStreamClose(s);return CJ_STREAM_FAILED;
}
bool cjStreamOpen(CjStream *s,const char *path,const CjPack *base,uint32_t stamp,unsigned locale){
    if(!cjStreamBegin(s,path,base,stamp,locale))return false;
    int result;
    do{result=cjStreamAdvance(s,64);}while(result==CJ_STREAM_LOADING);
    return result==CJ_STREAM_READY;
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
// A complete, immutable validated stream can share its retired glyph
// scratch with a four-record read cache. Keep the original binary
// comparisons and ordinals; a block hit simply avoids a redundant seek.
// This never overlaps an incremental validation pass (file is NULL then).
static const unsigned char *entry(CjStream *s,unsigned index){
    if(!s||!s->file||s->load.file||index>=s->count||
       (s->width!=CJ_MAX&&s->width!=CJ_STREAM_MAX))return NULL;
    unsigned stride=2*s->width+8;
    if(index<s->recordFirst||index-s->recordFirst>=s->recordCount){
        unsigned first=index&~(unsigned)(RECORD_BLOCK-1);
        unsigned count=s->count-first;
        if(count>RECORD_BLOCK)count=RECORD_BLOCK;
        s->recordCount=0; // never expose a partial read
        if(fseek(s->file,(long)(HEAD+stride*first),SEEK_SET)||
           !readAll(s->file,s->load.entries,stride*count))return NULL;
        s->recordFirst=first;s->recordCount=count;
    }
    return s->load.entries+stride*(index-s->recordFirst);
}
unsigned cjStreamKey(CjStream *s,unsigned index,uint16_t out[CJ_STREAM_MAX]){
    if(!s||!out||!s->file||s->width>CJ_STREAM_MAX||s->width<2)return 0;
    const unsigned char *raw=entry(s,index);if(!raw)return 0;
    unsigned n=0;bool padding=false;
    for(unsigned i=0;i<s->width;i++){
        unsigned cp=r16(raw+2*i);
        if(!cp){padding=true;continue;}
        if(padding)return 0;
        out[n++]=(uint16_t)cp;
    }
    return n>=2?n:0;
}
unsigned cjStreamLengthKey(CjStream *s,unsigned len,bool last,uint16_t out[CJ_STREAM_MAX]){
    if(!s||!s->file||!out||len<2||len>CJ_STREAM_MAX||len>s->width)return 0;
    uint32_t ordinal=s->lengthEnds[len][last?1:0];
    if(!ordinal||ordinal>s->count)return 0;
    return cjStreamKey(s,ordinal-1,out)==len?len:0;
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
    while(result<0&&lo<hi){
        unsigned m=lo+(hi-lo)/2;
        const unsigned char *raw=entry(s,m);if(!raw)return -1;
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
    const unsigned char *raw=entry(s,index);if(!raw)return false;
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

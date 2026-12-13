#ifndef WORDPASS_LONG_GROWTH_READER_H
#define WORDPASS_LONG_GROWTH_READER_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
/* WLG1: 12 little-endian locale range endpoints, then uint16 text offsets.
 * Only emitted by the validated build-time staging step. */
enum { WLG_LOCALES=11, WLG_HEADER=28 };
static inline unsigned wlg16(const unsigned char *p){return p[0]|((unsigned)p[1]<<8);}
static inline const char *wlgAt(const unsigned char *data,size_t bytes,unsigned locale,unsigned index){
    if(!data||bytes<WLG_HEADER||memcmp(data,"WLG1",4)||locale>=WLG_LOCALES)return NULL;
    unsigned first=wlg16(data+4+2*locale),last=wlg16(data+6+2*locale);
    unsigned total=wlg16(data+4+2*WLG_LOCALES);
    if(last<first||last>total||index>=last-first)return NULL;
    size_t textStart=WLG_HEADER+2u*total;
    size_t slot=WLG_HEADER+2u*(first+index);
    if(textStart>bytes||slot+2>textStart)return NULL;
    unsigned pos=wlg16(data+slot);
    if(pos<textStart||pos>=bytes)return NULL;
    // Scan at most 65 bytes, even for a malformed unterminated record.
    size_t available=bytes-pos;
    const unsigned char *end=memchr(data+pos,0,available<65?available:65);
    if(!end||end-(data+pos)<21)return NULL;
    return (const char *)data+pos;
}
static inline uint32_t wlgChecksum(const unsigned char *data,size_t bytes){
    uint32_t h=2166136261u;
    for(size_t i=0;i<bytes;i++)h=(h^data[i])*16777619u;
    return h;
}
// Validate a complete locale-only image before it is published.
static inline bool wlgValidate(const unsigned char *data,size_t bytes,unsigned locale){
    if(!data||bytes<WLG_HEADER||memcmp(data,"WLG1",4)||locale>=WLG_LOCALES)return false;
    unsigned total=wlg16(data+26);
    if(!total||total>64)return false;
    for(unsigned i=0;i<=WLG_LOCALES;i++)
        if(wlg16(data+4+2*i)!=(i<=locale?0:total))return false;
    size_t next=WLG_HEADER+2u*total;
    const char *prev=NULL;
    for(unsigned i=0;i<total;i++){
        const char *word=wlgAt(data,bytes,locale,i);
        if(!word||(size_t)((const unsigned char *)word-data)!=next||
           (prev&&strcmp(prev,word)>=0))return false;
        size_t len=strlen(word);
        for(size_t j=0;j<len;j++)if(word[j]<'a'||word[j]>'z')return false;
        next+=len+1;prev=word;
    }
    return next==bytes;
}
static inline int wlgLookup(const unsigned char *data,size_t bytes,unsigned locale,const char *word){
    if(!data||bytes<WLG_HEADER||memcmp(data,"WLG1",4)||locale>=WLG_LOCALES||!word)return 0;
    unsigned first=wlg16(data+4+2*locale),last=wlg16(data+6+2*locale);
    if(last<first||last>wlg16(data+4+2*WLG_LOCALES))return 0;
    unsigned lo=0,hi=last-first;
    while(lo<hi){
        unsigned mid=lo+(hi-lo)/2;
        const char *entry=wlgAt(data,bytes,locale,mid);
        if(!entry)return 0;
        int cmp=strcmp(word,entry);
        if(!cmp)return 2;
        if(cmp<0)hi=mid;else lo=mid+1;
    }
    return 0;
}
#endif

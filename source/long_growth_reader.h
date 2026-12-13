#ifndef WORDPASS_LONG_GROWTH_READER_H
#define WORDPASS_LONG_GROWTH_READER_H
#include <stddef.h>
#include <string.h>
/* WLG1: 12 little-endian locale range endpoints, then uint16 text offsets.
 * Only emitted by the validated build-time staging step. */
enum { WLG_LOCALES=11, WLG_HEADER=28 };
static inline unsigned wlg16(const unsigned char *p){return p[0]|((unsigned)p[1]<<8);}
static inline const char *wlgAt(const unsigned char *data,size_t bytes,unsigned locale,unsigned index){
    if(!data||bytes<WLG_HEADER||memcmp(data,"WLG1",4)||locale>=WLG_LOCALES)return NULL;
    unsigned first=wlg16(data+4+2*locale),last=wlg16(data+6+2*locale);
    if(last<first||index>=last-first)return NULL;
    size_t slot=WLG_HEADER+2u*(first+index);
    if(slot+2>bytes)return NULL;
    unsigned pos=wlg16(data+slot);
    if(pos<slot+2||pos>=bytes||!memchr(data+pos,0,bytes-pos))return NULL;
    return (const char *)data+pos;
}
static inline int wlgLookup(const unsigned char *data,size_t bytes,unsigned locale,const char *word){
    if(!data||bytes<WLG_HEADER||memcmp(data,"WLG1",4)||locale>=WLG_LOCALES||!word)return 0;
    unsigned first=wlg16(data+4+2*locale),last=wlg16(data+6+2*locale);
    if(last<first)return 0;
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

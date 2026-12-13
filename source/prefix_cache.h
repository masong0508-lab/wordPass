#ifndef WORDPASS_PREFIX_CACHE_H
#define WORDPASS_PREFIX_CACHE_H
#include <stdint.h>
#include <stdbool.h>
enum { WP_SHORT_PREFIX_SLOTS=64 };
typedef struct { uint32_t entry[WP_SHORT_PREFIX_SLOTS]; } WpShortPrefixCache;
// Exact packing: three 5-bit letters, 2-bit prefix length, two 5-bit
// word-length bounds. Top two bits are reserved for the cached answer.
static inline uint32_t wpShortPrefixKey(const char *word,int n,int low,int high){
    if(!word||n<1||n>3||low<3||low<n||high<low||high>20)return 0;
    uint32_t key=(uint32_t)n<<15|(uint32_t)low<<17|(uint32_t)high<<22;
    for(int i=0;i<n;i++){
        unsigned ch=(unsigned char)word[i]|32u;
        if(ch<'a'||ch>'z')return 0;
        key|=(uint32_t)(ch-'a')<<(5*i);
    }
    return key;
}
static inline unsigned wpShortPrefixSlot(uint32_t key){
    return (key*UINT32_C(2654435761))>>26;
}
static inline int wpShortPrefixGet(const WpShortPrefixCache *c,uint32_t key){
    if(!key)return -1;
    uint32_t entry=c->entry[wpShortPrefixSlot(key)];
    if((entry&UINT32_C(0x3fffffff))!=key)return -1;
    return (entry>>30)==2?1:(entry>>30)==1?0:-1;
}
static inline void wpShortPrefixPut(WpShortPrefixCache *c,uint32_t key,bool found){
    if(key)c->entry[wpShortPrefixSlot(key)]=key|(found?UINT32_C(0x80000000):UINT32_C(0x40000000));
}
#endif

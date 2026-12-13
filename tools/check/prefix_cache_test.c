#include "prefix_cache.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    WpShortPrefixCache c={0};
    char w[4]={0};unsigned cases=0;
    // Verify the key's exact fields, negative cache results, replacement
    // and uppercase normalization for every short spelling and length range.
    for(int n=1;n<=3;n++){
        unsigned total=n==1?26u:n==2?676u:17576u;
        for(unsigned id=0;id<total;id++){
            unsigned x=id;
            for(int j=0;j<n;j++){w[j]=(char)('a'+x%26);x/=26;}
            w[n]=0;
            for(int lo=3;lo<=20;lo++)for(int hi=lo;hi<=20;hi++){
                uint32_t key=wpShortPrefixKey(w,n,lo,hi);
                assert(key&&((key>>15)&3u)==(unsigned)n);
                assert(((key>>17)&31u)==(unsigned)lo&&((key>>22)&31u)==(unsigned)hi);
                for(int j=0;j<n;j++)assert(((key>>(5*j))&31u)==(unsigned)(w[j]-'a'));
                bool value=(id+(unsigned)lo+(unsigned)hi)%2!=0;
                wpShortPrefixPut(&c,key,value);
                assert(wpShortPrefixGet(&c,key)==(int)value);
                cases++;
            }
        }
    }
    uint32_t a=wpShortPrefixKey("abc",3,3,8),b=0;
    for(unsigned i=0;i<17576&&!b;i++){
        unsigned x=i;
        for(int j=0;j<3;j++){w[j]=(char)('a'+x%26);x/=26;}
        uint32_t candidate=wpShortPrefixKey(w,3,3,8);
        if(candidate!=a&&wpShortPrefixSlot(candidate)==wpShortPrefixSlot(a))b=candidate;
    }
    assert(a&&b);
    wpShortPrefixPut(&c,a,true);assert(wpShortPrefixGet(&c,a)==1);
    wpShortPrefixPut(&c,b,false);assert(wpShortPrefixGet(&c,b)==0&&wpShortPrefixGet(&c,a)==-1);
    assert(a==wpShortPrefixKey("ABC",3,3,8));
    assert(!wpShortPrefixKey("a!",2,3,8)&&!wpShortPrefixKey("abcd",4,4,8));
    assert(!wpShortPrefixKey("abc",3,3,21)&&!wpShortPrefixKey("abc",3,8,3));
    printf("PREFIX CACHE QA: %u exact keys, range isolation and collision replacement\n",cases);
    return 0;
}

#include "music_mix.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned gain=MM_UNITY;
    for(int i=0;i<4;i++)gain=mmApproach(gain,mmTarget(4,0,false));
    assert(gain==144&&mmMelody(80,gain,true)==45);
    assert(mmMelody(80,gain,false)==62);
    for(int i=0;i<10;i++)gain=mmApproach(gain,MM_UNITY);
    assert(gain==MM_UNITY&&mmMelody(80,gain,true)==80);
    assert(mmTarget(1,0,false)==MM_UNITY&&mmTarget(0,3,false)==176);
    assert(mmTarget(0,0,true)==208&&mmTarget(3,4,true)==176);
    // FAIL_SCORCH: protect the hook stab, alarm, chime and crack while
    // leftover accompaniment releases. Preserve the exact onset levels.
    unsigned sting[MM_VOICES]={80,96,64,60,70,80,48,110};
    unsigned stingMask=(1u<<0)|(1u<<4)|(1u<<5)|(1u<<7);
    mmHeadroom(sting,stingMask);
    assert(sting[0]==80&&sting[4]==70&&sting[5]==80&&sting[7]==110);
    unsigned cases=0;uint32_t rng=1;
    for(unsigned n=0;n<100000;n++){
        unsigned a[MM_VOICES],b[MM_VOICES],total=0,front=0;
        unsigned mask=(1u<<4)|(1u<<5)|((n&1u)?(1u<<7):0)|((n&2u)?(1u<<0):0);
        for(unsigned i=0;i<MM_VOICES;i++){
            rng=rng*1664525u+1013904223u;
            a[i]=b[i]=(rng>>24)&127u;total+=a[i];
            if(mask&(1u<<i))front+=a[i];
        }
        mmHeadroom(a,mask);
        unsigned sum=0;
        for(unsigned i=0;i<MM_VOICES;i++){
            assert(a[i]<=b[i]);
            if(((mask&(1u<<i))&&front<=MM_BUDGET)||total<=MM_BUDGET)assert(a[i]==b[i]);
            if(front>=MM_BUDGET&&!(mask&(1u<<i)))assert(!a[i]);
            sum+=a[i];
        }
        assert(sum<=MM_BUDGET);cases++;
    }
    printf("AUDIO MIX QA: %u bounded mixes, preserved foreground, attack/release and transparent quiet mix\n",cases);
    return 0;
}

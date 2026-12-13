#ifndef WORDPASS_MUSIC_MIX_H
#define WORDPASS_MUSIC_MIX_H
#include <stdbool.h>
#include <stdint.h>
// Integer-only foreground separation, no PCM buffers or extra PSG voices.
enum { MM_UNITY=256, MM_BUDGET=384, MM_VOICES=8 };
static inline unsigned mmApproach(unsigned gain,unsigned target){
    if(gain>target)return gain-target>32?gain-32:target;
    return target-gain>12?gain+12:target;
}
static inline unsigned mmTarget(int tone,int noise,bool alarm){
    if(tone>=4)return 144;
    if(tone>=3||noise>=3)return 176;
    if(alarm)return 208;
    return MM_UNITY;
}
// Preserve the authored bass and rhythmic transients; make room mainly
// in the competing melodic mid/high register. Gain is Q8.
static inline unsigned mmMelody(unsigned level,unsigned gain,bool pulse){
    unsigned scale=pulse?gain:(MM_UNITY+gain)/2;
    return level*scale>>8;
}
// Conservative aggregate channel-volume budget, not a measured PCM peak.
// Foreground voices remain unchanged; attenuate only accompaniment.
// The three protected voices can sum to at most 381 (3*127).
static inline void mmHeadroom(unsigned levels[MM_VOICES],unsigned foreground){
    unsigned front=0,bed=0;
    for(unsigned i=0;i<MM_VOICES;i++){
        if(foreground&(1u<<i))front+=levels[i];else bed+=levels[i];
    }
    if(front+bed<=MM_BUDGET||!bed)return;
    unsigned room=front<MM_BUDGET?MM_BUDGET-front:0;
    // One division per overloaded frame, not per voice. Round down.
    unsigned gain=(room<<8)/bed;
    for(unsigned i=0;i<MM_VOICES;i++)
        if(!(foreground&(1u<<i)))levels[i]=levels[i]*gain>>8;
}
#endif

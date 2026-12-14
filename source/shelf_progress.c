#include "shelf_variant.h"
#include <stdio.h>
#include <string.h>

// These helpers run for accepted words, progression, and file operations.
// Keep their compact Thumb code separate from ARM geometry and trace loops.
bool vsSideSeen(const VsGame *s,const void *word,unsigned bytes){
    if(!s||!word||!bytes||bytes>VS_WORD_MAX||s->sideCount>VS_SIDE_LIMIT)return true;
    for(unsigned i=0;i<s->sideCount;i++)
        if(s->sideLengths[i]==bytes&&!memcmp(s->sideWords[i],word,bytes))return true;
    return false;
}
void vsToggleLog(VsGame *s){
    if(!s)return;
    s->logOpen=!s->logOpen;s->dragActive=false;s->epoch++;
}
unsigned vsReadSide(const VsGame *s,unsigned index,void *out,unsigned capacity){
    if(!s||!out||index>=s->sideCount||index>=VS_SIDE_LIMIT)return 0;
    unsigned n=s->sideLengths[index];
    if(!n||n>VS_WORD_MAX||n>capacity)return 0;
    memcpy(out,s->sideWords[index],n);
    return n;
}

unsigned vsTargetBonus(const VsGame *s,unsigned letters){
    unsigned hints=s->hintUses>VS_HINT_MAX?VS_HINT_MAX:s->hintUses;
    return (500+20*letters)*(4-hints)/4;
}
bool vsClaimSide(VsGame *s,const void *word,unsigned bytes){
    if(!s||!word||!bytes||bytes>VS_WORD_MAX||s->sideCount>VS_SIDE_LIMIT)return false;
    unsigned reason=VS_SIDE_OK;
    for(unsigned i=0;i<s->sideCount;i++)if(s->sideLengths[i]==bytes&&!memcmp(s->sideWords[i],word,bytes)){
        reason=VS_SIDE_REPEAT;break;
    }
    if(!reason&&s->sideCount==VS_SIDE_LIMIT)reason=VS_SIDE_FULL;
    if(reason){
        if(s->sideBlocked!=reason){s->sideBlocked=(uint8_t)reason;s->epoch++;}
        return false;
    }
    unsigned i=s->sideCount++;
    s->sideLengths[i]=(uint8_t)bytes;memcpy(s->sideWords[i],word,bytes);
    return true;
}
void vsFinishScore(VsGame *s,unsigned base,unsigned letters,bool matched){
    unsigned bonus=0;
    if(matched){
        if(s->hintUses)s->streak=0;
        else if(s->streak<VS_STREAK_MAX)s->streak++;
        bonus=vsTargetBonus(s,letters);
        // A complete shelf sweep rewards exploration before the target clear.
        if(s->sideCount==VS_SIDE_LIMIT)bonus+=VS_SWEEP_BONUS;
        if(s->streak>1)bonus+=100u*(s->streak-1);
        if(s->goals<9999)s->goals++;
    }
    s->matched=matched;s->points=base+bonus;
    s->score=s->score>999999999u-s->points?999999999u:s->score+s->points;
    s->len=0;s->waiting=true;s->rejected=s->hintShown=false;s->sideBlocked=VS_SIDE_OK;
    s->epoch++;
}
bool vsResumeSide(VsGame *s){
    if(!s||!s->waiting||s->matched)return false;
    s->waiting=false;s->len=0;
    s->dragActive=s->cursorActive=false;
    s->rejected=s->hintShown=false;s->sideBlocked=VS_SIDE_OK;
    s->epoch++;return true;
}
unsigned vsGoalLimit(const VsGame *s,bool native){
    unsigned size=s->size<VS_SIZE_COUNT?s->size:VS_SMALL;
    unsigned level=s->goals>12?12:s->goals;
    static const unsigned latinStart[]={8,20,40},latinStep[]={3,4,4},latinMax[]={25,56,64};
    static const unsigned nativeStart[]={4,6,12},nativeStep[]={1,2,2},nativeMax[]={8,14,20};
    unsigned cap=native?nativeMax[size]:latinMax[size];
    unsigned n=native?nativeStart[size]+level*nativeStep[size]:latinStart[size]+level*latinStep[size];
    return n<cap?n:cap;
}
unsigned vsRoundLimit(const VsGame *s,bool native){
    unsigned cap=vsGoalLimit(s,native);
    if(s->goals%4u!=3u)return cap;
    if(!native&&cap>20)cap=20;
    if(cap>6||native)cap=(cap+1)/2;
    return cap<3?3:cap;
}
static bool markerPath(const char *cfg,char out[128],bool temp){
    if(!cfg||!*cfg)return false;
    const char *suffix=temp?".wide.tmp":".wide";size_t n=strlen(cfg),m=strlen(suffix);
    if(n>=128||m>=128-n)return false;
    memcpy(out,cfg,n);memcpy(out+n,suffix,m+1);return true;
}
static bool markerValid(const char *path){
    FILE *f=fopen(path,"rb");if(!f)return false;
    char b[5];bool ok=fread(b,1,sizeof b,f)==sizeof b&&!memcmp(b,"WPVB1",5)&&fgetc(f)==EOF&&!ferror(f);
    if(fclose(f)!=0)ok=false;
    return ok;
}
bool vsUnlockRead(const char *cfg){char path[128];return markerPath(cfg,path,false)&&markerValid(path);}
bool vsUnlockWrite(const char *cfg){
    char path[128],temp[128];
    if(!markerPath(cfg,path,false)||!markerPath(cfg,temp,true))return false;
    if(markerValid(path))return true;
    FILE *f=fopen(temp,"wb");if(!f)return false;
    bool ok=fwrite("WPVB1",1,5,f)==5;if(fclose(f)!=0)ok=false;
    if(ok&&markerValid(temp)){
        // A malformed marker cannot revoke a valid one; a complete temp
        // is checked before replacing a damaged primary.
        if(rename(temp,path)==0)return markerValid(path);
        if(!markerValid(path)&&remove(path)==0&&rename(temp,path)==0)return markerValid(path);
    }
    remove(temp);return false;
}

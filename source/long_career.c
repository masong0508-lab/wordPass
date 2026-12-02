#include "long_career.h"
#include <stdio.h>
#include <string.h>

enum { LC_STR=LC_WORD_MAX+1, LC_ROW=4+2*LC_STR, LC_BYTES=8+LC_LANGUAGES*LC_ROW+4 };
static LongCareerRecord records[LC_LANGUAGES];
static char paths[2][128];
static uint32_t generation;
static int active=-1;
static bool persistent,dirty,saveError;

static uint32_t get32(const unsigned char *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void put32(unsigned char *p,uint32_t v){
    for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));
}
static uint32_t checksum(const unsigned char *p,unsigned n){
    uint32_t h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;
}
static unsigned wordLength(const char *word){
    if(!word)return 0;
    unsigned n=0;
    while(n<=LC_WORD_MAX&&word[n]){
        if(word[n]<'a'||word[n]>'z')return 0;
        n++;
    }
    return n>=LC_WORD_MIN&&n<=LC_WORD_MAX?n:0;
}
static bool validField(const unsigned char *p){
    unsigned n=0;while(n<LC_STR&&p[n])n++;
    if(n==LC_STR||(n&&n<LC_WORD_MIN))return false;
    for(unsigned i=0;i<n;i++)if(p[i]<'a'||p[i]>'z')return false;
    for(unsigned i=n;i<LC_STR;i++)if(p[i])return false;
    return true;
}
static bool validImage(const unsigned char *b){
    if(memcmp(b,"WLC1",4)||get32(b+LC_BYTES-4)!=checksum(b,LC_BYTES-4))return false;
    for(unsigned i=0;i<LC_LANGUAGES;i++){
        const unsigned char *p=b+8+i*LC_ROW;
        uint32_t score=get32(p);
        if(!validField(p+4)||!validField(p+4+LC_STR)||score>0x7fffffffu)return false;
        if((score!=0)!=(p[4+LC_STR]!=0)||(p[4]!=0)!=(p[4+LC_STR]!=0))return false;
        if(strlen((const char *)p+4)<strlen((const char *)p+4+LC_STR))return false;
    }
    return true;
}
static bool readImage(const char *path,unsigned char *b){
    FILE *f=fopen(path,"rb");if(!f)return false;
    bool ok=fread(b,1,LC_BYTES,f)==LC_BYTES&&fgetc(f)==EOF&&!ferror(f);
    if(fclose(f)!=0)ok=false;
    return ok&&validImage(b);
}
static void decode(const unsigned char *b){
    generation=get32(b+4);
    for(unsigned i=0;i<LC_LANGUAGES;i++){
        const unsigned char *p=b+8+i*LC_ROW;
        records[i].bestScore=get32(p);
        memcpy(records[i].longest,p+4,LC_STR);
        memcpy(records[i].bestWord,p+4+LC_STR,LC_STR);
    }
}
static void encode(unsigned char *b,uint32_t sequence){
    memset(b,0,LC_BYTES);memcpy(b,"WLC1",4);put32(b+4,sequence);
    for(unsigned i=0;i<LC_LANGUAGES;i++){
        unsigned char *p=b+8+i*LC_ROW;
        put32(p,records[i].bestScore);
        memcpy(p+4,records[i].longest,LC_STR);
        memcpy(p+4+LC_STR,records[i].bestWord,LC_STR);
    }
    put32(b+LC_BYTES-4,checksum(b,LC_BYTES-4));
}
void longCareerLoad(const char *settingsPath){
    memset(records,0,sizeof records);generation=0;active=-1;
    persistent=dirty=saveError=false;
    if(!settingsPath||!*settingsPath)return;
    size_t n=strlen(settingsPath);
    if(n>sizeof paths[0]-5){saveError=true;return;}
    for(unsigned i=0;i<2;i++){
        memcpy(paths[i],settingsPath,n);
        memcpy(paths[i]+n,".lw0",5);paths[i][n+3]=(char)('0'+i);
    }
    persistent=true;
    unsigned char b[LC_BYTES];
    for(int i=0;i<2;i++)if(readImage(paths[i],b)){
        uint32_t seq=get32(b+4),distance=seq-generation;
        if(active<0||(distance&&distance<0x80000000u)){decode(b);active=i;}
    }
}
const LongCareerRecord *longCareerGet(unsigned language){
    return language<LC_LANGUAGES?&records[language]:NULL;
}
static void setWord(char *dest,const char *word,unsigned n){
    memset(dest,0,LC_STR);memcpy(dest,word,n);
}
bool longCareerNote(unsigned language,const char *word,uint32_t score){
    unsigned n=wordLength(word);
    if(language>=LC_LANGUAGES||!n||!score||score>0x7fffffffu)return false;
    LongCareerRecord *r=&records[language];bool changed=false;
    if(n>strlen(r->longest)){setWord(r->longest,word,n);changed=true;}
    if(score>r->bestScore){r->bestScore=score;setWord(r->bestWord,word,n);changed=true;}
    dirty|=changed;return changed;
}
bool longCareerFlush(void){
    if(!persistent)return false;
    if(!dirty)return !saveError;
    int slot=active==0?1:0;uint32_t seq=generation+1;
    unsigned char image[LC_BYTES],verify[LC_BYTES];encode(image,seq);
    FILE *f=fopen(paths[slot],"wb");bool ok=false;
    if(f){ok=fwrite(image,1,sizeof image,f)==sizeof image;if(fclose(f)!=0)ok=false;}
    if(ok)ok=readImage(paths[slot],verify)&&!memcmp(image,verify,sizeof image);
    saveError=!ok;
    if(ok){active=slot;generation=seq;dirty=false;}
    return ok;
}
bool longCareerPersistent(void){return persistent;}
bool longCareerSaveError(void){return saveError;}

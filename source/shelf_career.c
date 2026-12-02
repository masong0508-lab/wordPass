#include "shelf_career.h"
#include <stdio.h>
#include <string.h>

enum { VH_ROWS=VH_LANGS*VS_SIZE_COUNT, VH_BYTES=8+16*VH_ROWS+4,
       VH_OLD_ROWS=VH_LEGACY_LANGS*VS_SIZE_COUNT, VH_OLD_BYTES=8+16*VH_OLD_ROWS+4 };
static VhRecord record[VH_ROWS];
static char paths[2][128];
static uint32_t generation;
static int active=-1;
static bool persistent,dirty,error;

static uint32_t read32(const unsigned char *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void write32(unsigned char *p,uint32_t v){
    for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));
}
static uint32_t hash(const unsigned char *p,unsigned n){
    uint32_t h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;
}
static bool valid(const unsigned char *p,bool legacy){
    unsigned bytes=legacy?VH_OLD_BYTES:VH_BYTES,rows=legacy?VH_OLD_ROWS:VH_ROWS;
    if(memcmp(p,legacy?"WVH1":"WVH2",4)||read32(p+bytes-4)!=hash(p,bytes-4))return false;
    for(unsigned i=0;i<rows;i++){
        const unsigned char *row=p+8+16*i;
        uint32_t words=read32(row),targets=read32(row+4),score=read32(row+8),longest=read32(row+12);
        unsigned minimum=i/VS_SIZE_COUNT<VH_LEGACY_LANGS?3:2;
        if(words>VH_LIMIT||targets>words||score>VH_LIMIT||longest>VS_WORD_MAX||
           (words?longest<minimum||!score:longest||score))return false;
    }
    return true;
}
static bool readImage(const char *path,unsigned char *p,bool legacy){
    FILE *f=fopen(path,"rb");if(!f)return false;
    unsigned bytes=legacy?VH_OLD_BYTES:VH_BYTES;
    bool ok=fread(p,1,bytes,f)==bytes&&fgetc(f)==EOF&&!ferror(f);
    if(fclose(f)!=0)ok=false;
    return ok&&valid(p,legacy);
}
static void decode(const unsigned char *p,bool legacy){
    generation=read32(p+4);
    unsigned rows=legacy?VH_OLD_ROWS:VH_ROWS;
    for(unsigned i=0;i<rows;i++){
        const unsigned char *row=p+8+16*i;
        record[i]=(VhRecord){read32(row),read32(row+4),read32(row+8),read32(row+12)};
    }
}
static void encode(unsigned char *p,uint32_t seq){
    memcpy(p,"WVH2",4);write32(p+4,seq);
    for(unsigned i=0;i<VH_ROWS;i++){
        unsigned char *row=p+8+16*i;
        write32(row,record[i].words);write32(row+4,record[i].targets);
        write32(row+8,record[i].bestRun);write32(row+12,record[i].longest);
    }
    write32(p+VH_BYTES-4,hash(p,VH_BYTES-4));
}
void vhLoad(const char *cfg){
    memset(record,0,sizeof record);generation=0;active=-1;persistent=dirty=error=false;
    if(!cfg||!*cfg)return;
    size_t n=strlen(cfg);if(n>sizeof paths[0]-6){error=true;return;}
    for(unsigned i=0;i<2;i++){
        memcpy(paths[i],cfg,n);memcpy(paths[i]+n,".vh20",6);paths[i][n+4]=(char)('0'+i);
    }
    persistent=true;
    unsigned char image[VH_BYTES];
    for(int i=0;i<2;i++)if(readImage(paths[i],image,false)){
        uint32_t distance=read32(image+4)-generation;
        if(active<0||(distance&&distance<0x80000000u)){decode(image,false);active=i;}
    }
    if(active>=0)return;
    // Import the latest valid WVH1 without overwriting either legacy slot.
    char old[128];memcpy(old,cfg,n);memcpy(old+n,".vh0",5);bool found=false;
    for(int i=0;i<2;i++){
        old[n+3]=(char)('0'+i);
        if(readImage(old,image,true)){
            uint32_t distance=read32(image+4)-generation;
            if(!found||(distance&&distance<0x80000000u)){decode(image,true);found=true;}
        }
    }
    dirty=found;
}
const VhRecord *vhGet(unsigned language,unsigned size){
    return language<VH_LANGS&&size<VS_SIZE_COUNT?&record[language*VS_SIZE_COUNT+size]:NULL;
}
bool vhNote(unsigned language,unsigned size,unsigned letters,uint32_t score,bool target){
    if(language>=VH_LANGS||size>=VS_SIZE_COUNT||letters<(language<VH_LEGACY_LANGS?3u:2u)||letters>VS_WORD_MAX||!score||score>VH_LIMIT)return false;
    VhRecord *r=&record[language*VS_SIZE_COUNT+size];
    if(r->words<VH_LIMIT)r->words++;
    if(target&&r->targets<r->words)r->targets++;
    if(score>r->bestRun)r->bestRun=score;
    if(letters>r->longest)r->longest=letters;
    dirty=true;return true;
}
unsigned vhCompactProgress(void){
    unsigned total=0;
    for(unsigned lang=0;lang<VH_LANGS;lang++){
        uint32_t n=record[lang*VS_SIZE_COUNT+VS_SMALL].targets;
        if(n>=VS_UNLOCK_GOALS-total)return VS_UNLOCK_GOALS;
        total+=(unsigned)n;
    }
    return total;
}
bool vhFlush(void){
    if(!persistent)return false;
    if(!dirty)return !error;
    int slot=active==0?1:0;
    unsigned char image[VH_BYTES],check[VH_BYTES];uint32_t seq=generation+1;encode(image,seq);
    FILE *f=fopen(paths[slot],"wb");bool ok=false;
    if(f){ok=fwrite(image,1,sizeof image,f)==sizeof image;if(fclose(f)!=0)ok=false;}
    if(ok)ok=readImage(paths[slot],check,false)&&!memcmp(image,check,sizeof image);
    error=!ok;if(ok){active=slot;generation=seq;dirty=false;}
    return ok;
}
bool vhPersistent(void){return persistent;}
bool vhSaveError(void){return error;}

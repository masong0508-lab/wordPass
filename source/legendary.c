#include "legendary.h"
#include <stdio.h>
#include <string.h>

LegendShelf legendShelf;
unsigned legendAwards,legendSavedAwards;
static const char *const names[]={"THE LEGENDARY WORD","THE 45-LETTER WORD","THE BARD'S SECRET","THE IMMORTAL BARD"};
static const char *const texts[]={
    "osseocarnisanguineoviscericartilaginonervomedullary",
    "pneumonoultramicroscopicsilicovolcanoconiosis",
    "tobeornottobethatisthequestionwhethertisnoblerinthemindt",
    "forcedtoscoldyourjudgmentsmygravelordsmustgivethiscurthe"
}; // Hamlet III.i and Coriolanus V.vi; public-domain text; spaces and punctuation omitted.
const char *legendName(unsigned k){return k<LEG_COUNT?names[k]:"";}
const char *legendText(unsigned k){return k<LEG_COUNT?texts[k]:"";}
bool legendAdjacent(unsigned a,unsigned b){
    if(a>=LEG_CELLS||b>=LEG_CELLS||a==b)return false;
    int ac=(int)(a/LEG_ROWS),ar=(int)(a%LEG_ROWS);
    int bc=(int)(b/LEG_ROWS),br=(int)(b%LEG_ROWS);
    int dc=bc-ac,dr=br-ar;
    if(!dc)return dr==1||dr==-1;
    return (dc==1||dc==-1)&&(dr==0||dr==((ac&1)?1:-1));
}
static uint32_t nextRandom(uint32_t *s){*s=*s*1664525u+1013904223u;return *s;}
// Bounded endpoint rewiring preserves every cell and every adjacency.
// A full-field Hamiltonian snake can thereby become a less obvious route.
static void reverseRoute(uint8_t *path,unsigned lo,unsigned hi){
    while(lo<hi){uint8_t t=path[lo];path[lo++]=path[hi];path[hi--]=t;}
}
static void mixFullRoute(LegendShelf *s,uint32_t *seed){
    for(unsigned step=0;step<192;step++){
        unsigned end=nextRandom(seed)>>31;
        unsigned i=(nextRandom(seed)>>8)%s->count;
        if(!end){
            if(i>1&&legendAdjacent(s->solution[0],s->solution[i]))
                reverseRoute(s->solution,0,i-1);
        }else if(i+2<s->count&&legendAdjacent(s->solution[s->count-1],s->solution[i]))
            reverseRoute(s->solution,i+1,s->count-1);
    }
}
void legendStart(LegendShelf *s,unsigned k,uint32_t seed){
    unsigned epoch=s->epoch+1;
    memset(s,0,sizeof *s);s->epoch=epoch;s->challenge=k%LEG_COUNT;
    // One physical Qu tile encodes two letters. Never split the pair.
    const char *p=legendText(s->challenge);
    while(*p&&s->count<LEG_CELLS){
        char ch=*p++;s->target[s->count++]=ch;
        if(ch=='q'&&*p=='u')p++;
    }
    for(unsigned i=0;i<LEG_CELLS;i++)s->tile[i]=(char)('a'+nextRandom(&seed)%26u);
    // Rotate the route among horizontal and vertical snakes, reflected on
    // either axis. All consecutive cells remain neighbors on the hex grid.
    unsigned variant=nextRandom(&seed)>>29;
    for(unsigned i=0;i<s->count;i++){
        unsigned c,r;
        if(variant&4){c=i/LEG_ROWS;r=i%LEG_ROWS;if(c&1)r=LEG_ROWS-1-r;}
        else {r=i/LEG_COLS;c=i%LEG_COLS;if(r&1)c=LEG_COLS-1-c;}
        if(variant&1)c=LEG_COLS-1-c;
        if(variant&2)r=LEG_ROWS-1-r;
        unsigned cell=c*LEG_ROWS+r;
        s->solution[i]=(uint8_t)cell;
    }
    if(s->challenge==3&&s->count==LEG_CELLS)mixFullRoute(s,&seed);
    for(unsigned i=0;i<s->count;i++)s->tile[s->solution[i]]=s->target[i];
}
int legendOrder(const LegendShelf *s,unsigned cell){
    for(unsigned i=0;i<s->length;i++)if(s->chain[i]==cell)return (int)i;
    return -1;
}
bool legendAdd(LegendShelf *s,unsigned cell){
    if(s->won||cell>=LEG_CELLS)return false;
    int old=legendOrder(s,cell);
    if(old>=0){
        if((unsigned)old+1==s->length)return false;
        s->length=(unsigned)old+1;s->rejected=false;s->epoch++;return true;
    }
    if(s->length>=s->count||
       (s->length&&!legendAdjacent(s->chain[s->length-1],cell)))return false;
    s->chain[s->length++]=(uint8_t)cell;s->rejected=false;s->epoch++;return true;
}
bool legendBack(LegendShelf *s){
    if(s->won||!s->length)return false;
    s->length--;s->rejected=false;s->epoch++;return true;
}
void legendClear(LegendShelf *s){
    if(!s->won&&(s->length||s->rejected)){s->length=0;s->rejected=false;s->epoch++;}
}
bool legendSubmit(LegendShelf *s){
    if(s->won)return false;
    if(!s->count||s->length!=s->count)goto reject;
    uint64_t used=0;
    for(unsigned i=0;i<s->length;i++){
        unsigned cell=s->chain[i];
        if(cell>=LEG_CELLS||(used&(UINT64_C(1)<<cell))||s->tile[cell]!=s->target[i]||
           (i&&!legendAdjacent(s->chain[i-1],cell)))goto reject;
        used|=UINT64_C(1)<<cell;
    }
    s->won=true;s->rejected=false;s->epoch++;return true;
reject:
    if(!s->rejected){s->rejected=true;s->epoch++;}
    return false;
}
// Immutable per-challenge markers, separate from WPS2 and Daily records.
static bool awardPath(const char *cfg,unsigned k,char *path,size_t cap,const char *suffix){
    if(!cfg||k>=LEG_COUNT)return false;
    // Fixed one-digit challenge IDs: avoid pulling floating-point stdio
    // formatting into the 4 MiB Nintendo DS executable.
    _Static_assert(LEG_COUNT<=10,"award marker digit");
    size_t n=strlen(cfg),m=strlen(suffix);
    if(cap<6||n>cap-6||m>cap-6-n)return false;
    memcpy(path,cfg,n);memcpy(path+n,".leg0",5);path[n+4]=(char)('0'+k);
    memcpy(path+n+5,suffix,m+1);return true;
}
static bool awardValid(const char *path,unsigned k){
    FILE *f=fopen(path,"rb");if(!f)return false;
    unsigned char b[5];bool ok=fread(b,1,5,f)==5&&!memcmp(b,"WPLG",4)&&b[4]==k&&fgetc(f)==EOF&&!ferror(f);
    fclose(f);return ok;
}
unsigned legendReadAwards(const char *cfg){
    unsigned bits=0;char path[128];
    for(unsigned k=0;k<LEG_COUNT;k++)if(awardPath(cfg,k,path,sizeof path,"")&&awardValid(path,k))bits|=1u<<k;
    return bits;
}
bool legendWriteAward(const char *cfg,unsigned k){
    char path[128],tmp[128];
    if(!awardPath(cfg,k,path,sizeof path,"")||!awardPath(cfg,k,tmp,sizeof tmp,".tmp"))return false;
    if(awardValid(path,k))return true;
    FILE *f=fopen(tmp,"wb");if(!f)return false;
    const unsigned char b[5]={'W','P','L','G',(unsigned char)k};
    bool ok=fwrite(b,1,sizeof b,f)==sizeof b;
    if(fclose(f)!=0)ok=false;
    if(ok&&awardValid(tmp,k)&&rename(tmp,path)==0)return awardValid(path,k);
    remove(tmp);return false;
}

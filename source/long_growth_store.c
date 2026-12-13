#include "long_growth_store.h"
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

void wlgStoreClose(WlgStore *s){
    if(!s)return;
    free(s->data);
    *s=(WlgStore){0};
}
bool wlgStoreEnsure(WlgStore *s,const char *root,const char *code,unsigned locale,
                    unsigned expectedSize,uint32_t expectedChecksum){
    if(!s||locale>=WLG_LOCALES)return false;
    if(s->tried&&s->locale==locale)return s->data!=NULL;
    wlgStoreClose(s);
    s->tried=true;s->locale=locale;
    if(expectedSize<WLG_HEADER||expectedSize>WLG_STORE_MAX||!root||!code||
       strlen(code)!=2||code[0]<'a'||code[0]>'z'||code[1]<'a'||code[1]>'z')return false;
    // No snprintf or stdio formatting: on ARM9 those pull in full
    // floating-point conversion code and consume tens of KiB of RAM.
    char path[64];
    size_t n=strlen(root);
    static const char tail[]="long-growth.bin";
    if(n+3+sizeof tail>sizeof path)return false;
    memcpy(path,root,n);path[n++]=code[0];path[n++]=code[1];
    path[n++]=locale==0?'-':'/';
    memcpy(path+n,tail,sizeof tail);
    int fd=open(path,O_RDONLY);
    if(fd<0)return false;
    if(lseek(fd,0,SEEK_END)!=(off_t)expectedSize||lseek(fd,0,SEEK_SET)!=0){
        close(fd);return false;
    }
    unsigned char *data=malloc(expectedSize);
    if(!data){close(fd);return false;}
    size_t got=0;
    while(got<expectedSize){
        ssize_t k=read(fd,data+got,expectedSize-got);
        if(k<=0||(size_t)k>expectedSize-got)break;
        got+=(size_t)k;
    }
    close(fd);
    if(got!=expectedSize||wlgChecksum(data,got)!=expectedChecksum||
       !wlgValidate(data,got,locale)){
        free(data);return false;
    }
    s->data=data;s->bytes=got;return true;
}
const char *wlgStoreEntry(const WlgStore *s,unsigned index){
    return s?wlgAt(s->data,s->bytes,s->locale,index):NULL;
}
int wlgStoreLookup(const WlgStore *s,const char *word){
    return s?wlgLookup(s->data,s->bytes,s->locale,word):0;
}

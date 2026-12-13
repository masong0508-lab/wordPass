#include "long_growth_reader.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void put16(unsigned char *p,unsigned v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
int main(void){
    unsigned char data[256]={0};
    const char *words[]={"antidisestablishmentarianism","pneumonoultramicroscopicsilicovolcanoconiosis","elektroencefalografista"};
    memcpy(data,"WLG1",4);
    put16(data+6,2);
    for(unsigned l=2;l<=11;l++)put16(data+4+2*l,3);
    unsigned pos=34;
    for(unsigned i=0;i<3;i++){
        put16(data+28+2*i,pos);
        size_t n=strlen(words[i])+1;memcpy(data+pos,words[i],n);pos+=(unsigned)n;
    }
    assert(!strcmp(wlgAt(data,pos,0,0),words[0]));
    assert(!strcmp(wlgAt(data,pos,0,1),words[1]));
    assert(!wlgAt(data,pos,0,2)&&!wlgAt(data,pos,2,0));
    assert(wlgLookup(data,pos,0,words[0])==2&&wlgLookup(data,pos,0,words[1])==2);
    assert(wlgLookup(data,pos,1,words[2])==2&&!wlgLookup(data,pos,0,words[2]));
    assert(!wlgLookup(data,pos,1,words[0])&&!wlgLookup(data,pos,0,"notaword"));
    assert(!wlgAt(data,27,0,0)&&!wlgAt(data,pos,11,0)&&!wlgAt(data,pos,0,~0u));
    assert(!wlgAt(data,pos-1,1,0));
    put16(data+28,30);assert(!wlgAt(data,pos,0,0)); // offset-table alias
    put16(data+28,65535);assert(!wlgAt(data,pos,0,0));
    put16(data+28,34);
    unsigned saved=wlg16(data+26);
    put16(data+26,1);assert(!wlgAt(data,pos,0,0));
    put16(data+26,saved);
    memset(data+34,'a',65);assert(!wlgAt(data,sizeof data,0,0)); // bounded NUL search
    data[34]='a';data[35]=0;assert(!wlgAt(data,pos,0,0)); // not a long word
    // One locale only, with exact contiguous strings and sorted entries.
    memset(data,0,sizeof data);memcpy(data,"WLG1",4);
    for(unsigned i=2;i<=11;i++)put16(data+4+2*i,1);
    put16(data+28,30);
    strcpy((char *)data+30,words[2]);
    size_t bytes=30+strlen(words[2])+1;
    assert(wlgValidate(data,bytes,1)&&!wlgValidate(data,bytes,0));
    assert(!wlgValidate(data,bytes-1,1)&&!wlgValidate(data,bytes+1,1));
    uint32_t checksum=wlgChecksum(data,bytes);
    data[30]='!';
    assert(wlgChecksum(data,bytes)!=checksum&&!wlgValidate(data,bytes,1));
    puts("LONG GROWTH READER QA: exact spellings, locale isolation, checksums and bounds");
    return 0;
}

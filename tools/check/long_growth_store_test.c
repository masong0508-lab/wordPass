#include "long_growth_store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void put16(unsigned char *p,unsigned v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static unsigned image(unsigned char *p,unsigned locale,const char *word){
    memset(p,0,128);memcpy(p,"WLG1",4);
    for(unsigned i=locale+1;i<=WLG_LOCALES;i++)put16(p+4+2*i,1);
    put16(p+WLG_HEADER,WLG_HEADER+2);
    strcpy((char *)p+WLG_HEADER+2,word);
    return WLG_HEADER+2+(unsigned)strlen(word)+1;
}
static void writeImage(const char *path,const unsigned char *data,size_t n){
    FILE *f=fopen(path,"wb");assert(f);
    assert(fwrite(data,1,n,f)==n&&!fclose(f));
}
int main(void){
    char tmp[]="wlg-store-XXXXXX";assert(mkdtemp(tmp));
    char here[1024];assert(getcwd(here,sizeof here)&&!chdir(tmp));
    assert(!mkdir("es",0700)&&!mkdir("de",0700));
    unsigned char a[128],b[128],en[128];
    const char *esWord="electroencefalografista";
    const char *deWord="kraftfahrzeughaftpflichtversicherung";
    const char *enWord="antidisestablishmentarianism";
    unsigned na=image(a,1,esWord),nb=image(b,3,deWord),ne=image(en,0,enWord);
    writeImage("es/long-growth.bin",a,na);
    writeImage("de/long-growth.bin",b,nb);
    writeImage("en-long-growth.bin",en,ne);
    WlgStore s={0};
    assert(wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na)));
    assert(s.bytes==na&&s.locale==1&&!strcmp(wlgStoreEntry(&s,0),esWord));
    assert(!wlgStoreEntry(&s,1)&&wlgStoreLookup(&s,esWord)==2&&!wlgStoreLookup(&s,deWord));
    // Repeated access reuses the already validated image, with no file open.
    unsigned char *first=s.data;
    assert(!unlink("es/long-growth.bin"));
    assert(wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na))&&s.data==first);
    assert(wlgStoreEnsure(&s,"","de",3,nb,wlgChecksum(b,nb)));
    assert(s.bytes==nb&&s.locale==3&&!wlgStoreLookup(&s,esWord)&&wlgStoreLookup(&s,deWord)==2);
    // Reset through the same API used by dictionary switches.
    wlgStoreClose(&s);assert(!s.data&&!s.bytes&&!s.tried&&!wlgStoreEntry(&s,0));
    assert(wlgStoreEnsure(&s,"","en",0,ne,wlgChecksum(en,ne)));
    assert(wlgStoreLookup(&s,enWord)==2&&!wlgStoreLookup(&s,deWord));
    assert(!wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na))&&!s.data&&!s.bytes);
    writeImage("es/long-growth.bin",a,na);
    // Failure is cached for one locale lifetime, then a fresh reset retries.
    assert(!wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na)));
    wlgStoreClose(&s);
    assert(wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na)));
    wlgStoreClose(&s);
    a[WLG_HEADER+2]^=1;
    writeImage("es/long-growth.bin",a,na);
    assert(!wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na)^1u)&&!s.data);
    wlgStoreClose(&s);
    writeImage("es/long-growth.bin",b,nb); // valid checksum, wrong locale
    assert(!wlgStoreEnsure(&s,"","es",1,nb,wlgChecksum(b,nb))&&!s.data);
    wlgStoreClose(&s);
    writeImage("es/long-growth.bin",a,na-1);
    assert(!wlgStoreEnsure(&s,"","es",1,na,wlgChecksum(a,na))&&!s.data);
    wlgStoreClose(&s);
    assert(!wlgStoreEnsure(&s,"","es",1,WLG_STORE_MAX+1,0)&&!s.data);
    wlgStoreClose(&s);
    assert(!unlink("es/long-growth.bin")&&!unlink("de/long-growth.bin")&&!unlink("en-long-growth.bin"));
    assert(!rmdir("es")&&!rmdir("de")&&!chdir(here)&&!rmdir(tmp));
    puts("LONG GROWTH STORE QA: locale switch, cached reads, missing/corrupt fallback, reset and bounds");
    return 0;
}

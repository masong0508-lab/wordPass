#include "long_career.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static const char *const a="pneumonoultramicroscopicsilicovolcanoconiosis";
static const char *const b="osseocarnisanguineoviscericartilaginonervomedullary";
static const char *const c="anticonstitutionnellement";
int main(void){
    const char *cfg="career-test.cfg";
    unlink("career-test.cfg.lw0");unlink("career-test.cfg.lw1");
    FILE *f=fopen(cfg,"wb");assert(f);assert(fwrite("legacy",1,6,f)==6);assert(!fclose(f));
    longCareerLoad(cfg);assert(longCareerPersistent()&&!longCareerSaveError());
    assert(!longCareerGet(11));assert(!longCareerNote(11,a,10));
    assert(!longCareerNote(0,"short",100));assert(!longCareerNote(0,a,0));
    char tooLong[66];memset(tooLong,'a',65);tooLong[65]=0;
    assert(!longCareerNote(0,tooLong,1));assert(!longCareerNote(0,"INVALIDINVALIDINVALIDINVALID",2));
    assert(longCareerNote(0,a,3000)&&longCareerFlush());
    assert(longCareerNote(0,b,2000)&&longCareerNote(2,c,900)&&longCareerFlush());
    assert(!longCareerNote(0,a,2000));
    longCareerLoad(cfg);const LongCareerRecord *r=longCareerGet(0);
    assert(!strcmp(r->longest,b)&&!strcmp(r->bestWord,a)&&r->bestScore==3000);
    assert(!strcmp(longCareerGet(2)->longest,c)&&!longCareerGet(1)->longest[0]);
    // A truncated latest slot must fall back to the previous complete image.
    f=fopen("career-test.cfg.lw1","wb");assert(f);assert(fwrite("WLC1",1,4,f)==4);assert(!fclose(f));
    longCareerLoad(cfg);r=longCareerGet(0);assert(!strcmp(r->longest,a)&&r->bestScore==3000);
    assert(!longCareerGet(2)->longest[0]);
    // Force a write error on the inactive slot; prior slot stays intact.
    assert(!unlink("career-test.cfg.lw1"));assert(!mkdir("career-test.cfg.lw1",0700));
    assert(longCareerNote(0,b,4000)&&!longCareerFlush()&&longCareerSaveError());
    assert(!rmdir("career-test.cfg.lw1"));assert(longCareerFlush()&&!longCareerSaveError());
    longCareerLoad(cfg);r=longCareerGet(0);assert(!strcmp(r->longest,b)&&r->bestScore==4000);
    f=fopen(cfg,"rb");char bytes[7]={0};assert(f&&fread(bytes,1,6,f)==6&&!strcmp(bytes,"legacy"));assert(!fclose(f));
    longCareerLoad(NULL);assert(!longCareerPersistent()&&longCareerNote(1,c,600)&&!longCareerFlush());
    assert(!strcmp(longCareerGet(1)->bestWord,c));
    unlink(cfg);unlink("career-test.cfg.lw0");unlink("career-test.cfg.lw1");
    puts("LONG CAREER QA: locale isolation, independent longest/best, two-slot recovery, retry and unchanged legacy save");
    return 0;
}

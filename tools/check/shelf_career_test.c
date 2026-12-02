#include "shelf_career.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void){
    const char *cfg="vh-test.cfg";
    unlink("vh-test.cfg.vh0");unlink("vh-test.cfg.vh1");
    FILE *f=fopen(cfg,"wb");assert(f&&fwrite("legacy",1,6,f)==6&&!fclose(f));
    vhLoad(cfg);assert(vhPersistent()&&!vhSaveError()&&!vhCompactProgress());
    assert(!vhGet(11,0)&&!vhGet(0,3));
    assert(!vhNote(11,0,5,20,true)&&!vhNote(0,0,65,20,true)&&!vhNote(0,0,2,20,true));
    assert(vhNote(0,VS_SMALL,21,1000,true)&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==1);
    assert(vhNote(0,VS_STANDARD,45,4000,true));
    assert(vhNote(2,VS_SMALL,22,2000,true)&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==2);
    assert(vhGet(0,VS_STANDARD)->longest==45&&vhGet(2,VS_SMALL)->bestRun==2000);
    assert(vhNote(2,VS_SMALL,6,2200,false)&&vhCompactProgress()==2);
    assert(vhNote(4,VS_SMALL,20,1000,true)&&vhCompactProgress()==3&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==3);
    const VhRecord *r=vhGet(2,VS_SMALL);
    assert(r->words==2&&r->targets==1&&r->bestRun==2200&&r->longest==22);
    f=fopen("vh-test.cfg.vh0","wb");assert(f&&fwrite("WVH1",1,4,f)==4&&!fclose(f));
    vhLoad(cfg);assert(vhCompactProgress()==2&&!vhGet(4,VS_SMALL)->words);
    assert(!unlink("vh-test.cfg.vh0")&&!mkdir("vh-test.cfg.vh0",0700));
    assert(vhNote(4,VS_SMALL,20,1000,true)&&!vhFlush()&&vhSaveError());
    assert(!rmdir("vh-test.cfg.vh0")&&vhFlush()&&!vhSaveError());
    vhLoad(cfg);assert(vhCompactProgress()==3);
    char bytes[7]={0};f=fopen(cfg,"rb");assert(f&&fread(bytes,1,6,f)==6&&!fclose(f)&&!strcmp(bytes,"legacy"));
    vhLoad(NULL);assert(!vhPersistent()&&!vhCompactProgress());
    assert(vhNote(10,VS_LARGE,64,10000,true)&&!vhFlush());
    assert(vhGet(10,VS_LARGE)->longest==64&&!vhCompactProgress());
    unlink(cfg);unlink("vh-test.cfg.vh0");unlink("vh-test.cfg.vh1");
    puts("WORD HUNT CAREER QA: cumulative targets, 33 records, reload, torn write, retry, legacy bytes, session mode");
    return 0;
}

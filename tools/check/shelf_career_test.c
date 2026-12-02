#include "shelf_career.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void put32(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static void oldSlot(const char *path,unsigned seq,unsigned targets){
    unsigned char data[8+16*33+4]={0};memcpy(data,"WVH1",4);put32(data+4,seq);
    put32(data+8,targets);put32(data+12,targets);put32(data+16,1000);put32(data+20,21);
    uint32_t hash=2166136261u;
    for(unsigned i=0;i<sizeof data-4;i++)hash=(hash^data[i])*16777619u;
    put32(data+sizeof data-4,hash);
    FILE *f=fopen(path,"wb");assert(f&&fwrite(data,1,sizeof data,f)==sizeof data&&!fclose(f));
}
int main(void){
    const char *cfg="vh-test.cfg";
    unlink("vh-test.cfg.vh20");unlink("vh-test.cfg.vh21");
    FILE *f=fopen(cfg,"wb");assert(f&&fwrite("legacy",1,6,f)==6&&!fclose(f));
    vhLoad(cfg);assert(vhPersistent()&&!vhSaveError()&&!vhCompactProgress());
    assert(!vhGet(21,0)&&!vhGet(0,3));
    assert(!vhNote(21,0,5,20,true)&&!vhNote(0,0,65,20,true)&&!vhNote(0,0,2,20,true));
    assert(vhNote(0,VS_SMALL,21,1000,true)&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==1);
    assert(vhNote(0,VS_STANDARD,45,4000,true));
    assert(vhNote(2,VS_SMALL,22,2000,true)&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==2);
    assert(vhGet(0,VS_STANDARD)->longest==45&&vhGet(2,VS_SMALL)->bestRun==2000);
    assert(vhNote(2,VS_SMALL,6,2200,false)&&vhCompactProgress()==2);
    assert(vhNote(13,VS_SMALL,2,1000,true)&&vhCompactProgress()==3&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==3);
    const VhRecord *r=vhGet(2,VS_SMALL);
    assert(r->words==2&&r->targets==1&&r->bestRun==2200&&r->longest==22);
    f=fopen("vh-test.cfg.vh20","wb");assert(f&&fwrite("WVH2",1,4,f)==4&&!fclose(f));
    vhLoad(cfg);assert(vhCompactProgress()==2&&!vhGet(13,VS_SMALL)->words);
    assert(!unlink("vh-test.cfg.vh20")&&!mkdir("vh-test.cfg.vh20",0700));
    assert(vhNote(13,VS_SMALL,2,1000,true)&&!vhFlush()&&vhSaveError());
    assert(!rmdir("vh-test.cfg.vh20")&&vhFlush()&&!vhSaveError());
    vhLoad(cfg);assert(vhCompactProgress()==3);
    char bytes[7]={0};f=fopen(cfg,"rb");assert(f&&fread(bytes,1,6,f)==6&&!fclose(f)&&!strcmp(bytes,"legacy"));
    // Import the newest old-format slot, preserve both old files and write new slots.
    unlink("vh-test.cfg.vh20");unlink("vh-test.cfg.vh21");
    oldSlot("vh-test.cfg.vh0",40,1);oldSlot("vh-test.cfg.vh1",41,2);
    vhLoad(cfg);assert(vhCompactProgress()==2&&vhGet(0,VS_SMALL)->longest==21);
    assert(vhNote(20,VS_SMALL,2,500,true)&&vhFlush());
    vhLoad(cfg);assert(vhCompactProgress()==3&&vhGet(20,VS_SMALL)->longest==2);
    f=fopen("vh-test.cfg.vh1","rb");char magic[4];assert(f&&fread(magic,1,4,f)==4&&!memcmp(magic,"WVH1",4)&&!fclose(f));
    unlink("vh-test.cfg.vh0");unlink("vh-test.cfg.vh1");
    vhLoad(NULL);assert(!vhPersistent()&&!vhCompactProgress());
    assert(vhNote(10,VS_LARGE,64,10000,true)&&!vhFlush());
    assert(vhGet(10,VS_LARGE)->longest==64&&!vhCompactProgress());
    unlink(cfg);unlink("vh-test.cfg.vh20");unlink("vh-test.cfg.vh21");
    puts("WORD HUNT CAREER QA: cumulative targets, 63 records, reload, torn write, retry, legacy bytes, session mode");
    return 0;
}

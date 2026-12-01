// Verify that expanded Cyrillic packs keep existing shelf-start saves valid.
#include "script_board.h"
#include "script_checkpoint.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *image[3];
    size_t size[3];
    V4Dict dict;
    V4Tiles tiles;
    V4Pools pools;
} Pack;
static void load(Pack *p, const char *root, const char *code)
{
    const char *names[] = {"dict.bin", "tiles.bin", "pools.bin"};
    for (int i=0;i<3;i++) {
        char path[4096];
        int n=snprintf(path,sizeof path,"%s/%s/%s",root,code,names[i]);
        assert(n>0 && (size_t)n<sizeof path);
        FILE *f=fopen(path,"rb"); assert(f);
        assert(!fseek(f,0,SEEK_END)); long len=ftell(f); assert(len>0);
        rewind(f); p->size[i]=(size_t)len; p->image[i]=malloc(p->size[i]);
        assert(p->image[i] && fread(p->image[i],1,p->size[i],f)==p->size[i]); fclose(f);
    }
    assert(v4DictOpen(&p->dict,p->image[0],p->size[0]));
    assert(v4TilesOpen(&p->tiles,p->image[1],p->size[1],&p->dict));
    assert(v4PoolsOpen(&p->pools,p->image[2],p->size[2],&p->dict));
}
int main(int argc,char **argv)
{
    assert(argc==3);
    const char *codes[]={"ru","uk"};
    const uint32_t expected[]={0x1ffdb3d9u,0x27bbee98u};
    for(int i=0;i<2;i++) {
        Pack old={0},new={0}; load(&old,argv[1],codes[i]); load(&new,argv[2],codes[i]);
        assert(scriptCheckpointTag(&old.dict,&old.tiles,&old.pools)==expected[i]);
        assert(scriptCheckpointTag(&new.dict,&new.tiles,&new.pools)==expected[i]);
        for (uint32_t seed=1;seed<=128;seed++) {
            ScriptBoard a={0},b={0};
            int len=4+(int)(seed%6);
            assert(scriptBoardStartPass(&a,&old.dict,&old.tiles,&old.pools,seed,len));
            assert(scriptBoardStartPass(&b,&new.dict,&new.tiles,&new.pools,seed,len));
            assert(scriptBoardPlantOpeningWords(&a,&old.dict,&old.tiles,&old.pools,seed,NULL,NULL,NULL)==
                   scriptBoardPlantOpeningWords(&b,&new.dict,&new.tiles,&new.pools,seed,NULL,NULL,NULL));
            assert(!memcmp(&a,&b,sizeof a));
        }
        for(int j=0;j<3;j++){free(old.image[j]);free(new.image[j]);}
        printf("%s: checkpoint tag retained; 128 opening shelves identical\n",codes[i]);
    }
    return 0;
}

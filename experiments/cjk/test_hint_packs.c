// Exercise the actual generated expanded packs, not just starter fixtures.
#include "cjk_core.h"
#include "cjk_pack.h"
#include "cjk_ui_ids.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc!=2){fprintf(stderr,"usage: %s PACK_DIRECTORY\n",argv[0]);return 1;}
    unsigned totalFound=0;
    unsigned long long total=0;
    for(unsigned locale=0;locale<8;locale++){
        CjPack pack={0};char path[512];
        int n=snprintf(path,sizeof path,"%s/%u.bin",argv[1],locale);
        assert(n>0&&(size_t)n<sizeof path);
        assert(cjPackOpen(&pack,path,locale,UI_COUNT));
        unsigned long long visits=0;
        unsigned found=0;
        for(unsigned seed=1;seed<=128;seed++){
            CjGame g;
            assert(cjStartMode(&g,&pack.lex,seed,CJ_FIRE_NORMAL,1,0));
            if(seed%2)g.flame[(seed*17)%CJ_CELLS]=1;
            if(seed%3==0)g.burnTick=g.burnEvery-1;
            CjGame before=g;
            assert(cjHint(&g)&&cjSelected(&g)>=0);
            assert(cjHintVisits<=48000);
            before.len=g.len;memcpy(before.chain,g.chain,sizeof g.chain);
            assert(!memcmp(&before,&g,sizeof g));
            found++;visits+=cjHintVisits;
        }
        printf("locale %u: %u/128 legal hints, %llu DFS visits\n",locale,found,visits);
        total+=visits;totalFound+=found;cjPackClose(&pack);
    }
    printf("TOTAL %u/1024 legal hints, %llu DFS visits\n",totalFound,total);
    return 0;
}

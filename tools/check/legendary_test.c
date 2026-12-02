#include "legendary.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void){
    LegendShelf s={0};
    const unsigned tileCounts[]={51,45,55,56};
    const unsigned letterCounts[]={51,45,56,56};
    uint8_t firstRoute[LEG_CELLS]={0};unsigned varied=0;
    unsigned runs=0;
    for(unsigned k=0;k<LEG_COUNT;k++)for(unsigned seed=0;seed<256;seed++){
        legendStart(&s,k,seed);
        assert(s.count==tileCounts[k]&&strlen(legendText(k))==letterCounts[k]);
        if(k==3){if(!seed)memcpy(firstRoute,s.solution,sizeof firstRoute);else if(memcmp(firstRoute,s.solution,sizeof firstRoute))varied++;}
        assert(!s.length&&!s.won&&!legendSubmit(&s)&&!legendAdd(&s,LEG_CELLS));
        assert(legendAdd(&s,s.solution[0]));
        assert(!legendAdd(&s,s.solution[0]));
        assert(!legendAdd(&s,s.solution[s.count-1])||
               legendAdjacent(s.solution[0],s.solution[s.count-1]));
        legendClear(&s);
        for(unsigned i=0;i<s.count;i++){
            assert(s.tile[s.solution[i]]==s.target[i]);
            if(i)assert(legendAdjacent(s.solution[i-1],s.solution[i]));
            for(unsigned j=0;j<i;j++)assert(s.solution[i]!=s.solution[j]);
            assert(legendAdd(&s,s.solution[i]));
        }
        assert(s.length==s.count);
        assert(legendAdd(&s,s.solution[s.count-2])&&s.length==s.count-1);
        assert(!legendSubmit(&s));
        assert(legendAdd(&s,s.solution[s.count-1]));
        char original=s.tile[s.solution[0]];
        s.tile[s.solution[0]]=original=='z'?'a':'z';
        assert(!legendSubmit(&s));
        s.tile[s.solution[0]]=original;
        assert(legendSubmit(&s)&&s.won&&!legendSubmit(&s)&&!legendBack(&s));
        runs++;
    }
    assert(varied>200);
    const char *cfg="legendary-test.cfg";
    remove("legendary-test.cfg.leg0");remove("legendary-test.cfg.leg1");remove("legendary-test.cfg.leg2");remove("legendary-test.cfg.leg3");
    assert(!legendReadAwards(cfg)&&!legendReadAwards(NULL));
    for(unsigned k=0;k<LEG_COUNT;k++){
        assert(legendWriteAward(cfg,k));
        assert(legendWriteAward(cfg,k)); // idempotent
        assert(legendReadAwards(cfg)==((1u<<(k+1))-1));
    }
    FILE *f=fopen("legendary-test.cfg.leg1","wb");assert(f);
    assert(fwrite("bad",1,3,f)==3&&!fclose(f));
    assert(legendReadAwards(cfg)==13);
    remove("legendary-test.cfg.leg0");remove("legendary-test.cfg.leg1");remove("legendary-test.cfg.leg2");remove("legendary-test.cfg.leg3");
    printf("Legendary QA: %u guaranteed-solvable boards, exact chains and separate award markers\n",runs);
    return 0;
}

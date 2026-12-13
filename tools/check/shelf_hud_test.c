#include "shelf_hud.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned changed(const VsGame *g,const VsHudInfo *i,const uint32_t old[4]){
    uint32_t now[4];vsHudSignatures(g,i,now);
    unsigned mask=0;
    for(unsigned k=0;k<4;k++)if(now[k]!=old[k])mask|=1u<<k;
    return mask;
}
int main(void){
    unsigned slices=0,baseline=0;
    for(unsigned mode=0;mode<3;mode++){
        VsGame g={0};g.size=2;g.cols=g.rows=10;g.cells=100;g.targetTiles=20;
        VsHudInfo i={.flavor=mode,.locale=mode==0?0:mode==1?12:13,
            .prefix=2,.palette=9,.target=0x1234,.record=4,.footer=7};
        uint32_t old[4];vsHudSignatures(&g,&i,old);
        assert(!changed(&g,&i,old));
        g.epoch++; // equal-length alternate selection/cursor activity
        assert(changed(&g,&i,old)==4);
        g.epoch--;i.prefix++;
        assert(changed(&g,&i,old)==3);i.prefix--;
        i.target++;
        assert(changed(&g,&i,old)==(mode==VS_HUD_LATIN?2:3));i.target--;
        g.score++;
        assert(changed(&g,&i,old)==2);g.score--;
        i.record++;
        assert(changed(&g,&i,old)==(mode==VS_HUD_NATIVE?8:4));i.record--;
        i.footer++;assert(changed(&g,&i,old)==8);i.footer--;
        g.rejected=true;
        assert(changed(&g,&i,old)==(mode==VS_HUD_LATIN?4:6));g.rejected=false;
        g.hintShown=true;g.hintUses=1;
        assert(changed(&g,&i,old)==(mode==VS_HUD_LATIN?4:6));g.hintShown=false;g.hintUses=0;
        if(mode==VS_HUD_NATIVE){
            i.definition=200001;assert(changed(&g,&i,old)==12);i.definition=0;
        }
        i.palette++;assert(changed(&g,&i,old)==15);i.palette--;
        i.locale++;assert(changed(&g,&i,old)==15);i.locale--;
        g.logOpen=true;assert(changed(&g,&i,old)==15);
        uint32_t log[4];vsHudSignatures(&g,&i,log);
        g.epoch++;assert(changed(&g,&i,log)==15);
        g.logOpen=false;assert(changed(&g,&i,log)==15);
        // Ordinary 20-tile selection: three quarters of it spells a
        // target, remaining tiles leave the prefix and score unchanged.
        vsHudSignatures(&g,&i,old);
        for(unsigned step=0;step<20;step++){
            g.epoch++;g.len++;
            if(step<15)i.prefix++;
            unsigned mask=changed(&g,&i,old);
            assert(mask&4);assert(!(mask&8));
            for(unsigned k=0;k<4;k++)slices+=(mask>>k)&1u;
            baseline+=4;
            vsHudSignatures(&g,&i,old);
        }
    }
    assert(slices<baseline);
    printf("WORD HUNT HUD QA: %u dirty slices vs %u full epoch invalidations; all three layouts, status/record/log changes\n",slices,baseline);
    return 0;
}

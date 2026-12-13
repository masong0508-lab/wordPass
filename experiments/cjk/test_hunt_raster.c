#include "cjk_hunt_raster.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned pixels=0;
    for(unsigned side=10;side<=12;side+=2){
        const uint8_t *map=cjHuntMap(side);
        assert(map);
        for(unsigned mask=0;mask<65536;mask++)for(unsigned x=0;x<side;x++){
            assert((mask&(1u<<(15-map[x])))==(mask&(1u<<(15-x*16/side))));
            pixels++;
        }
    }
    assert(!cjHuntMap(11));
    VsRaster bank[2]={0};
    uint16_t keys[100];uint8_t style[100]={0};
    for(unsigned i=0;i<100;i++)keys[i]=(uint16_t)(0x4e00+i);
    unsigned updates=0,old=0;
    // Each bank must render the initial layout, then only changed cells.
    // Alternate bank flips and include tile edits, changing hand/size,
    // cursor and selection flags and panel changes.
    for(unsigned frame=0;frame<512;frame++){
        unsigned b=frame&1,cell=(frame*13)%100;
        bool left=(frame/128)&1;
        unsigned size=frame<256?2:1,cells=size==2?100:56;
        style[cell]^=1;
        if(frame%7==0)keys[cell]^=0x0100;
        bool full=vsRasterBegin(&bank[b],size,left,false);
        for(unsigned i=0;i<cells;i++){
            bool expected=full||bank[b].tile[i]!=keys[i]||bank[b].style[i]!=style[i];
            bool changed=vsRasterCell(&bank[b],i,keys[i],style[i],full);
            assert(changed==expected);
            updates+=changed;old++;
        }
        unsigned panel=frame%16;
        bool changed=full||bank[b].panel!=panel;
        assert(vsRasterPanel(&bank[b],panel,full)==changed);
        for(unsigned i=0;i<cells;i++)assert(bank[b].tile[i]==keys[i]&&bank[b].style[i]==style[i]);
    }
    assert(updates<old/4);
    // Exact theme/locale invalidation: a palette or language change
    // must never reuse pixels from the previous renderer.
    assert(vsRasterTheme(&bank[0],1,0x1234,0x5678,0x9abc));
    assert(!vsRasterTheme(&bank[0],1,0x1234,0x5678,0x9abc));
    assert(vsRasterTheme(&bank[0],11,0x1234,0x5678,0x9abc));
    assert(vsRasterTheme(&bank[0],11,0x1234,0x5679,0x9abc));
    assert(vsRasterTheme(&bank[0],13,0x1234,0x5679,0x9abc));
    assert(vsRasterBegin(&bank[0],1,false,true));
    assert(vsRasterCell(&bank[0],0,keys[0],style[0],true));
    assert(vsRasterPanel(&bank[0],0,true));
    printf("NATIVE HUNT RASTER QA: %u exact scaled pixel comparisons; %u changed cell draws vs %u full draws\n",pixels,updates,old);
    return 0;
}

#include "shelf_hud.h"

// Shared by Latin, Cyrillic and native-script rendering. Keep one copy in
// the linked image; these UI signatures do not need pixel-loop ARM code.
void vsHudSignatures(const VsGame *v,const VsHudInfo *i,uint32_t out[4]){
    uint32_t base=vsHudMix(0x8c470000u+i->flavor,i->locale);
    base=vsHudMix(base,i->palette);
    base=vsHudMix(base,v->logOpen);
    if(v->logOpen){
        // Ledger rows occupy every band. A layout switch also needs to
        // erase all old log pixels, even if other fields did not change.
        uint32_t log=vsHudMix(base,v->epoch);
        for(unsigned k=0;k<4;k++)out[k]=vsHudMix(log,k);
        return;
    }
    uint32_t header=vsHudMix(base,v->size);
    header=vsHudMix(header,v->cols);
    header=vsHudMix(header,v->rows);
    header=vsHudMix(header,v->sideCount);
    header=vsHudMix(header,v->streak);
    uint32_t target=vsHudMix(base,v->targetTiles);
    target=vsHudMix(target,i->target);
    target=vsHudMix(target,i->prefix);
    uint32_t score=vsHudMix(target,v->score);
    score=vsHudMix(score,v->goals);
    uint32_t status=vsHudMix(base,(unsigned)v->waiting|((unsigned)v->matched<<1)|
        ((unsigned)v->rejected<<2)|((unsigned)v->hintShown<<3)|
        ((unsigned)v->hintUses<<4)|((unsigned)v->sideBlocked<<7));
    // Native chain-length text starts at y88 and crosses row 96.
    if(i->flavor==VS_HUD_NATIVE)status=vsHudMix(status,v->len);
    out[0]=vsHudMix(header,i->flavor==VS_HUD_LATIN?
        vsHudMix(v->targetTiles,i->prefix):target);
    out[1]=i->flavor==VS_HUD_LATIN?score:vsHudMix(score,status);
    // Epoch is intentionally conservative for the live spelling/last
    // word, so equal-length backtracking or alternate paths stay fresh.
    out[2]=vsHudMix(status,v->epoch);
    out[2]=vsHudMix(out[2],v->points);
    out[3]=vsHudMix(base,i->footer);
    if(i->flavor==VS_HUD_NATIVE){
        // Definition at y138 spans the third/fourth bands.
        out[2]=vsHudMix(out[2],i->definition);
        out[3]=vsHudMix(vsHudMix(out[3],i->definition),i->record);
    }else out[2]=vsHudMix(out[2],i->record);
}

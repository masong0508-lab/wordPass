#include "cjk_core.h"
#include <string.h>
#include <limits.h>
static bool cellOK(int i){return i>=0 && i<CJ_CELLS;}
// Ascending neighbor order matches the original all-cell scan. The sentinel
// permits fast, bounded traversal without division or a per-node 36-cell scan.
static const uint8_t neighbors[CJ_CELLS][7]={
    {1,6,255,255,255,255,255},
    {0,2,6,7,255,255,255},
    {1,3,7,8,255,255,255},
    {2,4,8,9,255,255,255},
    {3,5,9,10,255,255,255},
    {4,10,11,255,255,255,255},
    {0,1,7,12,13,255,255},
    {1,2,6,8,13,14,255},
    {2,3,7,9,14,15,255},
    {3,4,8,10,15,16,255},
    {4,5,9,11,16,17,255},
    {5,10,17,255,255,255,255},
    {6,13,18,255,255,255,255},
    {6,7,12,14,18,19,255},
    {7,8,13,15,19,20,255},
    {8,9,14,16,20,21,255},
    {9,10,15,17,21,22,255},
    {10,11,16,22,23,255,255},
    {12,13,19,24,25,255,255},
    {13,14,18,20,25,26,255},
    {14,15,19,21,26,27,255},
    {15,16,20,22,27,28,255},
    {16,17,21,23,28,29,255},
    {17,22,29,255,255,255,255},
    {18,25,30,255,255,255,255},
    {18,19,24,26,30,31,255},
    {19,20,25,27,31,32,255},
    {20,21,26,28,32,33,255},
    {21,22,27,29,33,34,255},
    {22,23,28,34,35,255,255},
    {24,25,31,255,255,255,255},
    {25,26,30,32,255,255,255},
    {26,27,31,33,255,255,255},
    {27,28,32,34,255,255,255},
    {28,29,33,35,255,255,255},
    {29,34,255,255,255,255,255},
};
bool cjAdjacent(int a,int b){
    if(!cellOK(a)||!cellOK(b))return false;
    for(const uint8_t *p=neighbors[a];*p!=255;p++)if(*p==b)return true;
    return false;
}
static uint32_t next(CjGame *g){g->rng=g->rng*1664525u+1013904223u;return g->rng;}
static uint16_t randomChar(CjGame *g){
    const CjWord *w=&g->lex->words[(next(g)>>8)%g->lex->count];
    return w->text[(next(g)>>8)%w->len];
}
static bool tileOK(const CjGame *g,int i){return cellOK(i)&&(!g->opened[i]||g->back[i]);}
#ifdef CJ_LOOKUP_TEST
unsigned cjLookupComparisons;
#endif
static int wordCompare(const CjWord *word,const uint16_t *text,int len){
#ifdef CJ_LOOKUP_TEST
    cjLookupComparisons++;
#endif
    unsigned n=word->len<(unsigned)len?word->len:(unsigned)len;
    for(unsigned i=0;i<n;i++)
        if(word->text[i]!=text[i])return word->text[i]<text[i]?-1:1;
    return (int)word->len-len;
}
int cjLookup(const CjLexicon *lex,const uint16_t *text,int len){
#ifdef CJ_LOOKUP_TEST
    cjLookupComparisons=0;
#endif
    if(!lex||!lex->words||!text||len<2||len>CJ_MAX)return -1;
    if(lex->order&&lex->orderCount){
        unsigned lo=0,hi=lex->orderCount;
        while(lo<hi){
            unsigned mid=lo+(hi-lo)/2;
            if(wordCompare(&lex->words[lex->order[mid]],text,len)<0)lo=mid+1;
            else hi=mid;
        }
        if(lo==lex->orderCount)return -1;
        unsigned id=lex->order[lo];
        return id<lex->count&&wordCompare(&lex->words[id],text,len)==0?(int)id:-1;
    }
    for(unsigned i=0;i<lex->count;i++){
#ifdef CJ_LOOKUP_TEST
        cjLookupComparisons++;
#endif
        if(lex->words[i].len==len&&!memcmp(text,lex->words[i].text,(size_t)len*2))return (int)i;
    }
    return -1;
}
bool cjStartMode(CjGame *g,const CjLexicon *lex,uint32_t seed,int mode,unsigned shelf,uint32_t score){
    if(!g||!lex||!lex->words||!lex->count||mode<CJ_FIRE_OFF||mode>CJ_FIRE_FAST||!shelf||shelf>999)return false;
    for(unsigned i=0;i<lex->count;i++)
        if(lex->words[i].len<2||lex->words[i].len>CJ_MAX)return false;
    memset(g,0,sizeof *g);
    g->lex=lex;g->rng=g->dealSeed=seed;g->score=g->bankedScore=score;
    g->shelf=(uint16_t)shelf;g->fireMode=(int8_t)mode;
    g->focus=-1;g->lastWord=UINT16_MAX;
    if(mode!=CJ_FIRE_OFF){
        unsigned step=shelf>=16?2:shelf>=8?1:0;
        g->heatLimit=(uint8_t)((mode==CJ_FIRE_RELAXED?14:mode==CJ_FIRE_FAST?8:10)-2*step);
        unsigned cadence=mode==CJ_FIRE_RELAXED?5:mode==CJ_FIRE_FAST?2:4;
        g->burnEvery=(uint8_t)(cadence>step?cadence-step:1);
    }
    unsigned password=(next(g)>>8)%lex->count;
    const CjWord *pass=&lex->words[password];
    g->passLen=pass->len;
    memcpy(g->pass,pass->text,(size_t)pass->len*2);
    for(int r=0;r<CJ_ROWS;r++){
        unsigned i=(next(g)>>8)%lex->count;
        if(lex->count>1&&i==password)i=(i+1)%lex->count;
        const CjWord *w=&lex->words[i];
        int begin=(int)((next(g)>>8)%(CJ_COLS-w->len+1));
        for(int c=0;c<CJ_COLS;c++)
            g->tile[c*CJ_ROWS+r]=(c>=begin&&c<begin+w->len)?w->text[c-begin]:randomChar(g);
    }
    // Sample positions without replacement, with a hard bounded loop.
    uint8_t order[CJ_CELLS];for(int i=0;i<CJ_CELLS;i++)order[i]=(uint8_t)i;
    for(int i=0;i<g->passLen;i++){
        int j=i+(int)((next(g)>>8)%(CJ_CELLS-i));
        uint8_t tmp=order[i];order[i]=order[j];order[j]=tmp;
        g->back[order[i]]=(uint8_t)(i+1);
    }
    return true;
}
bool cjStart(CjGame *g,const CjLexicon *lex,uint32_t seed){
    return cjStartMode(g,lex,seed,CJ_FIRE_OFF,1,0);
}
bool cjComplete(const CjGame *g){
    return g&&g->passLen&&g->foundMask==((1u<<g->passLen)-1u);
}
bool cjEnded(const CjGame *g){return g&&(g->loss||cjComplete(g));}
bool cjNextShelf(CjGame *g){
    return g&&cjComplete(g)&&!g->loss&&g->shelf<999&&
        cjStartMode(g,g->lex,g->dealSeed+0x9e3779b9u,g->fireMode,g->shelf+1u,g->score);
}
bool cjRetryShelf(CjGame *g){
    return g&&g->loss&&cjStartMode(g,g->lex,g->dealSeed,g->fireMode,g->shelf,g->bankedScore);
}
int cjWordHeat(int len){return len<2?0:len==2?3:len==3?2:len==4?1:0;}
int cjHeatCost(const CjGame *g,int base){
    if(!g||!g->heatLimit)return 0;
    unsigned late=g->turns>=12?1+(g->turns-12)/6:0;
    return base+(int)(late>8?8:late);
}
bool cjPeelBlocked(const CjGame *g,int cell){
    return g&&cellOK(cell)&&!g->opened[cell]&&
        (g->flame[cell]||(cell%CJ_ROWS&&g->flame[cell-1]));
}
// Fire is an overlay on the character tiles. Movement uses only public
// tile geometry; secret coordinates and characters never affect ignition.
static int fireLanding(const CjGame *g,int cell,int end){
    int below=cell+1;
    while(below<end&&g->opened[below]&&!g->back[below])below++;
    return below;
}
static bool fireStep(CjGame *g){
    for(int c=0;c<CJ_COLS;c++)if(g->flame[c*CJ_ROWS+CJ_ROWS-1])return false;
    for(int c=0;c<CJ_COLS;c++)for(int r=CJ_ROWS-2;r>=0;r--){
        int p=c*CJ_ROWS+r;
        if(!g->flame[p])continue;
        int end=(c+1)*CJ_ROWS,q=fireLanding(g,p,end);
        if(q==end)return false;
        if(g->opened[q]||g->flame[q])continue;
        g->flame[p]=0;g->flame[q]=1;
    }
    return true;
}
static bool ignite(CjGame *g){
    unsigned start=(next(g)>>8)%CJ_COLS;
    for(int pass=0;pass<2;pass++)for(unsigned k=0;k<CJ_COLS;k++){
        int col=(int)((start+k)%CJ_COLS),first=-1;bool burning=false;
        for(int r=0;r<CJ_ROWS;r++){
            int p=col*CJ_ROWS+r;
            burning|=g->flame[p]!=0;
            if(first<0&&!g->opened[p]&&!g->flame[p])first=p;
        }
        if(first>=0&&(pass||!burning)){g->flame[first]=1;return true;}
    }
    return false;
}
static void spendTurn(CjGame *g,int base,int cleared){
    int cost=cjHeatCost(g,base);g->turns++;
    if(!g->heatLimit)return;
    if(cjComplete(g)){
        unsigned speed=g->turns<16?16-g->turns:0;
        g->score+=100u*g->shelf+10u*speed;return;
    }
    int heat=(int)g->heat+cost-2*cleared;
    g->heat=(uint8_t)(heat>0?heat:0);
    if(++g->burnTick>=g->burnEvery){
        g->burnTick=0;
        if(!fireStep(g)){g->loss=CJ_LOSS_FIRE;g->len=0;return;}
    }
    if(g->heat>=g->heatLimit){
        if(ignite(g))g->heat=0;
        else g->heat=g->heatLimit-1;
    }
}
bool cjAddWithLimit(CjGame *g,int cell,unsigned limit){
    if(limit<2||limit>CJ_CHAIN_MAX||!g||g->len>limit||cjEnded(g)||!tileOK(g,cell))return false;
    for(unsigned i=0;i<g->len;i++)if(g->chain[i]==cell){
        if(i+1==g->len)return false;
        g->len=(uint8_t)(i+1);return true;
    }
    if(g->len==limit||(g->len&&!cjAdjacent(g->chain[g->len-1],cell)))return false;
    g->chain[g->len++]=(uint8_t)cell;return true;
}
bool cjAdd(CjGame *g,int cell){return cjAddWithLimit(g,cell,CJ_MAX);}
int cjSelectedWith(const CjGame *g,CjExtraLookup extra,void *context){
    if(!g||!g->lex||cjEnded(g)||g->len<2||g->len>(extra?CJ_CHAIN_MAX:CJ_MAX))return -1;
    uint16_t word[CJ_CHAIN_MAX];uint64_t used=0;
    for(unsigned i=0;i<g->len;i++){
        int p=g->chain[i];if(!tileOK(g,p)||(used&(UINT64_C(1)<<p))||(i&&!cjAdjacent(g->chain[i-1],p)))return -1;
        used|=UINT64_C(1)<<p;word[i]=g->tile[p];
    }
    int index=cjLookup(g->lex,word,g->len);
    if(index>=0||!extra)return index;
    index=extra(context,word,g->len);
    return index>=0&&index<=INT_MAX-g->lex->count?g->lex->count+index:-1;
}
int cjSelected(const CjGame *g){return cjSelectedWith(g,NULL,NULL);}
int cjSubmitWith(CjGame *g,CjExtraLookup extra,void *context){
    int index=cjSelectedWith(g,extra,context);if(index<0)return -1;
    int n=g->len;g->focus=(int8_t)g->chain[n-1];
    g->surveyed[(unsigned)g->focus]=1;
    int cleared=0;
    for(int i=0;i<n;i++){
        int p=g->chain[i];cleared+=g->flame[p]!=0;g->flame[p]=0;
        if(!g->opened[p])g->tile[p]=randomChar(g);
    }
    g->score+=(uint32_t)(10*n+n*n+20*cleared);g->words++;g->lastWord=index<g->lex->count?(uint16_t)index:UINT16_MAX;g->len=0;
    spendTurn(g,cjWordHeat(n),cleared);
    return index;
}
bool cjSubmit(CjGame *g){return cjSubmitWith(g,NULL,NULL)>=0;}
int cjClue(const CjGame *g,int cell){
    if(!g||!cellOK(cell)||(!g->opened[cell]&&!g->surveyed[cell]))return -1;
    int n=0;for(const uint8_t *p=neighbors[cell];*p!=255;p++)n+=g->back[*p]!=0;
    return n;
}
bool cjEvidence(const CjGame *g,int cell,int *remaining,int *covered){
    if(!remaining||!covered||cjClue(g,cell)<0)return false;
    int left=0,unknown=0;
    for(const uint8_t *p=neighbors[cell];*p!=255;p++)if(!g->opened[*p]){
        unknown++;left+=g->back[*p]!=0;
    }
    *remaining=left;*covered=unknown;return true;
}
int cjNextUsefulClue(const CjGame *g,int after){
    if(!g||cjEnded(g))return -1;
    int start=cellOK(after)?after:CJ_CELLS-1;
    int fallback=-1,current=-1;
    for(int step=1;step<=CJ_CELLS;step++){
        int cell=(start+step)%CJ_CELLS,left,covered;
        if(!cjEvidence(g,cell,&left,&covered)||!covered||left<0||left>covered)continue;
        bool inspect=false;
        for(const uint8_t *p=neighbors[cell];*p!=255;p++)
            if(!g->opened[*p]&&!cjPeelBlocked(g,*p)){inspect=true;break;}
        if(!inspect)continue;
        // Even a decisive current clue must not trap the player when another
        // informative clue exists. Only published evidence may be inspected.
        if(cell==after){current=cell;continue;}
        if(left==0||left==covered)return cell;
        if(fallback<0)fallback=cell;
    }
    return fallback>=0?fallback:current;
}
int cjPeel(CjGame *g,int cell){
    if(!g||!cellOK(cell)||cjEnded(g))return -1;
    if(g->opened[cell]){g->focus=(int8_t)cell;return -1;}
    if(cjPeelBlocked(g,cell))return -2;
    g->opened[cell]=1;g->focus=(int8_t)cell;g->len=0;
    int index=g->back[cell];
    if(index){int p=index-1;g->foundMask|=(uint8_t)(1u<<p);g->tile[cell]=g->pass[p];}
    spendTurn(g,1,0);return index;
}
#ifdef CJ_HINT_TEST
unsigned cjHintVisits;
#define HINT_VISIT() (++cjHintVisits)
#else
#define HINT_VISIT() ((void)0)
#endif
enum { HINT_FIRE_BUDGET=12000,HINT_GENERAL_BUDGET=24000 };
static uint64_t fireExitMask(const CjGame *g){
    uint64_t exits=0;
    for(int c=0;c<CJ_COLS;c++){
        int end=(c+1)*CJ_ROWS;
        for(int p=c*CJ_ROWS;p<end;p++)
            if(g->flame[p]&&fireLanding(g,p,end)==end)exits|=UINT64_C(1)<<p;
    }
    return exits;
}
// For the fallback's deepest row, any matching flame is enough. The due
// pass has no row restriction and must clear each cell in its target mask.
static bool walk(const CjGame *g,const CjWord *w,int cell,int d,uint64_t used,
                 uint8_t path[CJ_MAX],unsigned *budget,int urgent,uint64_t pending){
    if(!*budget||!tileOK(g,cell))return false;
    uint64_t bit=UINT64_C(1)<<cell;
    if(used&bit)return false;
    HINT_VISIT();--*budget;
    if(g->tile[cell]!=w->text[d])return false;
    if(pending&bit)pending=urgent>=0?0:pending&~bit;
    if(pending&&urgent>=0){
        int left=w->len-d-1,row=cell%CJ_ROWS;
        if(row+left<urgent||row-left>urgent)return false;
    }
    path[d]=(uint8_t)cell;
    if(d+1==w->len)return !pending;
    used|=bit;
    for(const uint8_t *p=neighbors[cell];*p!=255;p++)
        if(walk(g,w,*p,d+1,used,path,budget,urgent,pending))return true;
    return false;
}
// Stack-only index of playable root tiles, ordered by codepoint then cell.
// A 64-slot table holds at most 36 distinct glyphs, so probing always ends.
// Each entry packs codepoint, first root index, and multiplicity (nonzero).
typedef struct {
    uint32_t key[CJ_CELLS], glyph[64];
    uint64_t following[CJ_CELLS];
    uint64_t followingReady;
    unsigned count;
} HintRoots;
static unsigned glyphSlot(const HintRoots *roots,uint16_t cp){
    unsigned slot=(cp^(cp>>6))&63u;
    while(roots->glyph[slot]&&(roots->glyph[slot]>>16)!=cp)slot=(slot+1)&63u;
    return slot;
}
static void rootsBuild(const CjGame *g,HintRoots *roots){
    roots->count=0;
    memset(roots->glyph,0,sizeof roots->glyph);
    roots->followingReady=0;
    for(int p=0;p<CJ_CELLS;p++)if(tileOK(g,p)){
        uint32_t key=((uint32_t)g->tile[p]<<6)|(unsigned)p;
        unsigned j=roots->count++;
        while(j&&roots->key[j-1]>key){roots->key[j]=roots->key[j-1];j--;}
        roots->key[j]=key;
    }
    for(unsigned i=0;i<roots->count;){
        uint16_t cp=(uint16_t)(roots->key[i]>>6);
        unsigned end=i+1;
        while(end<roots->count&&(roots->key[end]>>6)==cp)end++;
        roots->glyph[glyphSlot(roots,cp)]=((uint32_t)cp<<16)|(i<<8)|(end-i);
        i=end;
    }
}
// Cache the actual neighboring glyphs of one root group only when needed.
// A bit names the first root index (0..35). Unused rows are never cleared.
// Open holes cannot form an edge, while visible password diamonds can.
static uint64_t rootsFollowing(const CjGame *g,HintRoots *roots,uint32_t entry){
    unsigned start=(entry>>8)&255u,end=start+(entry&255u);
    uint64_t ready=UINT64_C(1)<<start;
    if(roots->followingReady&ready)return roots->following[start];
    uint64_t result=0;
    for(unsigned i=start;i<end;i++){
        unsigned cell=roots->key[i]&63u;
        for(const uint8_t *p=neighbors[cell];*p!=255;p++)if(tileOK(g,*p)){
            uint32_t next=roots->glyph[glyphSlot(roots,g->tile[*p])];
            result|=UINT64_C(1)<<((next>>8)&255u);
        }
    }
    roots->followingReady|=ready;roots->following[start]=result;return result;
}
// Reject words with unavailable copies or a disconnected consecutive pair.
// These necessary conditions spend no DFS budget and keep dictionary/cell
// order intact. Passing them still requires a full unique-cell path search.
static bool rootsHaveWord(const HintRoots *roots,const CjWord *word){
    for(unsigned d=1;d<word->len;d++){
        uint16_t cp=word->text[d];
        unsigned copies=1;
        for(unsigned j=0;j<d;j++)copies+=word->text[j]==cp;
        if((roots->glyph[glyphSlot(roots,cp)]&255u)<copies)return false;
    }
    return true;
}
// Keep the uncommon graph walk out of the short-word search's hot loop.
static __attribute__((noinline)) bool rootsCanJoin(const CjGame *g,HintRoots *roots,const CjWord *word,uint32_t previous){
    for(unsigned d=1;d<word->len;d++){
        uint32_t entry=roots->glyph[glyphSlot(roots,word->text[d])];
        if(!(rootsFollowing(g,roots,previous)&(UINT64_C(1)<<((entry>>8)&255u))))return false;
        previous=entry;
    }
    return true;
}
static bool findHint(CjGame *g,HintRoots *roots,int urgent,uint64_t target,unsigned budget){
    unsigned minLen=0;
    if(urgent<0)for(uint64_t mask=target;mask;mask&=mask-1)minLen++;
    if(minLen>CJ_MAX)return false;
    unsigned filterAfter=budget>128?budget-128:0;
    uint8_t path[CJ_MAX];
    for(unsigned w=0;w<g->lex->count&&budget;w++){
        const CjWord *word=&g->lex->words[w];
        if(word->len<minLen)continue;
        uint16_t first=word->text[0];
        uint32_t entry=roots->glyph[glyphSlot(roots,first)];
        if(!entry||!rootsHaveWord(roots,word))continue;
        // Usual two/three-glyph hints need no graph setup. Long candidates
        // and a search which has begun spending work get the exact filter.
        if((word->len>3||budget<filterAfter)&&!rootsCanJoin(g,roots,word,entry))continue;
        unsigned start=(entry>>8)&255u,end=start+(entry&255u);
        for(unsigned i=start;i<end&&budget;i++)
            if(walk(g,word,(int)(roots->key[i]&63),0,0,path,&budget,urgent,target)){
                g->len=word->len;memcpy(g->chain,path,g->len);return true;
            }
    }
    return false;
}
bool cjHint(CjGame *g){
#ifdef CJ_HINT_TEST
    cjHintVisits=0;
#endif
    if(!g||!g->lex||cjEnded(g))return false;
    HintRoots roots;rootsBuild(g,&roots);
    if(g->heatLimit&&(uint8_t)(g->burnTick+1)>=g->burnEvery){
        // Submitting a word clears flames and refills glyphs while keeping
        // the openings, so the visible exit geometry already predicts loss.
        uint64_t exits=fireExitMask(g);
        if(exits&&findHint(g,&roots,-1,exits,HINT_FIRE_BUDGET))return true;
    }
    for(int row=CJ_ROWS-1;row>=0;row--){
        uint64_t flames=0;
        for(int c=0;c<CJ_COLS;c++){
            int cell=c*CJ_ROWS+row;
            if(g->flame[cell])flames|=UINT64_C(1)<<cell;
        }
        if(flames){
            if(findHint(g,&roots,row,flames,HINT_FIRE_BUDGET))return true;
            break;
        }
    }
    return findHint(g,&roots,-1,0,HINT_GENERAL_BUDGET);
}
int cjTrainingStep(const CjGame *g){
    if(!g||!g->lex||g->heatLimit||cjEnded(g))return 0;
    if(!g->words)return 1;
    unsigned opened=0;for(int i=0;i<CJ_CELLS;i++)opened+=g->opened[i]!=0;
    return opened==0?2:opened==1?3:4;
}
unsigned cjDailyVocabulary(unsigned count,int date){
    return date>0&&date<=20261127&&count>132?132:count;
}
unsigned cjDailyVocabularyForLocale(unsigned locale,unsigned count,int date){
    static const uint16_t published[8]={252,252,252,141,157,160,165,93};
    static const uint16_t released[8]={252,252,252,159,176,160,195,93};
    if(locale<3)count=cjDailyVocabulary(count,date);
    if(locale<8&&date>0&&date<=20261128&&count>published[locale])
        count=published[locale];
    if(locale<8&&date>0&&date<=20261129&&count>released[locale])
        count=released[locale];
    return count;
}
bool cjRecover(CjGame *g){
    if(!g||!g->lex||!g->lex->words||!g->lex->count||cjEnded(g))return false;
    CjGame probe=*g;
    if(cjHint(&probe))return false;
    // Pick only from public unopened geometry. Never use hidden positions
    // or password characters to decide which cells or word to plant.
    int a=-1,b=-1;
    unsigned first=(next(&probe)>>8)%CJ_CELLS;
    for(unsigned k=0;k<CJ_CELLS&&a<0;k++){
        int i=(int)((first+k)%CJ_CELLS);
        if(g->opened[i])continue;
        for(int j=0;j<CJ_CELLS;j++)if(!g->opened[j]&&cjAdjacent(i,j)){
            a=i;b=j;break;
        }
    }
    if(a<0)return false;
    unsigned start=(next(&probe)>>8)%g->lex->count;
    for(unsigned k=0;k<g->lex->count;k++){
        const CjWord *w=&g->lex->words[(start+k)%g->lex->count];
        if(w->len!=2)continue;
        g->tile[a]=w->text[0];g->tile[b]=w->text[1];
        g->chain[0]=(uint8_t)a;g->chain[1]=(uint8_t)b;g->len=2;
        g->rng=probe.rng;spendTurn(g,2,0);
        return true;
    }
    return false;
}

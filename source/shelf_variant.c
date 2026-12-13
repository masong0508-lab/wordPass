#include "shelf_variant.h"
#include <stdio.h>
#include <string.h>

VsGame variantShelf;
bool variantLargeAvailable,variantLargeSaved;
static const uint8_t columns[]={5,7,10},rows[]={5,8,10};
static const VsLayout layouts[]={{9,7,38,33,35,29,10},{10,9,27,22,24,19,5},{5,4,20,17,18,15,8}};
static const char *const names[]={"COMPACT SHELF","STANDARD SHELF","GRAND SHELF"};
unsigned vsCapacity(unsigned size){return size<VS_SIZE_COUNT?columns[size]*rows[size]:0;}
VsLayout vsLayout(unsigned size){return layouts[size<VS_SIZE_COUNT?size:VS_STANDARD];}
const char *vsName(unsigned size){return names[size<VS_SIZE_COUNT?size:VS_STANDARD];}
uint32_t vsRandom(VsGame *s){s->rng=s->rng*1664525u+1013904223u;return s->rng;}
bool vsGridBegin(VsGame *s,unsigned size,uint32_t seed){
    if(!s||size>=VS_SIZE_COUNT)return false;
    unsigned epoch=s->epoch+1;
    memset(s,0,sizeof *s);s->epoch=epoch;s->size=size;s->cols=columns[size];s->rows=rows[size];s->cells=vsCapacity(size);
    s->rng=seed;return true;
}
bool vsBegin(VsGame *s,unsigned size,uint32_t seed,const VsRules *rules){
    if(!s||size>=VS_SIZE_COUNT||!rules)return false;
    unsigned total=0;
    for(unsigned i=0;i<26;i++){total+=rules->weight[i];if(rules->weight[i]&&(!rules->value[i]||rules->value[i]>10))return false;}
    if(!total||total>1024)return false;
    VsRules copy=*rules;
    if(!vsGridBegin(s,size,seed))return false;
    s->rules=copy;return true;
}
// Project an actual source spelling onto the active tile alphabet; no
// truncation, fabricated words, or bare Q on a Qu-only shelf.
static unsigned tokenize(const VsGame *s,const char *word,uint8_t *tiles){
    if(!s||!word||!s->cells)return 0;
    unsigned n=0,i=0;
    while(word[i]){
        if(i>=VS_WORD_MAX||word[i]<'a'||word[i]>'z'||n>=s->cells)return 0;
        unsigned ch=(unsigned)(word[i++]-'a');
        if(!s->rules.weight[ch])return 0;
        if(ch=='q'-'a'&&s->rules.qu){if(word[i]!='u'||i>=VS_WORD_MAX)return 0;i++;}
        if(tiles)tiles[n]=(uint8_t)ch;
        n++;
    }
    return i>=3&&n>=3?n:0;
}
unsigned vsFit(const VsGame *s,const char *word){return tokenize(s,word,NULL);}
bool vsAdjacent(const VsGame *s,unsigned a,unsigned b){
    if(!s||a>=s->cells||b>=s->cells||a==b)return false;
    if(!s->rows||s->rows>VS_CELLS||s->cells>VS_CELLS)return false;
    // The column-major hex grid can only connect cells one row apart
    // or in the immediately adjacent column. Eliminate distant pairs
    // before decoding coordinates. Use constant divisors on real fields,
    // so ARM9 does not need general division on this frequent path.
    int delta=(int)b-(int)a;
    int stride=(int)s->rows;
    if(delta>stride+1||delta<-(stride+1))return false;
    unsigned ac,ar;
    switch(s->rows){
        case 5: ac=a/5u;ar=a%5u;break;
        case 8: ac=a>>3;ar=a&7u;break;
        case 10: ac=a/10u;ar=a%10u;break;
        default: ac=a/s->rows;ar=a%s->rows;break;
    }
    if(delta==1&&ar+1<s->rows)return true;
    if(delta==-1&&ar>0)return true;
    if(delta==stride||delta==-stride)return true;
    if(ac&1u)return ar+1<s->rows&&(delta==stride+1||delta==-stride+1);
    return ar>0&&(delta==stride-1||delta==-stride-1);
}
static void reverse(uint8_t *p,unsigned lo,unsigned hi){while(lo<hi){uint8_t t=p[lo];p[lo++]=p[hi];p[hi--]=t;}}
bool vsPlant(VsGame *s,unsigned n){
    if(!s||!n||n>s->cells||s->cells>VS_CELLS||s->size>=VS_SIZE_COUNT||
       s->cols!=columns[s->size]||s->rows!=rows[s->size]||s->cells!=vsCapacity(s->size))return false;
    uint8_t route[VS_CELLS];
    s->targetTiles=n;s->len=0;s->waiting=s->matched=s->rejected=false;
    s->dragActive=s->cursorActive=false;
    s->hintUses=0;s->hintShown=false;s->sideBlocked=VS_SIDE_OK;s->logOpen=false;
    unsigned flags=vsRandom(s)>>29;
    for(unsigned i=0;i<s->cells;i++){
        unsigned c,r;
        if(flags&4){c=i/s->rows;r=i%s->rows;if(c&1)r=s->rows-1-r;}
        else{r=i/s->cols;c=i%s->cols;if(r&1)c=s->cols-1-c;}
        if(flags&1)c=s->cols-1-c;
        if(flags&2)r=s->rows-1-r;
        route[i]=(uint8_t)(c*s->rows+r);
    }
    // Mix a Hamiltonian route before choosing a contiguous segment.
    // Bounded endpoint reversals retain every unique adjacent cell.
    for(unsigned k=0;k<192;k++){
        unsigned end=vsRandom(s)>>31,i=(vsRandom(s)>>8)%s->cells;
        if(!end){if(i>1&&vsAdjacent(s,route[0],route[i]))reverse(route,0,i-1);}
        else if(i+2<s->cells&&vsAdjacent(s,route[s->cells-1],route[i]))reverse(route,i+1,s->cells-1);
    }
    unsigned start=(vsRandom(s)>>8)%(s->cells-n+1);
    for(unsigned i=0;i<n;i++)s->solution[i]=route[start+i];
    s->epoch++;return true;
}
bool vsDeal(VsGame *s,const char *target){
    uint8_t keys[VS_CELLS];unsigned n=tokenize(s,target,keys);if(!n)return false;
    bool same=!s->matched&&s->targetTiles&&!strcmp(s->target,target);
    unsigned hints=same?s->hintUses:0;
    memmove(s->target,target,strlen(target)+1);
    unsigned weight=0;uint16_t cumulative[26];
    for(unsigned i=0;i<26;i++){weight+=s->rules.weight[i];cumulative[i]=(uint16_t)weight;}
    if(!weight||weight>1024)return false;
    // Preserve the exact seeded weighted draw while bounding each lookup
    // to five comparisons, including alphabets with zero-weight letters.
    for(unsigned i=0;i<s->cells;i++){
        unsigned v=(vsRandom(s)>>8)%weight,lo=0,hi=25;
        while(lo<hi){
            unsigned mid=lo+(hi-lo)/2;
            if(v<cumulative[mid])hi=mid;else lo=mid+1;
        }
        s->tile[i]=(uint8_t)lo;
    }
    if(!vsPlant(s,n))return false;
    s->hintUses=(uint8_t)hints;
    if(!same)s->sideCount=0;
    for(unsigned i=0;i<n;i++)s->tile[s->solution[i]]=keys[i];
    return true;
}
bool vsBonusMask(const VsGame *s,uint8_t reserved[VS_CELLS]){
    if(!s||!reserved||s->size>=VS_SIZE_COUNT||s->cols!=columns[s->size]||
       s->rows!=rows[s->size]||s->cells!=vsCapacity(s->size)||!s->targetTiles||
       s->targetTiles>s->cells)return false;
    memset(reserved,0,VS_CELLS);
    for(unsigned i=0;i<s->targetTiles;i++){
        unsigned cell=s->solution[i];
        if(cell>=s->cells||reserved[cell]||(i&&!vsAdjacent(s,s->solution[i-1],cell)))return false;
        reserved[cell]=1;
    }
    return true;
}
// The free-cell mask is tiny (100 cells maximum). Avoid scanning
// every possible path on a nearly full shelf.
unsigned vsBonusFree(const VsGame *s,const uint8_t reserved[VS_CELLS]){
    if(!s||!reserved||s->cells>VS_CELLS)return 0;
    unsigned n=0;
    for(unsigned i=0;i<s->cells;i++)n+=!reserved[i];
    return n;
}
// Only used when the six straight directions cannot fit. A depth-five
// search with a shared 256-node budget finds small bent corridors without
// walking the whole board repeatedly. Mark only unused cells, restoring
// every tentative mark on failure. No further RNG calls are required.
static bool bonusBent(const VsGame *s,uint8_t reserved[VS_CELLS],
                      unsigned cell,unsigned depth,unsigned n,unsigned dir,
                      uint8_t route[VS_BONUS_MAX],unsigned *budget){
    if(!*budget||reserved[cell])return false;
    --*budget;
    route[depth]=(uint8_t)cell;reserved[cell]=1;
    if(depth+1==n)return true;
    int col=(int)(cell/s->rows),row=(int)(cell%s->rows);
    int shift=(col&1)?1:-1;
    const int dc[6]={0,1,1,0,-1,-1};
    const int dr[6]={1,0,shift,-1,0,shift};
    unsigned heading=dir;
    for(unsigned i=0;i<6&&*budget;i++){
        int c=col+dc[heading],r=row+dr[heading];
        if(c>=0&&r>=0&&c<(int)s->cols&&r<(int)s->rows){
            unsigned next=(unsigned)c*s->rows+(unsigned)r;
            if(!reserved[next]&&bonusBent(s,reserved,next,depth+1,n,heading,route,budget))return true;
        }
        if(++heading==6)heading=0;
    }
    reserved[cell]=0;
    return false;
}
bool vsBonusRoute(VsGame *s,uint8_t reserved[VS_CELLS],unsigned n,uint8_t route[VS_BONUS_MAX]){
    if(!s||!reserved||!route||n<2||n>VS_BONUS_MAX||s->size>=VS_SIZE_COUNT||
       s->cols!=columns[s->size]||s->rows!=rows[s->size]||s->cells!=vsCapacity(s->size))return false;
    if(vsBonusFree(s,reserved)<n)return false;
    unsigned start=(vsRandom(s)>>8)%s->cells,dir=(vsRandom(s)>>8)&3u;
    static const int dc[]={0,1,0,-1},dr[]={1,0,-1,0};
    // Keep the original four directions first, so successful old placements
    // retain the same order. Bounds and reservation checks precede writes.
    for(unsigned pass=0;pass<2;pass++){
        unsigned cell=start;
        for(unsigned k=0;k<s->cells;k++){
            if(!reserved[cell]){
                int startCol=(int)(cell/s->rows),startRow=(int)(cell%s->rows);
                unsigned directions=pass?2u:4u;
                for(unsigned d=0;d<directions;d++){
                    unsigned heading=(dir+d)&3u;
                    int stepCol=pass?((dir+d)&1u?1:-1):dc[heading];
                    int stepRow=pass?0:dr[heading];
                    int col=startCol,row=startRow;
                    int next=(int)cell;
                    unsigned i=0;
                    for(;i<n;i++){
                        if(col<0||row<0||col>=(int)s->cols||row>=(int)s->rows||
                           reserved[next])break;
                        route[i]=(uint8_t)next;
                        // The slanted edge changes row according to column
                        // parity on the existing offset hex geometry.
                        int dy=pass?((col&1)?1:-1):stepRow;
                        col+=stepCol;row+=dy;
                        next+=stepCol*(int)s->rows+dy;
                    }
                    if(i==n){
                        for(i=0;i<n;i++)reserved[route[i]]=1;
                        return true;
                    }
                }
            }
            if(++cell==s->cells)cell=0;
        }
    }
    // Every successful old placement remains identical. Only boards
    // with no usable straight route reach this bounded fallback.
    unsigned budget=256,cell=start;
    for(unsigned k=0;k<s->cells&&budget;k++){
        if(!reserved[cell]&&bonusBent(s,reserved,cell,0,n,dir,route,&budget))return true;
        if(++cell==s->cells)cell=0;
    }
    return false;
}
bool vsSideSeen(const VsGame *s,const void *word,unsigned bytes){
    if(!s||!word||!bytes||bytes>VS_WORD_MAX||s->sideCount>VS_SIDE_LIMIT)return true;
    for(unsigned i=0;i<s->sideCount;i++)
        if(s->sideLengths[i]==bytes&&!memcmp(s->sideWords[i],word,bytes))return true;
    return false;
}
void vsToggleLog(VsGame *s){
    if(!s)return;
    s->logOpen=!s->logOpen;s->dragActive=false;s->epoch++;
}
unsigned vsReadSide(const VsGame *s,unsigned index,void *out,unsigned capacity){
    if(!s||!out||index>=s->sideCount||index>=VS_SIDE_LIMIT)return 0;
    unsigned n=s->sideLengths[index];
    if(!n||n>VS_WORD_MAX||n>capacity)return 0;
    memcpy(out,s->sideWords[index],n);
    return n;
}
bool vsPlantBonus(VsGame *s,uint8_t reserved[VS_CELLS],const char *word){
    if(!s||!word||!strcmp(word,s->target))return false;
    uint8_t keys[VS_CELLS],route[VS_BONUS_MAX];
    unsigned n=tokenize(s,word,keys);
    if(n<3||n>VS_BONUS_MAX||vsSideSeen(s,word,(unsigned)strlen(word))||
       !vsBonusRoute(s,reserved,n,route))return false;
    for(unsigned i=0;i<n;i++)s->tile[route[i]]=keys[i];
    return true;
}
// Shared single-layout hit cache, rebuilt only when board size changes.
// Zero denotes a gutter; 1-based column/row indices avoid signed sentinels.
// A stylus sweep can sample hundreds of pixels without runtime division.
enum { HIT_WIDTH=204,HIT_HEIGHT=192 };
static uint8_t hitColumns[HIT_WIDTH],hitRows[HIT_HEIGHT];
static unsigned hitSize=VS_SIZE_COUNT;
static void hitBuild(unsigned size){
    VsLayout l=layouts[size];
    memset(hitColumns,0,sizeof hitColumns);memset(hitRows,0,sizeof hitRows);
    for(unsigned c=0;c<columns[size];c++){
        unsigned start=l.x+c*l.dx;
        for(unsigned x=start;x<start+l.w&&x<HIT_WIDTH;x++)hitColumns[x]=(uint8_t)(c+1);
    }
    for(unsigned r=0;r<rows[size];r++){
        unsigned start=l.y+r*l.dy;
        for(unsigned y=start;y<start+l.h&&y<HIT_HEIGHT;y++)hitRows[y]=(uint8_t)(r+1);
    }
    hitSize=size;
}
static bool hitPrepare(const VsGame *s){
    if(!s||s->size>=VS_SIZE_COUNT||s->cols!=columns[s->size]||s->rows!=rows[s->size])return false;
    if(hitSize!=s->size)hitBuild(s->size);
    return true;
}
static inline int hitCached(int x,int y,unsigned stride,unsigned odd){
    if((unsigned)x>=HIT_WIDTH||(unsigned)y>=HIT_HEIGHT)return -1;
    unsigned c=hitColumns[x];if(!c)return -1;
    c--;
    int dy=y-(int)((c&1)*odd);
    if(dy<0)return -1;
    unsigned r=hitRows[dy];if(!r)return -1;
    return (int)(c*stride+r-1);
}
int vsHit(const VsGame *s,int x,int y){
    if((unsigned)x>=HIT_WIDTH||(unsigned)y>=HIT_HEIGHT||!hitPrepare(s))return -1;
    return hitCached(x,y,s->rows,layouts[s->size].odd);
}
int vsBoardOffset(bool left){return left?52:0;}
int vsPanelX(bool left){return left?4:206;}
int vsHitHand(const VsGame *s,int x,int y,bool left){
    if(x<0||x>=256||y<0||y>=192)return -1;
    return vsHit(s,x-vsBoardOffset(left),y);
}
#ifdef VS_TRACE_QA
unsigned vsTraceProbes;
#define TRACE_PROBE() (++vsTraceProbes)
#else
#define TRACE_PROBE() ((void)0)
#endif
static inline int traceHit(int x,int y,unsigned stride,unsigned odd){
    TRACE_PROBE();
    return hitCached(x,y,stride,odd);
}
// A held stroke uses one prepared layout. Coordinates are translated
// to board space once, rather than revalidating the layout and hand for
// every pixel in the Bresenham line.
void vsTraceMotion(VsGame *s,int x,int y,bool left){
    int ax=s->touchX,ay=s->touchY;
    if((unsigned)ax>=256||(unsigned)ay>=192||
       (unsigned)x>=256||(unsigned)y>=192){s->dragActive=false;return;}
    s->touchX=(int16_t)x;s->touchY=(int16_t)y;
    if((ax==x&&ay==y)||!hitPrepare(s))return;
    int bx=vsBoardOffset(left);ax-=bx;x-=bx;
    unsigned stride=s->rows,odd=layouts[s->size].odd;
    int previous=traceHit(ax,ay,stride,odd);
    // Tile hit boxes are rectangles. A line whose two endpoints lie
    // within the same box cannot cross any other tile or gutter.
    // No-op stylus jitter is therefore safe to skip completely.
    if(previous>=0&&traceHit(x,y,stride,odd)==previous)return;
    int dx=x>ax?x-ax:ax-x,dy=y>ay?y-ay:ay-y;
    int sx=ax<x?1:-1,sy=ay<y?1:-1,err=dx-dy;
    while(ax!=x||ay!=y){
        int twice=2*err;
        if(twice>-dy){err-=dy;ax+=sx;}
        if(twice<dx){err+=dx;ay+=sy;}
        int cell=traceHit(ax,ay,stride,odd);
        if(cell==previous)continue;
        previous=cell;
        if(cell<0)continue;
        if(s->len){
            unsigned tail=s->chain[s->len-1];
            if(tail==(unsigned)cell)continue;
            if(!vsAdjacent(s,tail,(unsigned)cell)){s->dragActive=false;break;}
        }
        (void)vsAdd(s,(unsigned)cell);
    }
}
#undef TRACE_PROBE
int vsOrder(const VsGame *s,unsigned cell){for(unsigned i=0;i<s->len;i++)if(s->chain[i]==cell)return (int)i;return -1;}
bool vsAdd(VsGame *s,unsigned cell){
    if(s->waiting||cell>=s->cells)return false;
    int old=vsOrder(s,cell);
    if(old>=0){if((unsigned)old+1==s->len)return false;s->len=(unsigned)old+1;}
    else{if(s->len>=s->cells||(s->len&&!vsAdjacent(s,s->chain[s->len-1],cell)))return false;s->chain[s->len++]=(uint8_t)cell;}
    s->hintShown=false;s->rejected=false;s->sideBlocked=VS_SIDE_OK;s->epoch++;return true;
}
bool vsBack(VsGame *s){if(s->waiting||!s->len)return false;s->len--;s->hintShown=false;s->rejected=false;s->sideBlocked=VS_SIDE_OK;s->epoch++;return true;}
void vsClear(VsGame *s){if(!s->waiting&&(s->len||s->rejected||s->hintShown)){s->len=0;s->rejected=s->hintShown=false;s->sideBlocked=VS_SIDE_OK;s->epoch++;}}
unsigned vsSpell(const VsGame *s,char out[VS_SPELL_BUF]){
    unsigned n=0;out[0]=0;
    if(s->len>s->cells||s->cells>VS_CELLS)return 0;
    for(unsigned i=0;i<s->len;i++){
        unsigned cell=s->chain[i];if(cell>=s->cells||s->tile[cell]>=26){out[0]=0;return 0;}
        unsigned ch=s->tile[cell];out[n++]=(char)('a'+ch);if(ch=='q'-'a'&&s->rules.qu)out[n++]='u';
    }
    out[n]=0;return n;
}
unsigned vsTargetPrefix(const VsGame *s){
    if(!s||s->cells>VS_CELLS||s->len>s->cells||!s->targetTiles||
       s->targetTiles>s->cells)return 0;
    if(s->waiting&&s->matched)return s->targetTiles;
    unsigned letters=0,tiles=0;
    while(tiles<s->len&&tiles<s->targetTiles){
        unsigned cell=s->chain[tiles];
        if(cell>=s->cells||s->tile[cell]>=26||letters>=VS_WORD_MAX)break;
        unsigned ch=s->tile[cell];
        if(s->target[letters]!=(char)('a'+ch))break;
        letters++;
        if(ch=='q'-'a'&&s->rules.qu){
            if(letters>=VS_WORD_MAX||s->target[letters]!='u')break;
            letters++;
        }
        tiles++;
    }
    return tiles;
}
int vsSubmit(VsGame *s,VsAccept accept,void *context){
    if(s->waiting)return VS_REJECTED;
    char word[VS_SPELL_BUF];unsigned n=vsSpell(s,word);
    if(s->len<3||n<3||n>VS_WORD_MAX||!accept)goto reject;
    bool used[VS_CELLS]={false};unsigned base=0;
    for(unsigned i=0;i<s->len;i++){
        unsigned cell=s->chain[i];if(cell>=s->cells||used[cell]||(i&&!vsAdjacent(s,s->chain[i-1],cell)))goto reject;
        used[cell]=true;base+=s->rules.value[s->tile[cell]];
    }
    if(!accept(word,n,context))goto reject;
    unsigned mult=n<=4?1:n<=6?2:n<=8?3:4;
    bool matched=!strcmp(word,s->target);
    if(!matched&&!vsClaimSide(s,word,n))goto reject;
    memcpy(s->last,word,n+1);
    vsFinishScore(s,base*mult*10,n,matched);
    return matched?VS_TARGET:VS_SCORED;
reject:
    if(!s->rejected){s->rejected=true;s->epoch++;}
    return VS_REJECTED;
}
// A hint aligns the selection to the known valid route. The player must
// still select the revealed tile. Repeat requests for a visible hint are free.
bool vsHint(VsGame *s){
    return vsHintPrefix(s,vsTargetPrefix(s));
}
bool vsHintPrefix(VsGame *s,unsigned spelledPrefix){
    if(!s||s->waiting||!s->targetTiles||s->targetTiles>s->cells||
       s->cells>VS_CELLS||s->len>s->cells)return false;
    unsigned prefix=0;
    while(prefix<s->len&&prefix<s->targetTiles&&s->chain[prefix]==s->solution[prefix])prefix++;
    // If the entire target is already spelled, never spend a paid hint.
    // A trailing accidental tile is removable without changing the valid
    // path or streak, including a spelling-valid alternate route.
    if(prefix==s->targetTiles||spelledPrefix==s->targetTiles){
        if(s->len<=s->targetTiles)return false;
        s->len=s->targetTiles;
        s->hintShown=s->rejected=s->dragActive=false;
        s->sideBlocked=VS_SIDE_OK;s->epoch++;
        return true;
    }
    unsigned candidate=spelledPrefix;
    if(candidate>=s->targetTiles)candidate=s->targetTiles-1;
    if(candidate>s->len)candidate=s->len;
    unsigned keep=prefix;
    if(candidate>prefix){
        // Validate the longest usable suffix once, backwards. Every
        // later suffix is therefore valid, and its cell positions allow
        // constant-time overlap checks while extending the selected path.
        uint8_t suffixPos[VS_CELLS]={0},used[VS_CELLS]={0};
        unsigned suffixStart=s->targetTiles;
        while(suffixStart){
            unsigned i=suffixStart-1,p=s->solution[i];
            if(p>=s->cells||suffixPos[p]||
               (i+1<s->targetTiles&&!vsAdjacent(s,p,s->solution[i+1])))break;
            suffixPos[p]=(uint8_t)(i+1);
            suffixStart=i;
        }
        // If the furthest suffix position touched by a prefix is <= its
        // length, no prefix tile appears in the remaining suffix.
        unsigned furthest=0;
        for(unsigned i=0;i<candidate;i++){
            unsigned p=s->chain[i],k=i+1;
            if(p>=s->cells||used[p]||(i&&!vsAdjacent(s,s->chain[i-1],p)))break;
            used[p]=1;
            if(suffixPos[p]>furthest)furthest=suffixPos[p];
            if(k>keep&&k>=suffixStart&&furthest<=k&&
               vsAdjacent(s,p,s->solution[k]))keep=k;
        }
    }
    unsigned cell=s->solution[keep];
    if(cell>=s->cells||(keep&&!vsAdjacent(s,s->chain[keep-1],cell)))return false;
    if(s->hintShown&&s->hintCell==cell&&keep==s->len)return true;
    if(s->hintUses>=VS_HINT_MAX)return false;
    if(keep>prefix)memcpy(s->solution,s->chain,keep);
    s->len=keep;s->hintCell=(uint8_t)cell;s->hintShown=true;s->hintUses++;
    s->rejected=false;s->sideBlocked=VS_SIDE_OK;s->dragActive=false;s->epoch++;return true;
}
unsigned vsTargetBonus(const VsGame *s,unsigned letters){
    unsigned hints=s->hintUses>VS_HINT_MAX?VS_HINT_MAX:s->hintUses;
    return (500+20*letters)*(4-hints)/4;
}
bool vsClaimSide(VsGame *s,const void *word,unsigned bytes){
    if(!s||!word||!bytes||bytes>VS_WORD_MAX||s->sideCount>VS_SIDE_LIMIT)return false;
    unsigned reason=VS_SIDE_OK;
    for(unsigned i=0;i<s->sideCount;i++)if(s->sideLengths[i]==bytes&&!memcmp(s->sideWords[i],word,bytes)){
        reason=VS_SIDE_REPEAT;break;
    }
    if(!reason&&s->sideCount==VS_SIDE_LIMIT)reason=VS_SIDE_FULL;
    if(reason){
        if(s->sideBlocked!=reason){s->sideBlocked=(uint8_t)reason;s->epoch++;}
        return false;
    }
    unsigned i=s->sideCount++;
    s->sideLengths[i]=(uint8_t)bytes;memcpy(s->sideWords[i],word,bytes);
    return true;
}
void vsFinishScore(VsGame *s,unsigned base,unsigned letters,bool matched){
    unsigned bonus=0;
    if(matched){
        if(s->hintUses)s->streak=0;
        else if(s->streak<VS_STREAK_MAX)s->streak++;
        bonus=vsTargetBonus(s,letters);
        // A complete shelf sweep rewards exploration before the target clear.
        if(s->sideCount==VS_SIDE_LIMIT)bonus+=VS_SWEEP_BONUS;
        if(s->streak>1)bonus+=100u*(s->streak-1);
        if(s->goals<9999)s->goals++;
    }
    s->matched=matched;s->points=base+bonus;
    s->score=s->score>999999999u-s->points?999999999u:s->score+s->points;
    s->len=0;s->waiting=true;s->rejected=s->hintShown=false;s->sideBlocked=VS_SIDE_OK;
    s->epoch++;
}
bool vsResumeSide(VsGame *s){
    if(!s||!s->waiting||s->matched)return false;
    s->waiting=false;s->len=0;
    s->dragActive=s->cursorActive=false;
    s->rejected=s->hintShown=false;s->sideBlocked=VS_SIDE_OK;
    s->epoch++;return true;
}
unsigned vsGoalLimit(const VsGame *s,bool native){
    unsigned size=s->size<VS_SIZE_COUNT?s->size:VS_SMALL;
    unsigned level=s->goals>12?12:s->goals;
    static const unsigned latinStart[]={8,20,40},latinStep[]={3,4,4},latinMax[]={25,56,64};
    static const unsigned nativeStart[]={4,6,12},nativeStep[]={1,2,2},nativeMax[]={8,14,20};
    unsigned cap=native?nativeMax[size]:latinMax[size];
    unsigned n=native?nativeStart[size]+level*nativeStep[size]:latinStart[size]+level*latinStep[size];
    return n<cap?n:cap;
}
unsigned vsRoundLimit(const VsGame *s,bool native){
    unsigned cap=vsGoalLimit(s,native);
    if(s->goals%4u!=3u)return cap;
    if(!native&&cap>20)cap=20;
    if(cap>6||native)cap=(cap+1)/2;
    return cap<3?3:cap;
}
static bool markerPath(const char *cfg,char out[128],bool temp){
    if(!cfg||!*cfg)return false;
    const char *suffix=temp?".wide.tmp":".wide";size_t n=strlen(cfg),m=strlen(suffix);
    if(n>=128||m>=128-n)return false;
    memcpy(out,cfg,n);memcpy(out+n,suffix,m+1);return true;
}
static bool markerValid(const char *path){
    FILE *f=fopen(path,"rb");if(!f)return false;
    char b[5];bool ok=fread(b,1,sizeof b,f)==sizeof b&&!memcmp(b,"WPVB1",5)&&fgetc(f)==EOF&&!ferror(f);
    if(fclose(f)!=0)ok=false;
    return ok;
}
bool vsUnlockRead(const char *cfg){char path[128];return markerPath(cfg,path,false)&&markerValid(path);}
bool vsUnlockWrite(const char *cfg){
    char path[128],temp[128];
    if(!markerPath(cfg,path,false)||!markerPath(cfg,temp,true))return false;
    if(markerValid(path))return true;
    FILE *f=fopen(temp,"wb");if(!f)return false;
    bool ok=fwrite("WPVB1",1,5,f)==5;if(fclose(f)!=0)ok=false;
    if(ok&&markerValid(temp)){
        // A malformed marker cannot revoke a valid one; a complete temp
        // is checked before replacing a damaged primary.
        if(rename(temp,path)==0)return markerValid(path);
        if(!markerValid(path)&&remove(path)==0&&rename(temp,path)==0)return markerValid(path);
    }
    remove(temp);return false;
}

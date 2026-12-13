#include <nds.h>
#include <stdio.h>
#include <string.h>
#include "cjk_core.h"
#include "cjk_pack.h"
#ifdef WP_NATIVE_GROWTH
#include "cjk_stream.h"
#endif
#include "cjk_text.h"
#include "cjk_integrated.h"
#include "../../../source/script_career.h"
#include "cjk_ui_ids.h"
#ifdef WP_NATIVE_HUNT
#include "../../../source/native_hunt.h"
#include "../../../source/shelf_career.h"
#include "cjk_hunt_raster.h"
#include "../../../source/shelf_hud.h"
#endif
#include <stdlib.h>
unsigned char *cjkPack;
static CjPack nativePack;
// Survives cjkLeave so a rejected launch can be diagnosed at the title.
// [locale, step, pack error, phase, item, supplement count].
uint32_t cjkLaunchStatus[6];
static void launchBegin(int locale){
    memset(cjkLaunchStatus,0,sizeof cjkLaunchStatus);
    cjkLaunchStatus[0]=(uint32_t)locale;cjkLaunchStatus[1]=1;
}
static void launchPackStatus(void){
    cjkLaunchStatus[1]=2;cjkLaunchStatus[2]=(uint32_t)nativePack.error;
    cjkLaunchStatus[3]=(uint32_t)nativePack.phase;cjkLaunchStatus[4]=nativePack.item;
}
#ifdef WP_NATIVE_GROWTH
static CjStream nativeExtra;
// 0 absent, 1 validating, 2 ready, 3 unavailable; progress is 0..100.
uint32_t cjkExtraStatus[2];
// Supplement IDs can exceed 65535; never change the published game ABI.
static int extraLastWord=-1;
#endif
static CjLexicon lex;
static const CjGlyph *glyphs;
static unsigned glyphCount;
static const uint16_t (*uiLabels)[15];
static const uint8_t (*ascii8)[10];
static bool available[CJ_LOCALE_COUNT],dailyMode;
static const char *recordPath;
static int dailyDate;
int cjkDailyRanked;
static bool recorded;
static int clipLo,clipHi;
unsigned cjkEpoch;
static CjAudioCue audioCue;
CjAudioCue cjkTakeAudio(void){CjAudioCue cue=audioCue;audioCue=(CjAudioCue){0};return cue;}
static void audioPost(unsigned kind,unsigned len,u32 points,bool burn){
    // A scored word or rejection must survive the release frame.
    if(audioCue.kind>=CJ_AUDIO_INVALID&&kind<CJ_AUDIO_INVALID)return;
    audioCue=(CjAudioCue){kind,len,points,burn};
}
static void audioTrace(unsigned before,unsigned after){
    if(after>before)audioPost(CJ_AUDIO_TAP,after,0,false);
    else if(after<before)audioPost(CJ_AUDIO_UNTAP,after,0,false);
}
#ifdef WP_NATIVE_HUNT
NhGame cjkHunt;
static bool huntActive,huntLeft;
_Static_assert((int)VS_RASTER_CELLS==(int)VS_CELLS,"hunt raster capacity");
#endif
static const char *const packPaths[CJ_LOCALE_COUNT]={"nitro:/cjk/0.bin","nitro:/cjk/1.bin","nitro:/cjk/2.bin",
#ifdef WP_20_MAIN
    "nitro:/cjk/3.bin","nitro:/cjk/4.bin","nitro:/cjk/5.bin","nitro:/cjk/6.bin",
#ifdef WP_21_MAIN
    "nitro:/cjk/7.bin",
#endif
#endif
};
const char *cjkLocaleName(int locale){
    static const char *const names[CJ_LOCALE_COUNT]={"ZH-HANS","ZH-HANT","JAPANESE",
#ifdef WP_20_MAIN
        "KOREAN","HINDI","INDONESIAN","TURKISH",
#ifdef WP_21_MAIN
        "GREEK",
#endif
#endif
    };
    return locale>=0&&locale<CJ_LOCALE_COUNT?names[locale]:"LANGUAGE";
}
void cjkProbe(void){
    for(int i=0;i<CJ_LOCALE_COUNT;i++)available[i]=cjPackHeaderProbe(packPaths[i],UI_COUNT);
}
bool cjkAvailable(int locale){return locale>=0&&locale<CJ_LOCALE_COUNT&&available[locale];}

static u16 *surface;
CjGame cjkGame;
static int lang=-1, armed=-1;
static bool peek, dirty=true, noHint=false,recoveryBlocked=false,drag,suppress,peelBlocked;
static int lastTouchX,lastTouchY;
#ifndef WP_20_MAIN
static const uint16_t titles[3][5]={{0x7b80,0x4f53,0x4e2d,0x6587,0},{0x7e41,0x9ad4,0x4e2d,0x6587,0},{0x65e5,0x672c,0x8a9e,0,0}};
#endif
#define RGB(r,cjkGame,b) ((u16)(0x8000|(r)|((cjkGame)<<5)|((b)<<10)))
#define BG RGB(2,3,5)
#define PANEL RGB(5,7,10)
#define WHITE RGB(31,31,31)
#define GOLD RGB(31,26,12)
#define TEAL RGB(8,29,25)
#define RED RGB(31,10,8)
static void rect(int x,int y,int w,int h,u16 color){
    int a=y<clipLo?clipLo:y,b=y+h>clipHi?clipHi:y+h;
    int l=x<0?0:x,r=x+w>256?256:x+w;
    if(a>=b||l>=r)return;
    for(int j=a;j<b;j++){
        u16 *dst=surface+j*256+l;
        for(int i=l;i<r;i++)*dst++=color;
    }
}
static void box(int x,int y,int w,int h,u16 fill,u16 edge){
    rect(x,y,w,h,edge);rect(x+1,y+1,w-2,h-2,fill);
}
static void glyph(int locale,int x,int y,uint16_t cp,u16 color){
    (void)locale;const CjGlyph *a=glyphs;unsigned n=glyphCount;
    if(y+16<=clipLo||y>=clipHi)return;
    unsigned lo=0,hi=n;
    while(lo<hi){unsigned m=(lo+hi)/2;if(a[m].code<cp)lo=m+1;else hi=m;}
    if(lo==n||a[lo].code!=cp){box(x,y,16,16,BG,RED);return;}
    // Clip once per row, not once per painted pixel.
    int left=x<0?-x:0,right=x+16>256?256-x:16;
    if(left>=right)return;
    for(int r=0;r<16;r++){
        int yy=y+r;if(yy<clipLo||yy>=clipHi)continue;
        unsigned mask=a[lo].rows[r];if(!mask)continue;
        u16 *dst=surface+yy*256+x+left;
        for(int col=left;col<right;col++,dst++)if(mask&(1u<<(15-col)))*dst=color;
    }
}
static void ascii(int x,int y,const char *s,u16 color){
    if(y+10<=clipLo||y>=clipHi)return;
    for(;*s&&x<248;s++,x+=8){
        unsigned ch=(unsigned char)*s;
        if(ch<32||ch>126)ch='?';
        int left=x<0?-x:0,right=x+8>256?256-x:8;
        if(left>=right)continue;
        for(int r=0;r<10;r++){
            int yy=y+r;if(yy<clipLo||yy>=clipHi)continue;
            unsigned mask=ascii8[ch-32][r];if(!mask)continue;
            u16 *dst=surface+yy*256+x+left;
            for(int col=left;col<right;col++,dst++)if(mask&(1u<<(7-col)))*dst=color;
        }
    }
}
static void centered(int y,const char *s,u16 color){
    int x=128-(int)strlen(s)*4;if(x<0)x=0;ascii(x,y,s,color);
}
static int nativeWidth(int id){int n=0;while(uiLabels[id][n])n++;return n*16;}
static void nativeText(int x,int y,int id,u16 color){
    for(int i=0;uiLabels[id][i];i++)glyph(lang,x+i*16,y,uiLabels[id][i],color);
}
static void nativeCenter(int y,int id,u16 color){nativeText(128-nativeWidth(id)/2,y,id,color);}
static void nativeTitle(int locale,int x,int y,u16 color){
#ifdef WP_20_MAIN
    (void)locale;(void)x;nativeCenter(y,UI_LOCALE_TITLE,color);
#else
    for(int i=0;i<4&&titles[locale][i];i++)glyph(locale,x+i*17,y,titles[locale][i],color);
#endif
}
static int selectedWord(void){
#ifdef WP_NATIVE_GROWTH
    if(nativeExtra.file)return cjSelectedWith(&cjkGame,cjStreamLookup,&nativeExtra);
#endif
    return cjSelected(&cjkGame);
}
static bool addSelectedTile(int i){
    unsigned before=cjkGame.len;bool changed;
#if defined(WP_NATIVE_GROWTH) && defined(WP_NATIVE_LONG_WORDS)
    if(nativeExtra.file&&nativeExtra.width>CJ_MAX)
        changed=cjAddWithLimit(&cjkGame,i,nativeExtra.width);
    else
#endif
        changed=cjAdd(&cjkGame,i);
    if(changed)audioTrace(before,cjkGame.len);
    return changed;
}
static void submitWord(void){
    unsigned len=cjkGame.len;u32 before=cjkGame.score;bool burn=false,accepted;
    for(unsigned i=0;i<len;i++)if(cjkGame.flame[cjkGame.chain[i]])burn=true;
#ifdef WP_NATIVE_GROWTH
    if(nativeExtra.file){
        int id=cjSubmitWith(&cjkGame,cjStreamLookup,&nativeExtra);
        accepted=id>=0;
        if(accepted)extraLastWord=id>=nativePack.lex.count?id:-1;
    }else
#endif
        accepted=cjSubmit(&cjkGame);
    if(accepted)audioPost(CJ_AUDIO_WORD,len,cjkGame.score-before,burn);
    else if(len)audioPost(CJ_AUDIO_INVALID,len,0,false);
}
static void displayWord(unsigned index,int readingY,int meaningY,unsigned lines){
    const char *reading,*meaning;
    bool ok;
#ifdef WP_NATIVE_GROWTH
    if(index>=nativePack.lex.count)ok=cjStreamText(&nativeExtra,index-nativePack.lex.count,&reading,&meaning);
    else
#endif
    ok=cjPackText(&nativePack,index,&reading,&meaning);
    if(!ok){
        centered(meaningY,"Definition unavailable",RED);return;
    }
    uint16_t codes[CJ_TEXT_COLUMNS+1];
    unsigned n=cjReadingLine(reading,codes),width=0;
    for(unsigned i=0;i<n;i++)width+=codes[i]<128?8:16;
    int x=128-(int)width/2;
    for(unsigned i=0;readingY>=0&&i<n;i++){
        if(codes[i]<128){char c[2]={(char)codes[i],0};ascii(x,readingY+3,c,TEAL);x+=8;}
        else {glyph(lang,x,readingY,codes[i],TEAL);x+=16;}
    }
    char wrapped[CJ_TEXT_LINES][CJ_TEXT_COLUMNS+1];
    n=cjMeaningLines(meaning,wrapped,lines);
    for(unsigned i=0;i<n;i++)centered(meaningY+(int)i*11,wrapped[i],WHITE);
}
enum {
    TOUCH_WIDTH=256, TOUCH_HEIGHT=192,
    BOARD_X=5, BOARD_Y=10, COL_STEP=28, ROW_STEP=25, ODD_OFFSET=12,
    TILE_WIDTH=26, TILE_HEIGHT=23,
    BOARD_RIGHT=BOARD_X+(CJ_COLS-1)*COL_STEP+TILE_WIDTH,
    BOARD_BOTTOM=BOARD_Y+(CJ_ROWS-1)*ROW_STEP+ODD_OFFSET+TILE_HEIGHT
};
static void origin(int i,int *x,int *y){
    int col=i/CJ_ROWS,row=i%CJ_ROWS;
    *x=BOARD_X+COL_STEP*col;*y=BOARD_Y+ROW_STEP*row+(col&1)*ODD_OFFSET;
}
static bool inBoardBounds(int x,int y){
    return x>=BOARD_X&&x<BOARD_RIGHT&&y>=BOARD_Y&&y<BOARD_BOTTOM;
}
static int hit(int x,int y){
    if(!inBoardBounds(x,y))return -1;
    x-=BOARD_X;
    int col=x/COL_STEP;
    y-=BOARD_Y+(col&1)*ODD_OFFSET;
    if(x%COL_STEP>=TILE_WIDTH||y<0||y>=CJ_ROWS*ROW_STEP||y%ROW_STEP>=TILE_HEIGHT)return -1;
    return col*CJ_ROWS+y/ROW_STEP;
}
static bool isHole(int i){return cjkGame.opened[i]&&!cjkGame.back[i];}
static void dragCell(int i){
    if(i<0)return;
    if(isHole(i))drag=false;
    else dirty|=addSelectedTile(i);
}
static void dragTo(int x,int y){
    // Ignore missing touch readings before updating the last screen position.
    if(x<0||x>=TOUCH_WIDTH||y<0||y>=TOUCH_HEIGHT||(x==0&&y==0))return;
    int fromX=lastTouchX,fromY=lastTouchY;
    if(fromX==x&&fromY==y)return;
    lastTouchX=x;lastTouchY=y;
    // Bresenham sampling walks at most 255 steps, including any board
    // crossing on a segment to or from the margin. A hole ends the stroke.
    int dx=abs(x-fromX),dy=abs(y-fromY);
    int sx=fromX<x?1:-1,sy=fromY<y?1:-1;
    int error=dx-dy,steps=dx>dy?dx:dy;
    int previous=hit(fromX,fromY);
    for(int step=0;step<steps&&drag;step++){
        int twice=2*error;
        if(twice>-dy){error-=dy;fromX+=sx;}
        if(twice<dx){error+=dx;fromY+=sy;}
        int cell=hit(fromX,fromY);
        if(cell!=previous)dragCell(cell);
        previous=cell;
    }
}
static int selectionOrder(int i){for(int k=0;k<cjkGame.len;k++)if(cjkGame.chain[k]==i)return k+1;return 0;}
static void button(int y,int id,u16 col){
    box(178,y,74,24,PANEL,col);nativeText(215-nativeWidth(id)/2,y+4,id,col);
}
// RU/UK remain record IDs 0/1. CJK IDs 2/3/4 use different files.
static unsigned recordLanguage(void){return (unsigned)(lang+2);}
static void finishRecord(bool leaving){
    if(lang<0||!cjkGame.lex||!cjkGame.heatLimit||recorded)return;
    if(dailyMode){
        if(cjkDailyRanked!=1||(!leaving&&!cjEnded(&cjkGame)))return;
        recorded=true;cjkDailyRanked=2;
        (void)scriptDailyCareerFinish(recordPath,recordLanguage(),dailyDate,cjkGame.score);
    }else{
        if(!cjEnded(&cjkGame))return;
        recorded=true;
        unsigned peels=0,revealed=0;
        for(int i=0;i<CJ_CELLS;i++)if(cjkGame.opened[i]){peels++;revealed+=cjkGame.back[i]!=0;}
        scriptCareerFinish(recordPath,recordLanguage(),cjkGame.score,cjkGame.shelf,
                           cjkGame.words,peels,revealed,cjComplete(&cjkGame)&&!cjkGame.loss);
    }
}
static void resetInput(void){
    peek=false;armed=-1;drag=false;suppress=true;
    noHint=recoveryBlocked=peelBlocked=false;dirty=true;
}
static bool nextOrRetry(void){
    finishRecord(false);
    if(dailyMode)return false;
    bool ok=cjkGame.loss?cjRetryShelf(&cjkGame):cjNextShelf(&cjkGame);
    if(ok){
#ifdef WP_NATIVE_GROWTH
        extraLastWord=-1;
#endif
        recorded=false;resetInput();cjkEpoch++;
    }
    return ok;
}
static void hint(void){
    peek=false;armed=-1;recoveryBlocked=peelBlocked=false;
    if(cjEnded(&cjkGame)){noHint=false;dirty=true;return;}
    if(noHint){
        noHint=false;
        if(!cjRecover(&cjkGame))recoveryBlocked=true;
    }else if(!cjHint(&cjkGame)){
        cjkGame.len=0;noHint=true;
    }
    dirty=true;
}
#ifdef WP_NATIVE_HUNT
static int huntLookup(const uint16_t *key,unsigned n,void *context){
    (void)context;
    int id=cjLookup(&nativePack.lex,key,(int)n);
#ifdef WP_NATIVE_GROWTH
    if(id<0&&nativeExtra.file){
        int extra=cjStreamFind(&nativeExtra,key,n);
        if(extra>=0)id=(int)nativePack.lex.count+extra;
    }
#endif
    return id;
}
static uint16_t huntDrawTile(uint32_t seed,void *context){
    (void)context;
    if(!nativePack.lex.words||!nativePack.lex.count){cjkLaunchStatus[1]=10;return 0;}
    unsigned id=(seed>>8)%nativePack.lex.count;
    const CjWord *w=&nativePack.lex.words[id];
    if(w->len<2||w->len>CJ_MAX){
        cjkLaunchStatus[1]=11;cjkLaunchStatus[4]=id;cjkLaunchStatus[2]=w->len;return 0;
    }
    uint16_t tile=w->text[(seed>>24)%w->len];
    if(!tile){cjkLaunchStatus[1]=12;cjkLaunchStatus[4]=id;}
    return tile;
}
static bool huntDeal(const uint16_t *key,unsigned n){
    if(!nhDeal(&cjkHunt,key,n,huntDrawTile,NULL))return false;
    uint8_t reserved[VS_CELLS];
    if(!vsBonusMask(&cjkHunt.grid,reserved))return true;
    unsigned ids[4],planted=0,goal=2u+cjkHunt.grid.size;
    unsigned freeCells=vsBonusFree(&cjkHunt.grid,reserved);
    for(unsigned i=0;i<24&&planted<goal&&freeCells>=2;i++){
        unsigned id=(vsRandom(&cjkHunt.grid)>>8)%nativePack.lex.count;
        const CjWord *w=&nativePack.lex.words[id];
        if(w->len<2||w->len>VS_BONUS_MAX||w->len>freeCells)continue;
        bool duplicate=false;
        for(unsigned j=0;j<planted;j++){
            const CjWord *prior=&nativePack.lex.words[ids[j]];
            if(prior->len==w->len&&!memcmp(prior->text,w->text,w->len*sizeof *w->text))duplicate=true;
        }
        if(!duplicate&&nhPlantBonus(&cjkHunt,reserved,w->text,w->len)){
            ids[planted++]=id;freeCells-=w->len;
        }
    }
    return true;
}
static bool huntPick(void){
    uint16_t chosen[NH_MAX],key[NH_MAX];
    unsigned best=0,previous=cjkHunt.grid.targetTiles;
    if(!nativePack.lex.words||!nativePack.lex.count){cjkLaunchStatus[1]=10;return false;}
    unsigned limit=vsRoundLimit(&cjkHunt.grid,true);
    if(limit>3)limit-=(vsRandom(&cjkHunt.grid)>>8)%2;
    for(unsigned i=0;i<32&&best<limit;i++){
        const CjWord *w=&nativePack.lex.words[(vsRandom(&cjkHunt.grid)>>8)%nativePack.lex.count];
        unsigned n=w->len;
        if(n<2||n>CJ_MAX){cjkLaunchStatus[1]=11;cjkLaunchStatus[4]=(unsigned)(w-nativePack.lex.words);cjkLaunchStatus[2]=n;return false;}
        if(n>best&&n<=limit&&(n!=previous||memcmp(w->text,cjkHunt.target,n*sizeof *w->text))){
            memcpy(chosen,w->text,n*sizeof *w->text);best=n;
        }
    }
#ifdef WP_NATIVE_GROWTH
    // A new short-target run should not require random cartridge seeks.
    // For longer goals, use already validated sparse keys first, then a
    // small bounded sample of the full on-disk vocabulary for variety.
    if(nativeExtra.file&&nativeExtra.count&&best<limit&&
       (previous||limit>CJ_MAX||!best)){
        unsigned count=nativeExtra.fenceCount;
        if(count){
            unsigned first=(vsRandom(&cjkHunt.grid)>>8)%count;
            for(unsigned i=0;i<count&&best<limit;i++){
                const uint16_t *sample=nativeExtra.fences[(first+i)%count];
                unsigned n=0;
                while(n<NH_MAX&&sample[n])n++;
                if(n>best&&n<=limit&&
                   (n!=previous||memcmp(sample,cjkHunt.target,n*sizeof *sample))){
                    memcpy(chosen,sample,n*sizeof *sample);best=n;
                }
            }
        }
        for(unsigned i=0;i<8&&best<limit;i++){
            unsigned id=(vsRandom(&cjkHunt.grid)>>8)%nativeExtra.count;
            unsigned n=cjStreamKey(&nativeExtra,id,key);
            if(n>best&&n<=limit&&n<=NH_MAX&&
               (n!=previous||memcmp(key,cjkHunt.target,n*sizeof *key))){
                memcpy(chosen,key,n*sizeof *key);best=n;
            }
        }
        // Rare long lengths can be absent from every random/fence sample.
        // Consult the validated length endpoints only as a fallback, so
        // ordinary variety is unchanged and startup does not gain seeks.
        // Four additional seeks at most, even if a card becomes unreadable.
        if(best<limit){
            unsigned tries=0;bool last=(vsRandom(&cjkHunt.grid)>>31)!=0;
            for(unsigned len=limit;len>best&&len>=2&&tries<4;len--){
                if(len>CJ_STREAM_MAX||!nativeExtra.lengthEnds[len][0])continue;
                for(unsigned k=0;k<2&&tries<4;k++){
                    if(k&&nativeExtra.lengthEnds[len][0]==nativeExtra.lengthEnds[len][1])break;
                    tries++;
                    unsigned n=cjStreamLengthKey(&nativeExtra,len,last!=(k!=0),key);
                    if(n&&(n!=previous||memcmp(key,cjkHunt.target,n*sizeof *key))){
                        memcpy(chosen,key,n*sizeof *key);best=n;break;
                    }
                }
                if(best==len)break;
            }
        }
    }
#else
    (void)key;
#endif
    if(!best){
        const CjWord *w=&nativePack.lex.words[0];
        best=w->len;
        if(best<2||best>CJ_MAX){cjkLaunchStatus[1]=11;cjkLaunchStatus[4]=0;cjkLaunchStatus[2]=best;return false;}
        memcpy(chosen,w->text,best*sizeof *chosen);
    }
    return huntDeal(chosen,best);
}
static void huntGlyph(int x,int y,uint16_t cp,int side,u16 color){
    if(side==16){glyph(lang,x,y,cp,color);return;}
    if(y+side<=clipLo||y>=clipHi)return;
    unsigned lo=0,hi=glyphCount;
    while(lo<hi){unsigned m=lo+(hi-lo)/2;if(glyphs[m].code<cp)lo=m+1;else hi=m;}
    if(lo==glyphCount||glyphs[lo].code!=cp){box(x,y,side,side,BG,RED);return;}
    const uint8_t *map=cjHuntMap((unsigned)side);
    if(!map)return;
    int left=x<0?-x:0,right=x+side>256?256-x:side;
    if(left>=right)return;
    for(int r=0;r<side;r++){
        int yy=y+r;if(yy<clipLo||yy>=clipHi)continue;
        unsigned bits=glyphs[lo].rows[map[r]];
        if(!bits)continue;
        u16 *dst=surface+yy*256+x+left;
        for(int col=left;col<right;col++,dst++)
            if(bits&(1u<<(15-map[col])))*dst=color;
    }
}
static void huntRows(const uint16_t *tiles,unsigned n,int y,u16 color,unsigned prefix){
    // The large board permits 100 selections, but only up to 20 are valid
    // dictionary keys. Show a bounded prefix with a count, not overdraw.
    if(n>NH_MAX)n=NH_MAX;
    for(unsigned offset=0;offset<n;offset+=10){
        unsigned count=n-offset;if(count>10)count=10;
        int x=128-(int)count*9;
        for(unsigned i=0;i<count;i++)glyph(lang,x+(int)i*18,y+(int)(offset/10)*18,tiles[offset+i],offset+i<prefix?TEAL:color);
    }
}
static void huntButton(int panel,int y,const char *label){
    box(panel,y,46,29,PANEL,TEAL);
    ascii(panel+23-(int)strlen(label)*4,y+9,label,WHITE);
}
static void drawHuntLower(VsRaster *cache,bool full);
void cjkHuntTopSignatures(uint32_t sig[4]){
    const VsGame *v=&cjkHunt.grid;
    const VhRecord *r=vhGet((unsigned)(lang+13),v->size);
    uint32_t footer=vsHudMix(variantLargeAvailable,vhCompactProgress());
    footer=vsHudMix(vsHudMix(footer,vhSaveError()),vhPersistent());
    VsHudInfo info={.flavor=VS_HUD_NATIVE,.locale=(unsigned)(lang+13),
        .prefix=nhTargetPrefix(&cjkHunt),.palette=0,
        .target=vsHudBytes(cjkHunt.target,v->targetTiles*sizeof *cjkHunt.target),
        .record=r?vsHudMix(1,r->bestRun):0,.footer=footer,
        .definition=v->waiting&&cjkHunt.lastId>=0?(uint32_t)cjkHunt.lastId+1:0};
    vsHudSignatures(v,&info,sig);
}
static void drawHunt(bool upper){
    const VsGame *v=&cjkHunt.grid;
    char msg[32];
    if(upper){
        box(4,4,248,184,BG,GOLD);
        if(v->logOpen){
            sniprintf(msg,sizeof msg,"SIDE WORDS %u/%u",v->sideCount,VS_SIDE_LIMIT);
            centered(10,msg,GOLD);
            for(unsigned i=0;i<VS_SIDE_LIMIT;i++){
                uint16_t key[NH_MAX];
                unsigned bytes=vsReadSide(v,i,key,sizeof key),n=bytes/sizeof *key;
                int y=30+(int)i*17;
                if(!n||bytes%sizeof *key){centered(y,"-",TEAL);continue;}
                int x=128-(int)n*6;
                for(unsigned j=0;j<n;j++)huntGlyph(x+(int)j*12,y,key[j],10,WHITE);
            }
            centered(175,"B / A / START",TEAL);
            return;
        }
        centered(10,vsName(v->size),GOLD);
        bool sweep=v->sideCount==VS_SIDE_LIMIT;
        if(sweep)sniprintf(msg,sizeof msg,"SIDE %u/%u +%u STK %u",v->sideCount,VS_SIDE_LIMIT,VS_SWEEP_BONUS,v->streak);
        else sniprintf(msg,sizeof msg,"%uX%u SIDE %u/%u STK %u",v->cols,v->rows,v->sideCount,VS_SIDE_LIMIT,v->streak);
        centered(23,msg,sweep?GOLD:TEAL);
        huntRows(cjkHunt.target,v->targetTiles,37,WHITE,nhTargetPrefix(&cjkHunt));
        sniprintf(msg,sizeof msg,"SCORE %lu / GOALS %u",(unsigned long)v->score,v->goals);centered(75,msg,GOLD);
        if(v->waiting){
            centered(88,v->matched?"TARGET FOUND":"ACCEPTED",TEAL);
            huntRows(cjkHunt.last,cjkHunt.lastLen,100,GOLD,0);
            if(cjkHunt.lastId>=0)displayWord((unsigned)cjkHunt.lastId,-1,138,1);
        }else{
            sniprintf(msg,sizeof msg,"CHAIN %u/%u",v->len,(unsigned)NH_MAX);
            if(v->hintShown){sniprintf(msg,sizeof msg,"HINT: BONUS -%u%%",25u*v->hintUses);centered(88,msg,TEAL);}
            else if(v->sideBlocked)centered(88,v->sideBlocked==VS_SIDE_REPEAT?"ALREADY SCORED":"SIDE LIMIT - FIND TARGET",RED);
            else if(v->rejected)nativeCenter(87,UI_UNKNOWN,RED);else centered(88,msg,TEAL);
            uint16_t keys[VS_CELLS];unsigned n=nhSpell(&cjkHunt,keys);
            huntRows(keys,n,105,v->rejected?RED:WHITE,0);
        }
        const VhRecord *r=vhGet((unsigned)(lang+13),v->size);
        if(r){
            sniprintf(msg,sizeof msg,"BEST %lu",(unsigned long)r->bestRun);centered(151,msg,WHITE);
        }
        if(variantLargeAvailable)centered(163,"GRAND UNLOCKED",GOLD);
        else{sniprintf(msg,sizeof msg,"GRAND: %u/%u",vhCompactProgress(),VS_UNLOCK_GOALS);centered(163,msg,TEAL);}
        centered(175,vhSaveError()?"SAVE FAILED":vhPersistent()?"SAVED":"SESSION ONLY",vhSaveError()?RED:WHITE);
        return;
    }
    drawHuntLower(NULL,true);
}
static void drawHuntLower(VsRaster *cache,bool full){
    const VsGame *v=&cjkHunt.grid;
    char msg[32];
    VsLayout l=vsLayout(v->size);int bx=vsBoardOffset(huntLeft),panel=vsPanelX(huntLeft);
    uint8_t marks[VS_CELLS];vsMarks(v,marks);
    for(unsigned c=0;c<v->cols;c++)for(unsigned r=0;r<v->rows;r++){
        unsigned cell=c*v->rows+r;
        int x=bx+(int)(l.x+c*l.dx),y=(int)(l.y+r*l.dy+(c&1)*l.odd);
        bool selected=marks[cell]!=0;
        bool tail=selected&&marks[cell]==v->len;
        bool cursor=v->cursorActive&&v->cursor==cell&&!v->waiting;
        bool hint=v->hintShown&&v->hintCell==cell&&!v->waiting;
        uint8_t style=(uint8_t)(selected|(tail<<1)|(cursor<<2)|(hint<<3));
        if(!vsRasterCell(cache,cell,cjkHunt.tiles[cell],style,full))continue;
        box(x,y,(int)l.w,(int)l.h,hint?RGB(3,10,22):tail?RGB(12,14,4):selected?RGB(4,15,12):PANEL,hint?RGB(15,24,31):cursor?WHITE:selected?GOLD:TEAL);
        int side=v->size==VS_LARGE?12:16;
        huntGlyph(x+((int)l.w-side)/2,y+((int)l.h-side)/2,cjkHunt.tiles[cell],side,selected?GOLD:WHITE);
    }
    unsigned signature=v->len|((unsigned)v->hintUses<<7)|
        ((unsigned)v->waiting<<9)|((unsigned)v->logOpen<<10);
    if(!vsRasterPanel(cache,signature,full))return;
    rect(panel,0,46,192,BG);
    sniprintf(msg,sizeof msg,"%u",v->len);ascii(panel+23-(int)strlen(msg)*4,16,msg,GOLD);
    ascii(panel+11,31,"LOG",v->logOpen?GOLD:TEAL);
    huntButton(panel,48,"SIZE");
    sniprintf(msg,sizeof msg,"? %u",VS_HINT_MAX-v->hintUses);
    box(panel,78,46,15,PANEL,(!v->waiting&&v->hintUses<VS_HINT_MAX)?TEAL:RGB(8,8,8));
    ascii(panel+23-(int)strlen(msg)*4,80,msg,WHITE);
    huntButton(panel,94,v->waiting?"NEXT":"OK");
    huntButton(panel,131,"CLR");ascii(panel+3,164,"D-PAD",TEAL);
    ascii(panel+3,176,"SEL",WHITE);
}
void cjkDrawHuntBank(u16 *target,VsRaster *cache,bool force){
    if(!cjkPack||!huntActive||!cache)return;
    surface=target;clipLo=0;clipHi=192;
    force|=vsRasterTheme(cache,(unsigned)lang+13,TEAL,GOLD,GOLD);
    bool full=vsRasterBegin(cache,cjkHunt.grid.size,huntLeft,force);
    if(full)rect(0,0,256,192,BG);
    drawHuntLower(cache,full);
}
static bool huntInput(u32 down,u32 held,const touchPosition *t){
    VsGame *v=&cjkHunt.grid;
    int panel=vsPanelX(huntLeft);
    bool tap=(down&KEY_TOUCH)&&t->px>=panel&&t->px<panel+46;
    if((tap&&t->py<44)||((down&KEY_SELECT)&&(held&KEY_DOWN))||
       (v->logOpen&&(down&(KEY_B|KEY_START|KEY_A)))){
        vsToggleLog(v);cjkEpoch++;return true;
    }
    if(v->logOpen)return true;
    if(down&KEY_START){if(vhPersistent())(void)vhFlush();return false;}
    unsigned epoch=v->epoch,beforeLen=v->len;
    bool trace=false;
    if((down&(KEY_L|KEY_R))||(tap&&t->py>=48&&t->py<77)){
        unsigned count=variantLargeAvailable?VS_SIZE_COUNT:VS_LARGE;
        unsigned size=(v->size+((down&KEY_L)?count-1:1))%count;
        uint32_t seed=vsRandom(v);
        if(nhBegin(&cjkHunt,size,seed))(void)huntPick();
    }else if(tap&&t->py>=78&&t->py<93){
        (void)nhHint(&cjkHunt);
    }else if(down&KEY_X){
        vsInputCancel(v);
        if(!v->waiting)(void)huntDeal(cjkHunt.target,v->targetTiles);
    }else{
        if(down&KEY_B){vsInputCancel(v);trace=vsBack(v);}
        else if((down&KEY_Y)||(tap&&t->py>=131&&t->py<160)){vsInputCancel(v);vsClear(v);}
        else if((down&KEY_A)||(tap&&t->py>=94&&t->py<123)){
            vsInputCancel(v);
            if(v->waiting){
                if(v->matched)(void)huntPick();
                else (void)vsResumeSide(v);
            }else{
                int result=nhSubmit(&cjkHunt,huntLookup,NULL);
                if(result!=VS_REJECTED){
                    audioPost(CJ_AUDIO_WORD,cjkHunt.lastLen,v->points,false);
                    (void)vhNote((unsigned)(lang+13),v->size,cjkHunt.lastLen,v->score,result==VS_TARGET);
                    if(vhPersistent())(void)vhFlush();
                    if(vhCompactProgress()>=VS_UNLOCK_GOALS){
                        variantLargeAvailable=true;
                        if(!variantLargeSaved&&recordPath)variantLargeSaved=vsUnlockWrite(recordPath);
                    }
                }else audioPost(CJ_AUDIO_INVALID,v->len,0,false);
            }
        }else if(down&KEY_UP)(void)vsCursorMove(v,0,-1);
        else if(down&KEY_DOWN)(void)vsCursorMove(v,0,1);
        else if(down&KEY_LEFT)(void)vsCursorMove(v,-1,0);
        else if(down&KEY_RIGHT)(void)vsCursorMove(v,1,0);
        else if(down&KEY_SELECT){if(v->cursorActive)trace=vsCursorSelect(v);else (void)nhHint(&cjkHunt);}
        else trace=vsTouch(v,(down&KEY_TOUCH)!=0,(held&KEY_TOUCH)!=0,t->px,t->py,huntLeft);
    }
    if(trace)audioTrace(beforeLen,v->len);
    if(v->epoch!=epoch)cjkEpoch++;
    return true;
}
#endif
void cjkDraw(u16 *target,bool upper,int y0,int y1){
    if(!cjkPack)return;
    surface=target;clipLo=y0;clipHi=y1;
    rect(0,0,256,192,BG);
#ifdef WP_NATIVE_HUNT
    if(huntActive){drawHunt(upper);return;}
#endif
    const int lesson=cjTrainingStep(&cjkGame);
    if(upper){
    box(4,4,248,184,BG,GOLD);
    centered(10,dailyMode?(cjkDailyRanked?"DAILY SCORED":"DAILY PRACTICE"):cjkGame.heatLimit?"WORDPASS - CLASSIC":"WORDPASS - TRAINING",GOLD);
    nativeTitle(lang,96,27,TEAL);
    int found=0;for(int i=0;i<cjkGame.passLen;i++)found+=(cjkGame.foundMask>>i)&1u;
    int x=128-12*cjkGame.passLen;
    for(int i=0;i<cjkGame.passLen;i++){
        box(x+24*i,51,22,24,PANEL,GOLD);
        if((cjkGame.foundMask>>i)&1u)glyph(lang,x+24*i+3,55,cjkGame.pass[i],WHITE);
        else ascii(x+24*i+7,58,"?",GOLD);
    }
    char msg[48];
    nativeText(12,27,UI_SHELF,GOLD);
    sniprintf(msg,sizeof msg,"%u",(unsigned)cjkGame.shelf);ascii(48,30,msg,WHITE);
    if(cjkGame.heatLimit){
        nativeText(172,23,UI_HEAT,TEAL);
        sniprintf(msg,sizeof msg,"%u/%u",(unsigned)cjkGame.heat,(unsigned)cjkGame.heatLimit);
        ascii(208,26,msg,GOLD);
        box(174,42,70,4,PANEL,GOLD);
        int amount=68*cjkGame.heat/cjkGame.heatLimit;
        rect(175,43,amount>68?68:amount,2,cjkGame.heat+3>=cjkGame.heatLimit?RED:GOLD);
    }
    box(54,77,148,3,PANEL,GOLD);rect(55,78,146*found/cjkGame.passLen,1,TEAL);
    nativeText(12,82,UI_PASS,TEAL);sniprintf(msg,sizeof msg,"%d/%d",found,cjkGame.passLen);ascii(49,85,msg,WHITE);
    nativeText(115,82,UI_MOVES,TEAL);sniprintf(msg,sizeof msg,"%lu",(unsigned long)cjkGame.turns);ascii(153,85,msg,WHITE);
    if(cjkGame.loss){
        nativeCenter(108,UI_FIRE_LOST,RED);nativeCenter(131,dailyMode?UI_MENU:UI_RETRY,WHITE);
    }else if(cjComplete(&cjkGame)){
        nativeCenter(108,UI_DONE,GOLD);nativeCenter(131,dailyMode?UI_MENU:UI_NEXT_BOARD,WHITE);
    }else if(peelBlocked){
        nativeCenter(108,UI_FIRE_WARN,RED);
    }else if(cjkGame.len){
        int idx=selectedWord();
        bool longChain=cjkGame.len>CJ_MAX;
        if(!longChain){
            for(int i=0;i<cjkGame.len;i++)glyph(lang,128-cjkGame.len*9+i*18,98,cjkGame.tile[cjkGame.chain[i]],idx>=0?GOLD:WHITE);
        }else{
            // Keep all 20 native tiles visible; full reading is shown after submit.
            for(int start=0;start<cjkGame.len;start+=10){
                int count=cjkGame.len-start;if(count>10)count=10;
                for(int j=0;j<count;j++)glyph(lang,128-count*9+j*18,96+18*(start/10),
                    cjkGame.tile[cjkGame.chain[start+j]],idx>=0?GOLD:WHITE);
            }
        }
        if(idx>=0){
            displayWord((unsigned)idx,longChain?-1:117,136,1);
            if(cjkGame.heatLimit&&!longChain){
                int delta=cjHeatCost(&cjkGame,cjWordHeat(cjkGame.len));
                for(int i=0;i<cjkGame.len;i++)if(cjkGame.flame[cjkGame.chain[i]])delta-=2;
                sniprintf(msg,sizeof msg,"%s%d",delta>=0?"+":"",delta);
                ascii(194,102,msg,delta>0?GOLD:TEAL);
            }
        }
        else nativeCenter(longChain?136:120,cjkGame.len<2?UI_LINK_TWO:UI_UNKNOWN,RED);
    }else if(noHint||recoveryBlocked){
        nativeCenter(105,recoveryBlocked?UI_RECOVERY_BLOCKED:UI_NO_HINT,RED);
        if(noHint){
            nativeCenter(128,UI_RECOVERY_COST,GOLD);
            if(cjkGame.heatLimit){sniprintf(msg,sizeof msg,"+%d",cjHeatCost(&cjkGame,2));ascii(218,143,msg,GOLD);}
        }
#ifdef WP_NATIVE_GROWTH
    }else if(extraLastWord>=0){
        displayWord((unsigned)extraLastWord,100,119,3);
#endif
    }else if(cjkGame.lastWord!=UINT16_MAX){
        displayWord(cjkGame.lastWord,100,119,3);
    }else nativeCenter(105,UI_MAKE_WORD,WHITE);
    int remaining=0,covered=0;
    bool evidence=!cjEnded(&cjkGame)&&cjEvidence(&cjkGame,cjkGame.focus,&remaining,&covered);
    if(evidence){
        nativeText(16,151,UI_CLUE,GOLD);sniprintf(msg,sizeof msg,"%d/%d",remaining,covered);ascii(168,154,msg,TEAL);
    }
    int lessonPrompt=lesson==1?UI_TRAIN_WORD:lesson==2?UI_TRAIN_OPEN:lesson==3?UI_TRAIN_CLUE:UI_TRAIN_PASS;
    nativeCenter(171,peek?UI_OPEN_PROMPT:lesson?lessonPrompt:UI_WORD_PROMPT,lesson?GOLD:WHITE);
    return;
    }
    int remaining=0,covered=0;
    bool evidence=!cjEnded(&cjkGame)&&cjEvidence(&cjkGame,cjkGame.focus,&remaining,&covered);
    char msg[48];
    for(int i=0;i<CJ_CELLS;i++){
        int a,b;origin(i,&a,&b);
        bool hole=isHole(i);
        int order=selectionOrder(i);
        u16 border=order?WHITE:cjkGame.focus==i?TEAL:GOLD;
        if(evidence&&!order&&!cjkGame.opened[i]&&cjAdjacent(cjkGame.focus,i))
            border=remaining==0?TEAL:remaining==covered?WHITE:RGB(11,19,29);
        if(cjkGame.flame[i]||(peek&&cjPeelBlocked(&cjkGame,i)))border=RED;
        box(a,b,TILE_WIDTH,TILE_HEIGHT,hole?BG:cjkGame.flame[i]?RGB(13,4,3):PANEL,border);
        if(!hole)glyph(lang,a+5,b+3,cjkGame.tile[i],cjkGame.opened[i]?TEAL:WHITE);
        if(cjkGame.flame[i]){rect(a+3,b+19,20,2,RED);rect(a+8,b+17,10,2,GOLD);}
        int clue=cjClue(&cjkGame,i);
        if(clue>=0){char digit[2]={(char)('0'+clue),0};rect(a,b,9,10,BG);ascii(a,b,digit,GOLD);}
        // Number the selected path so a hint can be followed in order.
        if(order&&order<10){char digit[2]={(char)('0'+order),0};rect(a+18,b+13,8,10,BG);ascii(a+18,b+13,digit,WHITE);}
        else if(order){char digits[3]={(char)('0'+order/10),(char)('0'+order%10),0};rect(a+10,b+13,16,10,BG);ascii(a+10,b+13,digits,WHITE);}
    }
    sniprintf(msg,sizeof msg,"%lu",(unsigned long)cjkGame.score);nativeText(182,4,UI_SCORE,TEAL);ascii(182,23,msg,GOLD);
    button(37,UI_ACCEPT,selectedWord()>=0?GOLD:WHITE);
    button(65,UI_CLEAR,WHITE);button(93,noHint?UI_RECOVER:UI_HINT,noHint||(lesson==1&&!cjkGame.len)?GOLD:TEAL);
    button(121,peek?UI_CANCEL:UI_OPEN,peek||lesson==2?GOLD:WHITE);
    button(149,dailyMode?UI_MENU:cjkGame.loss?UI_RETRY:cjComplete(&cjkGame)?UI_NEXT:UI_MENU,WHITE);
    if(lesson){
        ascii(5,178,"TRAINING",TEAL);
        sniprintf(msg,sizeof msg,"%d/4",lesson);ascii(216,178,msg,GOLD);
        box(78,178,130,8,PANEL,TEAL);rect(79,179,32*lesson,6,GOLD);
    }
#ifdef WP_NATIVE_GROWTH
    else if(cjkExtraStatus[0]==1)ascii(5,178,"EXTRA WORDS LOADING",TEAL);
    else if(cjkExtraStatus[0]==3)ascii(5,178,"EXTRA WORDS UNAVAILABLE",RED);
#endif
    else ascii(5,178,"B:MENU R:HINT L:OPEN SEL:CLUE",TEAL);
}

void cjkLeave(void){
    audioCue=(CjAudioCue){0};

#ifdef WP_NATIVE_HUNT
    huntActive=false;
#endif
    finishRecord(true);
    recordPath=NULL;dailyDate=0;dailyMode=false;cjkDailyRanked=0;recorded=false;
#ifdef WP_NATIVE_GROWTH
    cjStreamClose(&nativeExtra);extraLastWord=-1;
    memset(cjkExtraStatus,0,sizeof cjkExtraStatus);
#endif
    cjPackClose(&nativePack);cjkPack=NULL;glyphs=NULL;glyphCount=0;uiLabels=NULL;ascii8=NULL;
    memset(&cjkGame,0,sizeof cjkGame);memset(&lex,0,sizeof lex);lang=-1;armed=-1;drag=suppress=false;
}
bool cjkEnter(int locale,u32 initialSeed,int date,bool training,int difficulty,const char *cfg){
    cjkLeave();launchBegin(locale);
    if(!cjkAvailable(locale))return false;
    if(!cjPackOpen(&nativePack,packPaths[locale],(unsigned)locale,UI_COUNT)){
        launchPackStatus();
        if(nativePack.error==CJ_PACK_MEMORY)goto unavailableMemory;
        goto bad;
    }
    cjkPack=nativePack.data;glyphs=nativePack.glyphs;glyphCount=nativePack.glyphCount;
    uiLabels=nativePack.labels;ascii8=nativePack.ascii;
    launchPackStatus();cjkLaunchStatus[1]=3;
    lex=nativePack.lex;
    lex.count=(uint16_t)cjDailyVocabularyForLocale((unsigned)locale,lex.count,date);
    bool daily=date!=0;
    int fire=training?CJ_FIRE_OFF:daily?CJ_FIRE_NORMAL:difficulty;
    // Distinguish an invalid runtime lexicon from an invalid mode argument.
    // The pack was validated already; never silently accept corrupted data.
    if(!lex.words||!lex.count){cjkLaunchStatus[1]=5;goto bad;}
    if(fire<CJ_FIRE_OFF||fire>CJ_FIRE_FAST){
        cjkLaunchStatus[1]=6;cjkLaunchStatus[4]=(uint32_t)fire;goto bad;
    }
    if(!cjStartMode(&cjkGame,&lex,initialSeed,fire,1,0)){
        cjkLaunchStatus[1]=7;
        for(unsigned i=0;i<lex.count;i++){
            unsigned n=lex.words[i].len;
            if(n<2||n>CJ_MAX){cjkLaunchStatus[4]=i;cjkLaunchStatus[2]=n;break;}
        }
        goto bad;
    }
#ifdef WP_NATIVE_GROWTH
    // Manual Classic expansion: keep historical deals, Daily and training on
    // the exact published base vocabulary. Missing/invalid extras are optional.
    if(!daily&&!training){
        char path[32];sniprintf(path,sizeof path,"nitro:/cjk/%d.cjx",locale);
        // Publish Classic immediately with its verified base dictionary.
        // Supplemental validation is advanced in small batches during play.
        cjkExtraStatus[0]=cjStreamBegin(&nativeExtra,path,&nativePack,nativePack.sourceStamp,(unsigned)locale)?1:3;
    }
#endif
    cjkLaunchStatus[1]=4;
#ifdef WP_NATIVE_GROWTH
    cjkLaunchStatus[5]=nativeExtra.count;
#endif
    lang=locale;dailyMode=daily;dailyDate=date;recordPath=cfg;recorded=false;
    // A date is consumed only AFTER resources and board generation succeed.
    // A missing or unwritable card leaves the same puzzle in practice mode.
    cjkDailyRanked=daily&&!training&&scriptDailyCareerClaim(cfg,recordLanguage(),date);
    resetInput();cjkEpoch++;return true;
bad:
    // A definitive file failure must disable this chooser row until the
    // next boot probe. A temporary allocation failure may be retried.
    available[locale]=false;
unavailableMemory:
    cjkLeave();return false;
}
#ifdef WP_NATIVE_HUNT
bool cjkHuntEnter(int locale,unsigned size,u32 seed,bool left,const char *cfg){
    cjkLeave();launchBegin(locale);
    if(!cjkAvailable(locale)||size>=VS_SIZE_COUNT||(size==VS_LARGE&&!variantLargeAvailable))return false;
    if(!cjPackOpen(&nativePack,packPaths[locale],(unsigned)locale,UI_COUNT)){
        launchPackStatus();
        if(nativePack.error!=CJ_PACK_MEMORY)available[locale]=false;
        cjkLeave();return false;
    }
    launchPackStatus();
    cjkPack=nativePack.data;glyphs=nativePack.glyphs;glyphCount=nativePack.glyphCount;
    uiLabels=nativePack.labels;ascii8=nativePack.ascii;lang=locale;recordPath=cfg;
#ifdef WP_NATIVE_GROWTH
    char path[32];sniprintf(path,sizeof path,"nitro:/cjk/%d.cjx",locale);
    (void)cjStreamOpen(&nativeExtra,path,&nativePack,nativePack.sourceStamp,(unsigned)locale);
#endif
    huntLeft=left;cjkLaunchStatus[1]=3;
#ifdef WP_NATIVE_GROWTH
    cjkLaunchStatus[5]=nativeExtra.count;
#endif
    if(!nhBegin(&cjkHunt,size,seed)){cjkLaunchStatus[1]=8;cjkLeave();return false;}
    if(!huntPick()){if(cjkLaunchStatus[1]==3)cjkLaunchStatus[1]=9;cjkLeave();return false;}
    cjkLaunchStatus[1]=4;huntActive=true;cjkEpoch++;return true;
}
#endif
bool cjkInput(u32 down,u32 held,u32 up,const touchPosition *t){
    if(!cjkPack)return false;
#ifdef WP_NATIVE_HUNT
    if(huntActive)return huntInput(down,held,t);
#endif
    dirty=false;
    if(down&(KEY_B|KEY_START))return false;
#ifdef WP_NATIVE_GROWTH
    // Input has priority. Do not spend cartridge I/O or ARM9 time on
    // optional validation during a button press, stylus trace, or release.
    // Four bounded 960-byte batches per idle call also reduce the chance
    // of missing a brief tap between consecutive input polls.
    if(nativeExtra.load.file&&!(down|held|up)){
        int result=cjStreamAdvance(&nativeExtra,4);
        cjkExtraStatus[1]=cjStreamProgress(&nativeExtra);
        if(result!=CJ_STREAM_LOADING){
            cjkExtraStatus[0]=result==CJ_STREAM_READY?2:3;
            cjkLaunchStatus[5]=nativeExtra.count;
            cjkEpoch++;
        }
    }
#endif
    if(cjEnded(&cjkGame)){
        if((down&KEY_A)||((down&KEY_TOUCH)&&t->px>=178&&t->px<252&&t->py>=149&&t->py<173))
            return nextOrRetry();
        return true;
    }
    // SELECT cycles public clues without consuming a turn, interrupting a
    // stylus gesture, or changing the selected word or the recovery state.
    if((down&KEY_SELECT)&&!((down|held|up)&KEY_TOUCH)&&!(down&(KEY_A|KEY_Y|KEY_R))){
        int clue=cjNextUsefulClue(&cjkGame,cjkGame.focus);
        if(clue>=0&&clue!=cjkGame.focus){cjkGame.focus=(int8_t)clue;dirty=true;}
    }
    if(down&(KEY_A|KEY_Y|KEY_R)){armed=-1;drag=false;suppress=true;peek=false;peelBlocked=false;
        if(down&KEY_A){noHint=recoveryBlocked=false;submitWord();}
        else if(down&KEY_Y){cjkGame.len=0;noHint=recoveryBlocked=false;}
        else hint();
        dirty=true;
    }
    if((down&KEY_TOUCH)&&!(down&(KEY_A|KEY_B|KEY_START|KEY_Y|KEY_R))){
        suppress=false;drag=false;armed=-1;
        bool hintTap=t->px>=178&&t->px<252&&t->py>=93&&t->py<117;
        if(!hintTap){dirty|=noHint||recoveryBlocked||peelBlocked;noHint=recoveryBlocked=peelBlocked=false;}
        if(t->px>=178&&t->px<252){
            if(t->py>=37&&t->py<61)submitWord();
            else if(t->py>=65&&t->py<89){cjkGame.len=0;peek=false;}
            else if(t->py>=93&&t->py<117)hint();
            else if(t->py>=121&&t->py<145){peek=!peek;cjkGame.len=0;}
            else if(t->py>=149&&t->py<173)return false;
            suppress=true;dirty=true;
        }else{
            int i=hit(t->px,t->py);
            if(i>=0){
                int x,y;origin(i,&x,&y);
                if(peek||(held&KEY_L))armed=i;
                else if(isHole(i)||(cjClue(&cjkGame,i)>=0&&!cjkGame.len&&t->px<x+9&&t->py<y+10)){
                    cjkGame.focus=(int8_t)i;dirty=true;suppress=true;
                }else{
                    drag=true;lastTouchX=t->px;lastTouchY=t->py;
                    dirty|=addSelectedTile(i);
                }
            }
        }
    }
    if((held&KEY_TOUCH)&&!suppress){
        if(armed>=0){
            if(hit(t->px,t->py)!=armed)armed=-1;
        }else if(drag)dragTo(t->px,t->py);
    }
    if(up&KEY_TOUCH){
        if(armed>=0){peelBlocked=cjPeel(&cjkGame,armed)==-2;peek=false;dirty=true;}
        armed=-1;drag=suppress=false;
    }
    if(dirty){finishRecord(false);cjkEpoch++;}
    return true;
}

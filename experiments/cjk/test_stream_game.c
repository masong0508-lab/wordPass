// Exercise the actual DS frontend against isolated synthetic test-only packs.
#include "cjk_integrated.h"
#include "cjk_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern CjGame cjkGame;
extern uint32_t cjkExtraStatus[2];
static u16 screen[256*192], saved[256*192];
static void input(u32 down,int x,int y){
    touchPosition t={.px=(u16)x,.py=(u16)y};
    assert(cjkInput(down,down,0,&t));
    assert(cjkInput(0,0,down&KEY_TOUCH,&t));
}
static void awaitExtras(void){
    touchPosition t={0};unsigned progress=cjkExtraStatus[1];
    for(unsigned i=0;i<12000&&cjkExtraStatus[0]==1;i++){
        assert(cjkInput(0,0,0,&t));
        assert(cjkExtraStatus[1]>=progress);
        progress=cjkExtraStatus[1];
    }
    assert(cjkExtraStatus[0]==2&&cjkExtraStatus[1]==100);
}
static void selectExtra(void){
    // Ordinal 99999 of the sorted four-letter QA fixture. It deliberately
    // exceeds 65535; no real dictionary contains the synthetic test set.
    unsigned v=99999;uint16_t key[4];
    for(int j=3;j>=0;j--){key[j]=(uint16_t)('a'+v%26);v/=26;}
    cjkGame.len=0;
    for(int j=0;j<4;j++){cjkGame.tile[j]=key[j];input(KEY_TOUCH,18,20+25*j);}
    assert(cjkGame.len==4&&cjSelected(&cjkGame)==-1);
}
static void selectBase(void){
    input(KEY_Y,0,0);cjkGame.tile[0]=cjkGame.tile[1]='a';
    input(KEY_TOUCH,18,20);input(KEY_TOUCH,18,45);
    assert(cjSelected(&cjkGame)==0);
}
static void submit(void){input(KEY_TOUCH,215,49);}
static void draw(bool upper){cjkDraw(screen,upper,0,192);}
int main(int argc,char **argv){
    assert(argc==2&&!chdir(argv[1]));cjkProbe();assert(cjkAvailable(5));
    assert(cjkEnter(5,123,0,false,CJ_FIRE_NORMAL,NULL));
    CjGame initial=cjkGame;
    assert(cjkExtraStatus[0]==1&&cjkExtraStatus[1]==0);
    // The base board and scoring must work while the supplement is pending.
    selectBase();
    CjAudioCue cue=cjkTakeAudio();
    assert(cue.kind==CJ_AUDIO_TAP&&cue.len==2&&cjkTakeAudio().kind==CJ_AUDIO_NONE);
    submit();
    cue=cjkTakeAudio();
    assert(cue.kind==CJ_AUDIO_WORD&&cue.len==2&&cue.points==cjkGame.score);
    assert(cjkTakeAudio().kind==CJ_AUDIO_NONE);
    assert(cjkGame.words==1&&cjkGame.turns==1&&cjkGame.lastWord==0);
    assert(cjkExtraStatus[0]==1);
    cjkLeave();
    assert(cjkExtraStatus[0]==0);
    assert(cjkEnter(5,123,0,false,CJ_FIRE_NORMAL,NULL));
    assert(!memcmp(&initial,&cjkGame,sizeof initial));
    awaitExtras();
    selectExtra();cjkGame.flame[1]=1;
    CjGame selected=cjkGame;draw(true);memcpy(saved,screen,sizeof saved);draw(true);
    assert(!memcmp(screen,saved,sizeof screen)&&!memcmp(&selected,&cjkGame,sizeof selected));
    draw(false);
    submit();assert(cjkGame.turns==1&&cjkGame.score==76&&cjkGame.words==1&&cjkGame.len==0);
    assert(cjkGame.lastWord==UINT16_MAX&&!cjkGame.flame[1]&&cjkGame.focus==3&&cjkGame.surveyed[3]);
    draw(true);memcpy(saved,screen,sizeof saved);draw(true);assert(!memcmp(saved,screen,sizeof saved));
    selectBase();submit();assert(cjkGame.lastWord==0&&cjkGame.words==2&&cjkGame.turns==2);
    cjkLeave();
    // Training and Daily never consult the extra dictionary.
    assert(cjkEnter(5,123,0,true,CJ_FIRE_NORMAL,NULL));selectExtra();submit();assert(!cjkGame.turns&&!cjkGame.words);
    selectBase();submit();assert(cjkGame.words==1);cjkLeave();
    assert(cjkEnter(5,123,20261130,false,CJ_FIRE_NORMAL,NULL));selectExtra();submit();assert(!cjkGame.turns&&!cjkGame.words);cjkLeave();
    // Missing and damaged supplements retain the base opening and gameplay.
    assert(!rename("nitro:/cjk/5.cjx","extra.save"));
    assert(cjkEnter(5,123,0,false,CJ_FIRE_NORMAL,NULL));assert(!memcmp(&initial,&cjkGame,sizeof initial));
    selectExtra();submit();assert(!cjkGame.turns);cjkLeave();
    FILE *bad=fopen("nitro:/cjk/5.cjx","wb");assert(bad);assert(fwrite("CJX1",1,4,bad)==4);fclose(bad);
    assert(cjkEnter(5,123,0,false,CJ_FIRE_NORMAL,NULL));selectExtra();submit();assert(!cjkGame.turns);selectBase();submit();assert(cjkGame.words==1);cjkLeave();
    assert(!remove("nitro:/cjk/5.cjx")&&!rename("extra.save","nitro:/cjk/5.cjx"));
#ifdef WP_NATIVE_LONG_WORDS
    // The isolated synthetic CJX2 pack must exercise the real touch frontend,
    // including both rows of the upper display and two-digit order labels.
    assert(!rename("nitro:/cjk/5.cjx","extra.save"));
    assert(!rename("long-game.cjx","nitro:/cjk/5.cjx"));
    const int route[20]={0,1,2,3,4,5,11,10,9,8,7,6,12,13,14,15,16,17,23,22};
    assert(cjkEnter(5,123,0,false,CJ_FIRE_NORMAL,NULL));
    awaitExtras();
    for(unsigned i=0;i<20;i++){
        int cell=route[i],col=cell/CJ_ROWS,row=cell%CJ_ROWS;
        cjkGame.tile[cell]=(uint16_t)('a'+i);
        input(KEY_TOUCH,18+28*col,20+25*row+12*(col&1));
        assert(cjkGame.len==i+1);
    }
    assert(cjSelected(&cjkGame)==-1);
    draw(true);memcpy(saved,screen,sizeof saved);draw(true);
    assert(!memcmp(saved,screen,sizeof saved));draw(false);
    submit();assert(cjkGame.turns==1&&cjkGame.score==600&&cjkGame.words==1&&!cjkGame.len);
    assert(cjkGame.lastWord==UINT16_MAX&&cjkGame.focus==22&&cjkGame.surveyed[22]);
    cjkLeave();
    for(int mode=0;mode<2;mode++){
        assert(cjkEnter(5,123,mode?20261130:0,!mode,CJ_FIRE_NORMAL,NULL));
        for(unsigned i=0;i<20;i++){
            int cell=route[i],col=cell/CJ_ROWS,row=cell%CJ_ROWS;
            cjkGame.tile[cell]=(uint16_t)('a'+i);
            input(KEY_TOUCH,18+28*col,20+25*row+12*(col&1));
        }
        assert(cjkGame.len==6);submit();assert(!cjkGame.words&&!cjkGame.turns);
        cjkLeave();
    }
    assert(!rename("nitro:/cjk/5.cjx","long-game.cjx")&&!rename("extra.save","nitro:/cjk/5.cjx"));
    puts("CJX2 GAME QA: 20-tile touch submission, wrapped display, ordinary Daily and training limits");
#endif
    puts("CJX1 GAME QA: >65535 submit, normal score/fire/clue, stable draw, base word, mode exclusions, missing/corrupt fallback, same seeded opening");
    return 0;
}

#include "cjk_core.h"
#include "words_generated.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
// Independent reference: original 36-cell neighbor scans and dictionary
// root order, without the optimization. Count actual playable DFS visits.
static unsigned oldVisits;
static bool adj(int a,int b){
    int dc=b/CJ_ROWS-a/CJ_ROWS,dr=b%CJ_ROWS-a%CJ_ROWS;
    return dc==0?(dr==1||dr==-1):((dc==1||dc==-1)&&(dr==0||dr==((a/CJ_ROWS&1)?1:-1)));
}
static bool oldWalk(const CjGame *g,const CjWord *w,int cell,int depth,
                   uint64_t used,uint8_t path[CJ_MAX],int urgent,bool hit){
    if((g->opened[cell]&&!g->back[cell])||(used&(UINT64_C(1)<<cell)))return false;
    oldVisits++;
    if(g->tile[cell]!=w->text[depth])return false;
    hit|=g->flame[cell]&&cell%CJ_ROWS==urgent;
    int left=w->len-depth-1,row=cell%CJ_ROWS;
    if(urgent>=0&&!hit&&(row+left<urgent||row-left>urgent))return false;
    path[depth]=(uint8_t)cell;
    if(depth+1==w->len)return urgent<0||hit;
    used|=UINT64_C(1)<<cell;
    for(int i=0;i<CJ_CELLS;i++)if(adj(cell,i)&&oldWalk(g,w,i,depth+1,used,path,urgent,hit))return true;
    return false;
}
static bool reference(CjGame *g,int urgent){
    uint8_t path[CJ_MAX];
    for(unsigned w=0;w<g->lex->count;w++)for(int p=0;p<CJ_CELLS;p++)
        if(oldWalk(g,&g->lex->words[w],p,0,0,path,urgent,false)){
            g->len=g->lex->words[w].len;memcpy(g->chain,path,g->len);return true;
        }
    return false;
}
static void checkHintBudget(void){
    CjWord words[129]={0};
    for(unsigned i=0;i<128;i++){
        words[i].len=6;
        for(int j=0;j<5;j++)words[i].text[j]='A';
        words[i].text[5]=(uint16_t)(0x5000+i);
    }
    words[128]=(CjWord){{'A','A'},2,"",""};
    CjLexicon lex={words,128,NULL,0};
    CjGame g;
    assert(cjStartMode(&g,&lex,7,CJ_FIRE_NORMAL,1,0));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='A';
    g.flame[5]=g.flame[11]=1;
    // Absent final glyphs used to exhaust every DFS budget.
    assert(!cjHint(&g)&&cjHintVisits==0);
    g.burnTick=g.burnEvery-1;
    assert(!cjHint(&g)&&cjHintVisits==0);
    lex.count=129;
    assert(cjHint(&g)&&cjSelected(&g)==128&&cjHintVisits<100);
    assert(cjSubmit(&g)&&!g.loss);

    // Multiplicity matters even when each individual glyph exists. An open
    // hole is not playable; an opened password diamond is a real tile.
    words[0]=(CjWord){{'A','B','B'},3,"",""};
    words[1]=(CjWord){{'A','B'},2,"",""};
    lex.count=2;
    assert(cjStart(&g,&lex,7));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='A';
    g.tile[1]=g.tile[2]='B';g.opened[2]=1;g.back[2]=0;
    assert(cjHint(&g)&&cjSelected(&g)==1);
    g.opened[2]=1;g.back[2]=1;
    assert(cjHint(&g)&&cjSelected(&g)==0);

    // Exercise hash collisions and the highest possible BMP codepoint.
    // A collision must not masquerade as a second copy of a different glyph.
    words[0]=(CjWord){{0,0},2,"",""};
    words[1]=(CjWord){{0,0x41,0xffff,0x4e00},4,"",""};
    assert(cjStart(&g,&lex,7));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='X';
    g.tile[0]=0;g.tile[1]=0x41;g.tile[2]=0xffff;g.tile[3]=0x4e00;
    assert(cjHint(&g)&&cjSelected(&g)==1);

    // Every glyph exists, but the last A-B edge is blocked by open holes.
    // Such words must not consume the search budget before a later real hint.
    for(unsigned i=0;i<128;i++)words[i]=(CjWord){{'A','A','A','A','A','B'},6,"",""};
    lex.count=128;
    assert(cjStartMode(&g,&lex,7,CJ_FIRE_NORMAL,1,0));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='A';
    g.tile[0]='B';g.opened[1]=g.opened[6]=1;g.back[1]=g.back[6]=0;
    g.flame[5]=g.flame[11]=1;
    assert(!cjHint(&g));
    unsigned nonDue=cjHintVisits;
    g.burnTick=g.burnEvery-1;
    assert(!cjHint(&g));
    printf("CJK DISCONNECTED HINTS: %u non-due and %u due DFS visits\n",nonDue,cjHintVisits);
    assert(nonDue==0&&cjHintVisits==0);
    words[128]=(CjWord){{'A','A'},2,"",""};lex.count=129;
    CjGame before=g;
    assert(cjHint(&g)&&cjSelected(&g)==128&&cjHintVisits<100);
    before.len=g.len;memcpy(before.chain,g.chain,g.len);
    assert(!memcmp(&g,&before,sizeof g));
    assert(cjSubmit(&g)&&!g.loss);

    // An opened password diamond restores the missing edge. A hint can
    // cross it, whereas a blank opened tile above could not be used.
    lex.count=128;
    assert(cjStart(&g,&lex,7));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='A';
    g.tile[0]='B';g.opened[1]=g.opened[6]=1;g.back[1]=0;g.back[6]=1;
    assert(cjHint(&g)&&cjSelected(&g)==0);

    // Pair feasibility cannot prove a whole path. The A-B edge exists in
    // a small disconnected island, but no six-tile route can reach it.
    // Keep the original DFS ceilings for candidates that pass the filter.
    assert(cjStartMode(&g,&lex,7,CJ_FIRE_NORMAL,1,0));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='A';
    g.tile[0]='B';g.opened[2]=g.opened[6]=g.opened[7]=1;
    g.back[2]=g.back[6]=g.back[7]=0;
    g.flame[5]=g.flame[11]=1;
    assert(!cjHint(&g));nonDue=cjHintVisits;
    g.burnTick=g.burnEvery-1;
    assert(!cjHint(&g));
    printf("CJK HINT BUDGET: %u non-due and %u due DFS visits\n",nonDue,cjHintVisits);
    assert(nonDue==36000&&cjHintVisits==48000);
}

static void checkUniqueDisconnectedWords(void){
    CjWord words[257]={0};unsigned count=0;
    // Distinct candidates all use available glyphs once, but A cannot
    // reach the isolated B. This is not dependent on duplicate entries.
    for(unsigned a=0;a<7&&count<256;a++)for(unsigned b=0;b<7&&count<256;b++)
        for(unsigned c=0;c<7&&count<256;c++)for(unsigned d=0;d<7&&count<256;d++){
            if(a==b||a==c||a==d||b==c||b==d||c==d)continue;
            words[count++]=(CjWord){{'A','B','C'+a,'C'+b,'C'+c,'C'+d},6,"",""};
        }
    assert(count==256);words[count]=(CjWord){{'A','A'},2,"",""};
    CjLexicon lex={words,257,NULL,0};CjGame g;
    assert(cjStart(&g,&lex,19));
    for(int i=0;i<CJ_CELLS;i++)g.tile[i]='A';
    for(unsigned i=0;i<7;i++)g.tile[8+i]=(uint16_t)('C'+i);
    g.tile[0]='B';g.opened[1]=g.opened[6]=1;g.back[1]=g.back[6]=0;
    CjGame before=g,expected=g;oldVisits=0;
    assert(reference(&expected,-1)&&cjSelected(&expected)==256);
    assert(!cjRecover(&g)&&!memcmp(&g,&before,sizeof g));
    assert(cjHint(&g)&&cjSelected(&g)==256&&cjHintVisits<100);
    assert(g.len==expected.len&&!memcmp(g.chain,expected.chain,g.len));
    printf("CJK LATE HINT: 256 unique disconnected candidates skipped; %u DFS visits\n",cjHintVisits);
}

int main(void){
    unsigned checked=0;unsigned long long former=0,optimized=0;
    for(int a=0;a<CJ_CELLS;a++)for(int b=0;b<CJ_CELLS;b++)assert(cjAdjacent(a,b)==adj(a,b));
    for(int lang=0;lang<3;lang++){
        const CjLexicon *lex=&lexicons[lang];assert(lex->count>=252);
        assert(cjDailyVocabulary(lex->count,20261127)==132);
        assert(cjDailyVocabulary(lex->count,20261128)==lex->count);
        assert(cjDailyVocabulary(lex->count,0)==lex->count);
        for(unsigned seed=1;seed<=256;seed++){
            CjGame g,old,before;
            assert(cjStartMode(&g,lex,seed,CJ_FIRE_NORMAL,1,0));
            if(seed&1)g.flame[(seed*17)%CJ_CELLS]=1;
            before=old=g;
            oldVisits=0;
            int urgent=-1;for(int i=0;i<CJ_CELLS;i++)if(g.flame[i]&&i%CJ_ROWS>urgent)urgent=i%CJ_ROWS;
            bool expected=urgent>=0&&reference(&old,urgent);
            if(!expected)expected=reference(&old,-1);
            bool actual=cjHint(&g);
            assert(actual&&expected&&cjSelected(&g)>=0);
            assert(g.len==old.len&&!memcmp(g.chain,old.chain,g.len));
            former+=oldVisits;optimized+=cjHintVisits;
            g.len=before.len;memcpy(g.chain,before.chain,sizeof g.chain);
            assert(!memcmp(&g,&before,sizeof g));
            checked++;
        }
        CjGame lesson;assert(cjStart(&lesson,lex,31)&&cjTrainingStep(&lesson)==1);
        assert(cjHint(&lesson)&&cjSubmit(&lesson)&&cjTrainingStep(&lesson)==2);
        int a=-1,b=-1;for(int i=0;i<CJ_CELLS;i++)if(!lesson.back[i]){if(a<0)a=i;else{b=i;break;}}
        assert(a>=0&&b>=0&&cjPeel(&lesson,a)==0&&cjTrainingStep(&lesson)==3);
        assert(cjPeel(&lesson,b)==0&&cjTrainingStep(&lesson)==4);
        assert(cjStartMode(&lesson,lex,31,CJ_FIRE_NORMAL,1,0)&&cjTrainingStep(&lesson)==0);
    }
    assert(optimized<former/2);
    printf("CJK OPTIMIZATION OK: %u identical hints; %llu old vs %llu new DFS visits (not FPS); tutorial and legacy date checks\n",checked,former,optimized);
    checkHintBudget();
    checkUniqueDisconnectedWords();
}

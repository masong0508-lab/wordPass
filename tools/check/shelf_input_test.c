#include "shelf_variant.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void center(const VsGame *g,unsigned cell,bool left,int *x,int *y){
    VsLayout l=vsLayout(g->size);unsigned c=cell/g->rows,r=cell%g->rows;
    *x=vsBoardOffset(left)+(int)(l.x+c*l.dx+l.w/2);
    *y=(int)(l.y+r*l.dy+(c&1)*l.odd+l.h/2);
}
static bool touch(VsGame *g,unsigned cell,bool down,bool left){
    int x,y;center(g,cell,left,&x,&y);return vsTouch(g,down,true,x,y,left);
}
static void release(VsGame *g,bool left){(void)vsTouch(g,false,false,0,0,left);}
int main(void){
    VsGame g={0};unsigned cases=0;
    for(unsigned size=0;size<VS_SIZE_COUNT;size++)for(unsigned hand=0;hand<2;hand++){
        bool left=hand!=0;
        assert(vsGridBegin(&g,size,42)&&vsPlant(&g,3));
        for(unsigned col=0;col<g.cols;col++){
            vsClear(&g);release(&g,left);
            unsigned first=col*g.rows,last=first+g.rows-1;
            assert(touch(&g,first,true,left));
            assert(touch(&g,last,false,left)&&g.len==g.rows);
            for(unsigned i=0;i<g.len;i++)assert(g.chain[i]==first+i);
            assert(touch(&g,first,false,left)&&g.len==1);
            release(&g,left);assert(!g.dragActive);cases++;
        }
        // Adjacent center-to-center strokes across both column parities.
        for(unsigned a=0;a<g.cells;a++)for(unsigned b=0;b<g.cells;b++)if(vsAdjacent(&g,a,b)){
            vsClear(&g);release(&g,left);assert(touch(&g,a,true,left));
            assert(touch(&g,b,false,left)&&g.len==2&&g.chain[1]==b);
            cases++;
        }
        vsClear(&g);release(&g,left);
        assert(!vsTouch(&g,true,true,vsPanelX(left)+23,50,left));
        assert(!touch(&g,0,false,left)&&!g.len);
        release(&g,left);assert(touch(&g,0,true,left));
        vsInputCancel(&g);assert(!touch(&g,g.rows-1,false,left)&&g.len==1);
        release(&g,left);assert(!touch(&g,g.cells-1,true,left)&&g.len==1);
        assert(!g.dragActive);release(&g,left);
        // Controller focus, adjacency and explicit selection; touch hides it.
        assert(vsCursorMove(&g,1,0)&&g.cursorActive&&g.cursor==0);
        assert(vsCursorMove(&g,0,1)&&g.cursor==1);
        assert(vsCursorSelect(&g)&&g.len==2&&g.chain[1]==1);
        while(vsCursorMove(&g,1,0)){}
        assert(g.cursor/g.rows==g.cols-1&&!vsCursorSelect(&g));
        assert(touch(&g,0,true,left)&&g.len==1&&!g.cursorActive);
        uint8_t marks[VS_CELLS];vsMarks(&g,marks);assert(marks[0]==1&&marks[1]==0);
        g.waiting=true;assert(!touch(&g,1,true,left)&&!vsCursorMove(&g,0,1));
        assert(vsPlant(&g,3)&&!g.dragActive&&!g.cursorActive&&!g.waiting);
        // Every cell in the full field is selectable with a fast vertical
        // snake, including all 100 physical tiles on Grand.
        for(unsigned c=0;c<g.cols;c++){
            unsigned first=c*g.rows+((c&1)?g.rows-1:0),last=c*g.rows+((c&1)?0:g.rows-1);
            assert(touch(&g,first,true,left));assert(touch(&g,last,false,left));release(&g,left);
        }
        assert(g.len==g.cells);vsMarks(&g,marks);
        for(unsigned i=0;i<g.len;i++)assert(marks[g.chain[i]]==i+1);
        assert(!vsTouch(&g,false,true,-1,100,left)&&!g.dragActive);
        cases++;
    }
    // Compare every touch-screen pixel against the old arithmetic geometry.
    // Alternate board sizes to exercise cache replacement and both hands.
    unsigned pixels=0;
    for(unsigned pass=0;pass<2;pass++)for(unsigned index=0;index<VS_SIZE_COUNT;index++){
        unsigned size=pass?VS_SIZE_COUNT-1-index:index;
        assert(vsGridBegin(&g,size,0));
        VsLayout l=vsLayout(size);
        for(unsigned hand=0;hand<2;hand++)for(int y=0;y<192;y++)for(int x=0;x<256;x++){
            int dx=x-vsBoardOffset(hand!=0)-(int)l.x,expected=-1;
            if(dx>=0){
                unsigned c=(unsigned)dx/l.dx;
                if(c<g.cols&&(unsigned)dx%l.dx<l.w){
                    int dy=y-(int)l.y-(int)((c&1)*l.odd);
                    if(dy>=0){
                        unsigned r=(unsigned)dy/l.dy;
                        if(r<g.rows&&(unsigned)dy%l.dy<l.h)expected=(int)(c*g.rows+r);
                    }
                }
            }
            assert(vsHitHand(&g,x,y,hand!=0)==expected);pixels++;
        }
        assert(vsHit(&g,-1,20)==-1&&vsHit(&g,20,-1)==-1);
        assert(vsHit(&g,256,20)==-1&&vsHit(&g,20,192)==-1);
    }
    printf("WORD HUNT HIT MAP QA: %u exhaustive pixels across layouts and hands\n",pixels);
    printf("WORD HUNT INPUT QA: %u stroke cases, both hands, controller, full-board selection and canceled strokes\n",cases);
    return 0;
}

#include "lang_picker.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned points=0;
    const int counts[]={11,13,16,20,21};
    for(unsigned k=0;k<sizeof counts/sizeof *counts;k++){
        int count=counts[k];
        for(int y=0;y<192;y++)for(int x=0;x<256;x++){
            int expected=-1;
            for(int i=0;i<count;i++){
                int left=lpX(i),top=lpY(i);
                if(x>=left&&x<left+lpWidth(count)&&y>=top&&y<top+LP_HEIGHT){
                    assert(expected==-1);expected=i;
                }
            }
            assert(lpHit(count,x,y)==expected);points++;
        }
        for(int i=0;i<count;i++){
            assert(lpHit(count,lpX(i)+lpWidth(count)/2,lpY(i)+5)==i);
            int other=lpAcross(count,i,i<LP_ROWS?1:-1);
            if(other>=0)assert(lpAcross(count,other,i<LP_ROWS?-1:1)==i);
        }
        assert(lpHit(count,-1,30)==-1&&lpHit(count,256,30)==-1);
        assert(lpHit(count,30,-1)==-1&&lpHit(count,30,192)==-1);
    }
    assert(lpAcross(21,10,1)==-1&&lpAcross(21,0,1)==11);
    printf("LANG PICK QA: %u exhaustive touch points, row gaps and cross-column navigation\n",points);
    return 0;
}

#ifndef WORDPASS_LANG_PICKER_H
#define WORDPASS_LANG_PICKER_H
/* All versions use the same row geometry, with up to 11 rows per column. */
enum { LP_ROWS=11, LP_X=12, LP_Y=22, LP_DY=13, LP_HEIGHT=12,
       LP_WIDTH=112, LP_GAP=8, LP_FULL_WIDTH=232, LP_MAX=22 };
static inline int lpWidth(int count){return count<=LP_ROWS?LP_FULL_WIDTH:LP_WIDTH;}
static inline int lpX(int index){return LP_X+(index/LP_ROWS)*(LP_WIDTH+LP_GAP);}
static inline int lpY(int index){return LP_Y+(index%LP_ROWS)*LP_DY;}
static inline int lpHit(int count,int x,int y){
    if(count<1||count>LP_MAX||y<LP_Y||y>=LP_Y+LP_ROWS*LP_DY)return -1;
    int dy=y-LP_Y,row=dy/LP_DY;
    if(dy%LP_DY>=LP_HEIGHT)return -1;
    for(int col=0;col<(count+LP_ROWS-1)/LP_ROWS;col++){
        int index=col*LP_ROWS+row,left=lpX(index);
        if(index<count&&x>=left&&x<left+lpWidth(count))return index;
    }
    return -1;
}
static inline int lpAcross(int count,int index,int dir){
    if(index<0||index>=count||count<=LP_ROWS||count>LP_MAX)return -1;
    if(dir<0&&index>=LP_ROWS)return index-LP_ROWS;
    if(dir>0&&index<LP_ROWS&&index+LP_ROWS<count)return index+LP_ROWS;
    return -1;
}
#endif

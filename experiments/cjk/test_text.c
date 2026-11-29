#include "cjk_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    uint16_t out[31];char lines[3][31];
    assert(cjReadingLine("ışık",out)==4);
    assert(out[0]==0x131&&out[1]==0x15f&&out[2]==0x131&&out[3]=='k'&&out[4]==0);
    assert(cjReadingLine("abcdefghijklmnopqrstuvwxyz1234",out)==30);
    assert(out[27]=='2'&&out[29]=='4'&&out[30]==0);
    assert(cjReadingLine("abcdefghijklmnopqrstuvwxyz12345",out)==30);
    assert(out[26]=='1'&&out[27]=='.'&&out[28]=='.'&&out[29]=='.'&&out[30]==0);
    assert(cjReadingLine("あいうえおかきくけこさしすせそた",out)==16);
    assert(out[12]==0x3059&&out[13]=='.'&&out[14]=='.'&&out[15]=='.'&&out[16]==0);
    assert(cjReadingLine("",out)==0&&out[0]==0);
    assert(cjMeaningLines("alpha beta gamma delta epsilon zeta eta theta iota kappa",lines,3)==2);
    assert(!strcmp(lines[0],"alpha beta gamma delta epsilon"));
    assert(!strcmp(lines[1],"zeta eta theta iota kappa"));
    assert(cjMeaningLines("alpha beta gamma delta epsilon zeta eta theta iota kappa",lines,1)==1);
    assert(!strcmp(lines[0],"alpha beta gamma delta..."));
    assert(cjMeaningLines("abcdefghijklmnopqrstuvwxyz12345",lines,1)==1);
    assert(!strcmp(lines[0],"abcdefghijklmnopqrstuvwxyz1..."));
    assert(cjMeaningLines("one",lines,3)==1&&!strcmp(lines[0],"one")&&!lines[1][0]&&!lines[2][0]);
    assert(cjMeaningLines("",lines,3)==0&&!lines[0][0]);
    puts("TEXT OK: UTF-8 reading widths, word wrapping and visible clipping without stale lines");
}

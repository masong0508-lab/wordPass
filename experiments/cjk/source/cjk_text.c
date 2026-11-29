#include "cjk_text.h"
#include <string.h>
static uint16_t nextCode(const unsigned char **cursor){
    const unsigned char *p=*cursor;uint16_t cp=*p++;
    if(cp>=0xc2&&cp<=0xdf&&(*p&0xc0)==0x80){cp=(uint16_t)(((cp&31)<<6)|(*p&63));p++;}
    else if(cp>=0xe0&&cp<=0xef&&p[0]&&(p[0]&0xc0)==0x80&&p[1]&&(p[1]&0xc0)==0x80){
        cp=(uint16_t)(((cp&15)<<12)|((p[0]&63)<<6)|(p[1]&63));p+=2;
    }else if(cp>=128)cp='?';
    *cursor=p;return cp;
}
unsigned cjReadingLine(const char *text,uint16_t out[CJ_TEXT_COLUMNS+1]){
    const unsigned char *p=(const unsigned char *)(text?text:"");
    unsigned n=0,width=0;
    while(*p){
        const unsigned char *next=p;uint16_t cp=nextCode(&next);
        unsigned advance=cp<128?8:16;
        if(width+advance>240)break;
        out[n++]=cp;width+=advance;p=next;
    }
    if(*p){
        while(n&&width>216)width-=out[--n]<128?8:16;
        out[n++]='.';out[n++]='.';out[n++]='.';
    }
    out[n]=0;return n;
}
unsigned cjMeaningLines(const char *text,char out[CJ_TEXT_LINES][CJ_TEXT_COLUMNS+1],unsigned limit){
    memset(out,0,CJ_TEXT_LINES*(CJ_TEXT_COLUMNS+1));
    if(!text)return 0;
    if(limit>CJ_TEXT_LINES)limit=CJ_TEXT_LINES;
    unsigned lines=0;
    while(lines<limit){
        while(*text==' ')text++;
        if(!*text)break;
        unsigned n=0;while(n<CJ_TEXT_COLUMNS&&text[n])n++;
        if(text[n]&&text[n]!=' '){
            unsigned split=n;while(split&&text[split-1]!=' ')split--;
            if(split)n=split;
        }
        memcpy(out[lines],text,n);text+=n;
        while(n&&out[lines][n-1]==' ')n--;
        out[lines][n]=0;
        while(*text==' ')text++;
        if(lines+1==limit&&*text){
            if(n>CJ_TEXT_COLUMNS-3){
                n=CJ_TEXT_COLUMNS-3;
                unsigned split=n;while(split&&out[lines][split-1]!=' ')split--;
                if(split)n=split-1;
            }
            while(n&&out[lines][n-1]==' ')n--;
            memcpy(out[lines]+n,"...",4);
        }
        lines++;
    }
    return lines;
}

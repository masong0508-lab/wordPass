#ifndef WORDPASS_CJK_TEXT_H
#define WORDPASS_CJK_TEXT_H
#include <stdint.h>
#define CJ_TEXT_COLUMNS 30
#define CJ_TEXT_LINES 3
/* Fit the information panel; ASCII is 8px and native reading glyphs 16px. */
unsigned cjReadingLine(const char *text,uint16_t out[CJ_TEXT_COLUMNS+1]);
unsigned cjMeaningLines(const char *text,char out[CJ_TEXT_LINES][CJ_TEXT_COLUMNS+1],unsigned limit);
#endif

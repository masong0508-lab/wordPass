#ifndef WORDPASS_LONG_CAREER_H
#define WORDPASS_LONG_CAREER_H
#include <stdbool.h>
#include <stdint.h>
enum { LC_LANGUAGES=11, LC_WORD_MAX=64, LC_WORD_MIN=21 };
typedef struct {
    uint32_t bestScore;
    char longest[LC_WORD_MAX+1], bestWord[LC_WORD_MAX+1];
} LongCareerRecord;
// Independent alternating save slots. The legacy settings image is untouched.
void longCareerLoad(const char *settingsPath);
const LongCareerRecord *longCareerGet(unsigned language);
bool longCareerNote(unsigned language,const char *word,uint32_t score);
bool longCareerFlush(void);
bool longCareerPersistent(void);
bool longCareerSaveError(void);
#endif

#include "cjk_core.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    static const unsigned before[]={252,252,252,141,157,160,165,93};
    static const unsigned released[]={252,252,252,159,176,160,195,93};
    static const unsigned after[]={30000,25000,25000,20000,14000,7000,6000,4500};
    for(unsigned locale=0;locale<8;++locale){
        assert(cjDailyVocabularyForLocale(locale,after[locale],20261128)==before[locale]);
        assert(cjDailyVocabularyForLocale(locale,after[locale],20261127)==(locale<3?132:before[locale]));
        assert(cjDailyVocabularyForLocale(locale,after[locale],20261129)==released[locale]);
        assert(cjDailyVocabularyForLocale(locale,after[locale],20261130)==after[locale]);
        assert(cjDailyVocabularyForLocale(locale,after[locale],0)==after[locale]);
        assert(cjDailyVocabularyForLocale(locale,32,20261128)==32);
    }
    puts("DAILY COMPATIBILITY OK: historical per-locale pools and unrestricted new games");
}

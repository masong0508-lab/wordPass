#include "game.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    static const unsigned char twins[30]={
        0,0,0,0,0,0,0,0,0,0,1,1,2,2,
#if WP_EXPERIMENTAL_LOCKDOWN_RAMP
        2,2,3,3,4,4,5,
#else
        3,3,4,4,5,5,6,
#endif
        6,7,7,8,8,8,8,8,8
    };
    static const unsigned char pulses[30]={
        6,6,6,6,6,6,6,6,5,5,5,4,4,4,
#if WP_EXPERIMENTAL_LOCKDOWN_RAMP
        4,4,4,
#else
        3,3,3,
#endif
        3,3,3,3,3,3,3,3,3,3,3,3,3
    };
    for (int shelf=1;shelf<=30;++shelf) {
        ShelfRules rules;
        boardShelfRules(shelf,&rules);
        assert(rules.twinEighths==twins[shelf-1]);
        assert(boardTwinEighths(shelf)==twins[shelf-1]);
        assert(rules.pulseEvery==pulses[shelf-1]);
    }
    for(int mod=0;mod<DAILYMOD_COUNT;++mod) {
        ShelfRules daily;
        boardDailyRules(mod,&daily);
        assert(!daily.lockdown&&daily.pulseEvery==6&&daily.twinEighths==0);
    }
    puts("LOCKDOWN RAMP OK: explicit build selection, all shelves, unchanged Daily");
    return 0;
}

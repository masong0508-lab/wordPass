#ifndef WORDPASS_LONG_GROWTH_STORE_H
#define WORDPASS_LONG_GROWTH_STORE_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "long_growth_reader.h"
enum { WLG_STORE_MAX=WLG_HEADER+64*67 };
typedef struct {
    unsigned char *data;
    size_t bytes;
    unsigned locale;
    bool tried;
} WlgStore;
/* Zero-init before first use. Entry pointers live until close or switch. */
void wlgStoreClose(WlgStore *s);
bool wlgStoreEnsure(WlgStore *s,const char *root,const char *code,unsigned locale,
                    unsigned expectedSize,uint32_t expectedChecksum);
const char *wlgStoreEntry(const WlgStore *s,unsigned index);
int wlgStoreLookup(const WlgStore *s,const char *word);
#endif

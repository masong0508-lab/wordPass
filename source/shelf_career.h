#ifndef WORDPASS_SHELF_CAREER_H
#define WORDPASS_SHELF_CAREER_H
#include "shelf_variant.h"
enum { VH_LEGACY_LANGS=11, VH_LANGS=21, VH_LIMIT=999999999 };
typedef struct {
    uint32_t words,targets,bestRun,longest;
} VhRecord;
void vhLoad(const char *cfg);
bool vhNote(unsigned language,unsigned size,unsigned letters,uint32_t runScore,bool target);
const VhRecord *vhGet(unsigned language,unsigned size);
unsigned vhCompactProgress(void);
bool vhFlush(void);
bool vhPersistent(void);
bool vhSaveError(void);
#endif

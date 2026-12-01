#ifndef WORDPASS_CJK_STREAM_H
#define WORDPASS_CJK_STREAM_H
#include "cjk_pack.h"

// Experimental read-only supplement: no per-word resident allocation.
// Not connected to the retail or integrated ROM's live dictionary yet.
typedef struct {
    FILE *file;
    uint32_t count, textStart, textBytes;
    const CjPack *base;
    unsigned char cache[320];
} CjStream;

// Start zero-initialized. The base pack must outlive the stream.
// stamp is the FNV-1a checksum of the exact validated base file.
bool cjStreamOpen(CjStream *s,const char *path,const CjPack *base,uint32_t stamp,unsigned locale);
void cjStreamClose(CjStream *s);
// Sorted supplemental ordinal, or -1 on a miss or I/O error.
int cjStreamFind(CjStream *s,const uint16_t *tiles,unsigned len);
bool cjStreamText(CjStream *s,unsigned index,const char **reading,const char **meaning);
#endif

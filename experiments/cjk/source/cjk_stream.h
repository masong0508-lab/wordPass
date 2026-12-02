#ifndef WORDPASS_CJK_STREAM_H
#define WORDPASS_CJK_STREAM_H
#include "cjk_pack.h"

#define CJ_STREAM_MAX 20
#define CJ_STREAM_FENCES 64  // bounded in-RAM index; never scales with vocabulary count
// Experimental read-only supplement: no per-word resident allocation.
// Enabled in Classic manual play only by the optional native growth build.
typedef struct {
    FILE *file;
    uint32_t count, textStart, textBytes;
    unsigned width; // 6 for CJX1, 20 for optional CJX2
    const CjPack *base;
    unsigned char cache[320];
    uint16_t query[CJ_STREAM_MAX];
    int queryResult;
    bool queryValid;
    unsigned textIndex, meaningOffset;
    unsigned fenceStep, fenceCount;
    uint16_t fences[CJ_STREAM_FENCES][CJ_STREAM_MAX];
} CjStream;

// Start zero-initialized. The base pack must outlive the stream.
// stamp is the FNV-1a checksum of the exact validated base file.
bool cjStreamOpen(CjStream *s,const char *path,const CjPack *base,uint32_t stamp,unsigned locale);
void cjStreamClose(CjStream *s);
// Read the exact base file stamp only if the optional supplement exists.
bool cjStreamOpenMatching(CjStream *s,const char *path,const CjPack *base,const char *basePath,unsigned locale);
int cjStreamLookup(void *context,const uint16_t *tiles,unsigned len);
// Sorted supplemental ordinal, or -1 on a miss or I/O error.
int cjStreamFind(CjStream *s,const uint16_t *tiles,unsigned len);
// Sample one exact previously validated key for native Word Hunt targets.
unsigned cjStreamKey(CjStream *s,unsigned index,uint16_t out[CJ_STREAM_MAX]);
bool cjStreamText(CjStream *s,unsigned index,const char **reading,const char **meaning);
#endif

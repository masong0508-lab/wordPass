#ifndef WORDPASS_CJK_PACK_H
#define WORDPASS_CJK_PACK_H

#include "cjk_core.h"
#include <stdio.h>

typedef struct { uint16_t code, rows[16]; } CjGlyph;
_Static_assert(sizeof(CjGlyph) == 34, "packed glyph stride");

typedef enum {
    CJ_PACK_NONE,
    CJ_PACK_IO,
    CJ_PACK_FORMAT,
    CJ_PACK_MEMORY
} CjPackError;

typedef enum {
    CJ_LOAD_NONE,CJ_LOAD_OPEN,CJ_LOAD_HEADER,CJ_LOAD_ALLOC,
    CJ_LOAD_WORDS,CJ_LOAD_INDEX,CJ_LOAD_ASSETS,CJ_LOAD_METADATA,CJ_LOAD_CHECKSUM,
    CJ_LOAD_READY
} CjLoadPhase;

typedef struct {
    CjLexicon lex;
    unsigned char *data;
    const CjGlyph *glyphs;
    unsigned glyphCount;
    const uint16_t (*labels)[15];
    const uint8_t (*ascii)[10];
    size_t allocatedBytes;
    unsigned format;
    uint32_t sourceStamp; // FNV-1a of exact validated file, including header
    CjPackError error;
    CjLoadPhase phase;
    unsigned item; // failing word or metadata ordinal

    // Internal CJK2 streaming and cache state.
    FILE *file;
    const unsigned char *metadataOffsets;
    size_t metadataStart;
    unsigned cachedIndex, cachedMeaning;
    unsigned char cache[63 + 1 + 255 + 1];
} CjPack;

// Fast title availability check: only the bounded header and exact file size.
// A positive header probe is not full validation; cjPackOpen still checks all bytes.
bool cjPackHeaderProbe(const char *path,unsigned expectedUi);
bool cjPackProbe(const char *path, unsigned expectedUi);
// Initialize pack with {0} before first use. Open replaces any existing pack.
bool cjPackOpen(CjPack *pack, const char *path, unsigned locale, unsigned expectedUi);
void cjPackClose(CjPack *pack);
// Both borrowed strings stay valid until a different index is requested or
// the pack closes. Both outputs are NULL on failure.
bool cjPackText(CjPack *pack, unsigned index, const char **reading, const char **meaning);

#endif

#include "cjk_pack.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum {
    V1_HEADER = 16, V1_WORD = 76, V1_FILE_LIMIT = 65536,
    V2_HEADER = 24, V2_WORD = 14, V2_FILE_LIMIT = 4 * 1024 * 1024,
    GLYPH_BYTES = 34, LABEL_BYTES = 30, ASCII_BYTES = 950
};

typedef struct {
    unsigned format, count, glyphs, labels;
    size_t headerBytes, wordBytes, dataBytes, textBytes, fileBytes;
    uint32_t checksum;
} Header;

static unsigned rd16(const unsigned char *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static uint32_t rd32(const unsigned char *p)
{
    return rd16(p) | ((uint32_t)rd16(p + 2) << 16);
}

static uint32_t hashBytes(uint32_t hash, const unsigned char *data, size_t bytes)
{
    while (bytes--) hash = (hash ^ *data++) * 16777619u;
    return hash;
}

static CjPackError readExact(FILE *file, void *data, size_t bytes)
{
    if (fread(data, 1, bytes, file) == bytes) return CJ_PACK_NONE;
    return ferror(file) ? CJ_PACK_IO : CJ_PACK_FORMAT;
}

static CjPackError endOfPack(FILE *file, const Header *header, uint32_t hash)
{
    if (hash != header->checksum || fgetc(file) != EOF) return CJ_PACK_FORMAT;
    return ferror(file) ? CJ_PACK_IO : CJ_PACK_NONE;
}

static CjPackError readHeader(FILE *file, unsigned expectedUi, Header *header,
                              unsigned char raw[V2_HEADER])
{
    if (fseek(file, 0, SEEK_END)) return CJ_PACK_IO;
    long length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET)) return CJ_PACK_IO;
    if (length < V1_HEADER || length > V2_FILE_LIMIT) return CJ_PACK_FORMAT;
    CjPackError error = readExact(file, raw, V1_HEADER);
    if (error) return error;
    if (memcmp(raw, "CJK", 3) || (raw[3] != '1' && raw[3] != '2'))
        return CJ_PACK_FORMAT;

    header->format = raw[3] - '0';
    header->count = rd16(raw + 4);
    header->glyphs = rd16(raw + 6);
    header->labels = rd16(raw + 8);
    header->checksum = rd32(raw + 12);
    if (!header->count || !header->glyphs || !header->labels ||
        header->labels != expectedUi || rd16(raw + 10))
        return CJ_PACK_FORMAT;

    size_t assets = GLYPH_BYTES * header->glyphs + LABEL_BYTES * header->labels + ASCII_BYTES;
    if (header->format == 1) {
        if (header->count > 1024 || header->glyphs > 1024 || length > V1_FILE_LIMIT)
            return CJ_PACK_FORMAT;
        header->headerBytes = V1_HEADER;
        header->wordBytes = V1_WORD * header->count;
        header->dataBytes = V1_HEADER + header->wordBytes + assets;
        header->textBytes = 0;
        header->fileBytes = header->dataBytes;
    } else {
        if (header->count > 32768 || header->glyphs > 8192 || length < V2_HEADER)
            return CJ_PACK_FORMAT;
        error = readExact(file, raw + V1_HEADER, V2_HEADER - V1_HEADER);
        if (error) return error;
        uint32_t textBytes = rd32(raw + 16);
        if (rd32(raw + 20) || !textBytes || textBytes > V2_FILE_LIMIT)
            return CJ_PACK_FORMAT;
        header->headerBytes = V2_HEADER;
        header->wordBytes = V2_WORD * header->count;
        header->dataBytes = 2 * header->count + 4 * (header->count + 1) + assets;
        header->textBytes = textBytes;
        header->fileBytes = V2_HEADER + header->wordBytes + header->dataBytes + textBytes;
    }
    // Counts and textBytes are bounded above before the products and sums.
    return header->fileBytes == (size_t)length ? CJ_PACK_NONE : CJ_PACK_FORMAT;
}

bool cjPackHeaderProbe(const char *path,unsigned expectedUi)
{
    FILE *file=fopen(path,"rb");
    if(!file)return false;
    Header header;unsigned char raw[V2_HEADER];
    CjPackError error=readHeader(file,expectedUi,&header,raw);
    if(fclose(file))return false;
    return !error;
}
bool cjPackProbe(const char *path, unsigned expectedUi)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    unsigned char raw[V2_HEADER], chunk[512];
    Header header;
    CjPackError error = readHeader(file, expectedUi, &header, raw);
    if (!error) {
        uint32_t hash = 2166136261u;
        size_t remaining = header.fileBytes - header.headerBytes;
        while (remaining) {
            size_t bytes = remaining < sizeof chunk ? remaining : sizeof chunk;
            error = readExact(file, chunk, bytes);
            if (error) break;
            hash = hashBytes(hash, chunk, bytes);
            remaining -= bytes;
        }
        if (!error) error = endOfPack(file, &header, hash);
    }
    fclose(file);
    return !error;
}

static bool bmpCode(unsigned cp)
{
    return cp && !(cp >= 0xd800 && cp <= 0xdfff);
}

static bool tileCodeOK(unsigned locale, unsigned cp)
{
    switch (locale) {
    case 0:
    case 1:
    case 2: return cp >= 0x3000 && bmpCode(cp);
    case 3: return cp >= 0xac00 && cp <= 0xd7a3;
    case 4: return cp >= 0xe000 && cp < 0xf000;
    case 5: return cp >= 'a' && cp <= 'z';
    case 6: return (cp >= 'a' && cp <= 'z') || cp == 0xe7 || cp == 0x11f ||
                   cp == 0x131 || cp == 0xf6 || cp == 0x15f || cp == 0xfc ||
                   cp == 0xe2 || cp == 0xee || cp == 0xfb;
    case 7: return cp >= 0x370 && cp <= 0x3ff;
    default: return false;
    }
}

static bool inlineAscii(const unsigned char *text)
{
    const unsigned char *end = text + 31;
    while (text < end && *text && *text < 0x80) text++;
    return text < end && !*text;
}

static bool readWord(CjWord *word, const unsigned char *raw, unsigned locale, unsigned format)
{
    unsigned len = raw[12];
    if (len < 2 || len > CJ_MAX || raw[13]) return false;
    for (unsigned i = 0; i < CJ_MAX; i++) {
        unsigned cp = rd16(raw + 2 * i);
        if (i < len) {
            if (!tileCodeOK(locale, cp)) return false;
            word->text[i] = (uint16_t)cp;
        } else if (format == 2 && cp) {
            return false;
        }
    }
    word->len = (uint8_t)len;
    if (format == 1) {
        if (!inlineAscii(raw + 14) || !inlineAscii(raw + 45)) return false;
        word->reading = (const char *)raw + 14;
        word->meaning = (const char *)raw + 45;
    }
    return true;
}

// Every resident section exposed as uint16_t is two-byte aligned. The
// metadata offsets may be unaligned and are always read with rd32.
static void nativeU16(unsigned char *data, size_t bytes)
{
    const uint16_t one = 1;
    if (*(const unsigned char *)&one) return;
    for (size_t i = 0; i < bytes; i += 2) {
        uint16_t value = (uint16_t)rd16(data + i);
        memcpy(data + i, &value, sizeof value);
    }
}

static bool hasGlyph(const CjPack *pack, unsigned cp, bool visible)
{
    unsigned lo = 0, hi = pack->glyphCount;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (pack->glyphs[mid].code < cp) lo = mid + 1;
        else hi = mid;
    }
    if (lo == pack->glyphCount || pack->glyphs[lo].code != cp) return false;
    if (!visible) return true;
    for (unsigned i = 0; i < 16; i++) if (pack->glyphs[lo].rows[i]) return true;
    return false;
}

static bool prepareAssets(CjPack *pack, const Header *header, unsigned char *assets)
{
    size_t glyphBytes = GLYPH_BYTES * header->glyphs;
    size_t labelBytes = LABEL_BYTES * header->labels;
    nativeU16(assets, glyphBytes + labelBytes);
    pack->glyphs = (const CjGlyph *)assets;
    pack->glyphCount = header->glyphs;
    pack->labels = (const uint16_t (*)[15])(assets + glyphBytes);
    pack->ascii = (const uint8_t (*)[10])(assets + glyphBytes + labelBytes);
    for (unsigned i = 0; i < header->glyphs; i++) {
        unsigned cp = pack->glyphs[i].code;
        if (!bmpCode(cp) || (i && pack->glyphs[i - 1].code >= cp))
            return false;
    }
    for (unsigned i = 0; i < header->labels; i++) {
        const uint16_t *label = pack->labels[i];
        if (!label[0] || label[14]) return false;
        unsigned j = 0;
        for (; label[j]; j++) if (!hasGlyph(pack, label[j], false)) return false;
        if (header->format == 2) {
            for (; j < 15; j++) if (label[j]) return false;
        }
    }
    // Repeated characters share validation within this immutable pack.
    // Direct-mapped cache stores the exact code, never just a hash match.
    // Collisions fall back to the full visible-glyph check.
    uint16_t checked[128] = {0};
    for (unsigned i = 0; i < header->count; i++) {
        const CjWord *word = &pack->lex.words[i];
        for (unsigned j = 0; j < word->len; j++) {
            unsigned cp = word->text[j], slot = cp & 127u;
            if (!cp) return false;
            if (checked[slot] == cp) continue;
            if (!hasGlyph(pack, cp, true)) return false;
            checked[slot] = (uint16_t)cp;
        }
    }
    return true;
}

static bool indexBefore(const CjWord *words, unsigned left, unsigned right)
{
    const CjWord *a = &words[left], *b = &words[right];
    unsigned n = a->len < b->len ? a->len : b->len;
    for (unsigned i = 0; i < n; i++)
        if (a->text[i] != b->text[i]) return a->text[i] < b->text[i];
    if (a->len != b->len) return a->len < b->len;
    return left < right;
}

static bool prepareIndex(CjPack *pack, const Header *header)
{
    nativeU16(pack->data, 2 * header->count);
    pack->lex.order = (const uint16_t *)pack->data;
    pack->lex.orderCount = (uint16_t)header->count;
    // Strict ordering by (tile sequence, original ID) precludes repeats.
    // Exactly count in-range IDs therefore also prove the full permutation.
    for (unsigned i = 0; i < header->count; i++) {
        unsigned id = pack->lex.order[i];
        if (id >= header->count || (i && !indexBefore(pack->lex.words, pack->lex.order[i - 1], id)))
            return false;
    }
    return true;
}

static bool validReading(const CjPack *pack, const unsigned char *p, const unsigned char *end)
{
    while (p < end) {
        unsigned cp = *p++;
        if (cp < 0x80) {
            if (cp < ' ' || cp > '~') return false;
            continue;
        }
        unsigned continuation, minCode;
        if (cp >= 0xc2 && cp <= 0xdf) {
            cp &= 0x1f;
            continuation = 1;
            minCode = 0xa0; // U+0080..U+009F are control codes.
        } else if (cp >= 0xe0 && cp <= 0xef) {
            cp &= 0x0f;
            continuation = 2;
            minCode = 0x800;
        } else {
            return false;
        }
        if (end - p < (ptrdiff_t)continuation) return false;
        while (continuation--) {
            if ((*p & 0xc0) != 0x80) return false;
            cp = (cp << 6) | (*p++ & 0x3f);
        }
        if (cp < minCode || !bmpCode(cp) || !hasGlyph(pack, cp, true))
            return false;
    }
    return true;
}

// Return the meaning's offset only for a complete valid record. Zero is
// never a successful offset, since even an empty reading has a terminator.
static unsigned meaningOffset(const CjPack *pack, size_t bytes)
{
    const unsigned char *text = pack->cache;
    const unsigned char *sep = memchr(text, 0, bytes);
    if (!sep || sep - text > 63 || !validReading(pack, text, sep)) return 0;
    const unsigned char *end = text + bytes - 1;
    if (end <= sep + 1 || end - sep - 1 > 255 || *end) return 0;
    for (const unsigned char *p = sep + 1; p < end; p++)
        if (*p < ' ' || *p > '~') return 0;
    return (unsigned)(sep - text) + 1;
}

static CjPackError loadV1(CjPack *pack, const Header *header, const unsigned char *raw,
                          CjWord *words, unsigned locale)
{
    pack->phase=CJ_LOAD_WORDS;
    memcpy(pack->data, raw, V1_HEADER);
    unsigned char *records = pack->data + V1_HEADER;
    size_t bytes = header->dataBytes - V1_HEADER;
    CjPackError error = readExact(pack->file, records, bytes);
    if (error) return error;
    pack->phase=CJ_LOAD_CHECKSUM;
    error = endOfPack(pack->file, header, hashBytes(2166136261u, records, bytes));
    if (error) return error;
    pack->sourceStamp=hashBytes(hashBytes(2166136261u,raw,V1_HEADER),records,bytes);
    pack->phase=CJ_LOAD_WORDS;
    for (unsigned i = 0; i < header->count; i++){
        pack->item=i;
        if (!readWord(&words[i], records + V1_WORD * i, locale, 1)) return CJ_PACK_FORMAT;
    }
    pack->phase=CJ_LOAD_ASSETS;pack->item=0;
    return prepareAssets(pack, header, records + header->wordBytes) ? CJ_PACK_NONE : CJ_PACK_FORMAT;
}

static CjPackError loadV2(CjPack *pack, const Header *header,const unsigned char *raw,CjWord *words, unsigned locale)
{
    enum { BATCH_WORDS = 32 };
    unsigned char records[V2_WORD * BATCH_WORDS];
    uint32_t hash = 2166136261u;
    uint32_t stamp=hashBytes(2166136261u,raw,V2_HEADER);
    pack->phase=CJ_LOAD_WORDS;
    for (unsigned i = 0; i < header->count;) {
        pack->item=i;
        unsigned n = header->count - i;
        if (n > BATCH_WORDS) n = BATCH_WORDS;
        CjPackError error = readExact(pack->file, records, V2_WORD * n);
        if (error) return error;
        hash = hashBytes(hash, records, V2_WORD * n);
        stamp=hashBytes(stamp,records,V2_WORD*n);
        for (unsigned j = 0; j < n; j++, i++){
            pack->item=i;
            if (!readWord(&words[i], records + V2_WORD * j, locale, 2)) return CJ_PACK_FORMAT;
        }
    }

    pack->phase=CJ_LOAD_INDEX;pack->item=0;
    CjPackError error = readExact(pack->file, pack->data, header->dataBytes);
    if (error) return error;
    hash = hashBytes(hash, pack->data, header->dataBytes);
    stamp=hashBytes(stamp,pack->data,header->dataBytes);
    if (!prepareIndex(pack, header)) return CJ_PACK_FORMAT;
    const unsigned char *offsets = pack->data + 2 * header->count;
    pack->phase=CJ_LOAD_ASSETS;
    if (!prepareAssets(pack, header, pack->data + 2 * header->count + 4 * (header->count + 1)))
        return CJ_PACK_FORMAT;
    pack->phase=CJ_LOAD_METADATA;
    pack->metadataOffsets = offsets;
    pack->metadataStart = header->fileBytes - header->textBytes;
    if (rd32(offsets) || rd32(offsets + 4 * header->count) != header->textBytes)
        return CJ_PACK_FORMAT;
    uint32_t start = 0;
    // Validate the same exact bytes in sequential blocks, avoiding one stdio
    // read per metadata record. A record may straddle a block boundary.
    unsigned char chunk[1024];size_t at=0,used=0;
    uint32_t remaining=(uint32_t)header->textBytes;
    for (unsigned i = 1; i <= header->count; i++) {
        pack->item=i-1;
        uint32_t end = rd32(offsets + 4 * i);
        if (end <= start || end > header->textBytes || end - start > sizeof pack->cache)
            return CJ_PACK_FORMAT;
        size_t bytes = end - start;
        size_t copied=0;
        while(copied<bytes){
            if(at==used){
                if(!remaining)return CJ_PACK_FORMAT;
                used=remaining<sizeof chunk?remaining:sizeof chunk;
                error=readExact(pack->file,chunk,used);
                if(error)return error;
                hash=hashBytes(hash,chunk,used);stamp=hashBytes(stamp,chunk,used);
                remaining-=(uint32_t)used;at=0;
            }
            size_t take=bytes-copied;
            if(take>used-at)take=used-at;
            memcpy(pack->cache+copied,chunk+at,take);
            copied+=take;at+=take;
        }
        if (!meaningOffset(pack, bytes)) return CJ_PACK_FORMAT;
        start = end;
    }
    if(remaining||at!=used)return CJ_PACK_FORMAT;
    pack->phase=CJ_LOAD_CHECKSUM;pack->item=0;
    error=endOfPack(pack->file,header,hash);
    if(!error)pack->sourceStamp=stamp;
    return error;
}

void cjPackClose(CjPack *pack)
{
    if (pack->file) fclose(pack->file);
    free((void *)pack->lex.words);
    free(pack->data);
    memset(pack, 0, sizeof *pack);
}

bool cjPackOpen(CjPack *pack, const char *path, unsigned locale, unsigned expectedUi)
{
    cjPackClose(pack);
    pack->phase=CJ_LOAD_OPEN;
    pack->file = fopen(path, "rb");
    if (!pack->file) {
        pack->error = errno == ENOMEM ? CJ_PACK_MEMORY : CJ_PACK_IO;
        return false;
    }

    Header header;
    unsigned char raw[V2_HEADER];
    pack->phase=CJ_LOAD_HEADER;
    CjPackError error = readHeader(pack->file, expectedUi, &header, raw);
    if (!error) {
        pack->phase=CJ_LOAD_ALLOC;
        CjWord *words = calloc(header.count, sizeof *words);
        pack->lex.words = words;
        if (words) pack->data = malloc(header.dataBytes);
        if (!pack->data) error = CJ_PACK_MEMORY;
        else if (header.format == 1) error = loadV1(pack, &header, raw, words, locale);
        else error = loadV2(pack, &header,raw, words, locale);
    }
    if (error) {
        CjLoadPhase phase=pack->phase;unsigned item=pack->item;
        cjPackClose(pack);
        pack->phase=phase;pack->item=item;
        pack->error = error;
        return false;
    }

    if (header.format == 1) {
        fclose(pack->file);
        pack->file = NULL;
    }
    pack->format = header.format;
    pack->lex.count = (uint16_t)header.count;
    pack->allocatedBytes = header.dataBytes + header.count * sizeof(CjWord);
    pack->cachedIndex = UINT_MAX;
    pack->phase=CJ_LOAD_READY;pack->item=0;
    return true;
}

bool cjPackText(CjPack *pack, unsigned index, const char **reading, const char **meaning)
{
    *reading = *meaning = NULL;
    if (pack->format == 2 && index != pack->cachedIndex) {
        pack->cachedIndex = index;
        pack->cachedMeaning = 0;
        if (index < pack->lex.count) {
            const unsigned char *offset = pack->metadataOffsets + 4 * index;
            uint32_t start = rd32(offset);
            size_t bytes = rd32(offset + 4) - start;
            clearerr(pack->file);
            if (!fseek(pack->file, (long)(pack->metadataStart + start), SEEK_SET) &&
                !readExact(pack->file, pack->cache, bytes))
                pack->cachedMeaning = meaningOffset(pack, bytes);
        }
    }
    if (index >= pack->lex.count) return false;
    if (pack->format == 1) {
        *reading = pack->lex.words[index].reading;
        *meaning = pack->lex.words[index].meaning;
        return true;
    }
    if (!pack->cachedMeaning) return false;
    *reading = (const char *)pack->cache;
    *meaning = (const char *)pack->cache + pack->cachedMeaning;
    return true;
}

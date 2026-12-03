#include "cjk_pack.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    V1_HEADER = 16, V2_HEADER = 24, V1_STRIDE = 76, V2_STRIDE = 14,
    GLYPH_STRIDE = 34, UI_STRIDE = 30, ASCII_SIZE = 950, UI_COUNT = 32,
    GLYPH_COUNT = 4
};
static const uint16_t codes[GLYPH_COUNT] = {0x00e9, 0x4e01, 0x4f00, 0xf000};
static unsigned char *fixture;
static size_t size, orderAt, offsetsAt, glyphsAt, labelsAt, textAt;
static const char *fixturePath;

#ifdef CJ_PACK_TEST_FAULTS
static unsigned allocFailure, liveAllocations, openFiles, reads;
static bool shortRead;

void *__real_malloc(size_t bytes);
void *__real_calloc(size_t count, size_t bytes);
void __real_free(void *data);
FILE *__real_fopen(const char *path, const char *mode);
int __real_fclose(FILE *file);
size_t __real_fread(void *data, size_t stride, size_t count, FILE *file);

void *__wrap_malloc(size_t bytes)
{
    if (allocFailure && !--allocFailure) return NULL;
    void *data = __real_malloc(bytes);
    if (data) liveAllocations++;
    return data;
}
void *__wrap_calloc(size_t count, size_t bytes)
{
    if (allocFailure && !--allocFailure) return NULL;
    void *data = __real_calloc(count, bytes);
    if (data) liveAllocations++;
    return data;
}
void __wrap_free(void *data)
{
    if (data) {
        assert(liveAllocations > 0);
        liveAllocations--;
    }
    __real_free(data);
}
FILE *__wrap_fopen(const char *path, const char *mode)
{
    FILE *file = __real_fopen(path, mode);
    if (file) openFiles++;
    return file;
}
int __wrap_fclose(FILE *file)
{
    assert(openFiles > 0);
    openFiles--;
    return __real_fclose(file);
}
size_t __wrap_fread(void *data, size_t stride, size_t count, FILE *file)
{
    reads++;
    if (shortRead) {
        shortRead = false;
        assert(count > 1);
        return __real_fread(data, stride, 1, file);
    }
    return __real_fread(data, stride, count, file);
}
#endif

static void put16(size_t at, uint16_t value)
{
    fixture[at] = (unsigned char)value;
    fixture[at + 1] = (unsigned char)(value >> 8);
}
static void put32(size_t at, uint32_t value)
{
    put16(at, (uint16_t)value);
    put16(at + 2, (uint16_t)(value >> 16));
}
static void checksum(unsigned header)
{
    uint32_t value = 0x811c9dc5;
    for (size_t i = header; i < size; i++) {
        value ^= fixture[i];
        value *= 0x1000193;
    }
    put32(12, value);
}
static void save(size_t bytes)
{
    FILE *file = fopen(fixturePath, "wb");
    assert(file);
    assert(fwrite(fixture, 1, bytes, file) == bytes);
    assert(fclose(file) == 0);
}

static void makeFixture(unsigned format, unsigned count, unsigned uiCount, bool longText)
{
    const unsigned header = format == 1 ? V1_HEADER : V2_HEADER;
    const unsigned stride = format == 1 ? V1_STRIDE : V2_STRIDE;
    orderAt = header + stride * count;
    offsetsAt = orderAt + 2 * count;
    glyphsAt = format == 1 ? orderAt : offsetsAt + 4 * (count + 1);
    labelsAt = glyphsAt + GLYPH_STRIDE * GLYPH_COUNT;
    textAt = labelsAt + uiCount * UI_STRIDE + ASCII_SIZE;
    free(fixture);
    fixture = calloc(textAt + (format == 2 ? count * (longText ? 321 : 16) : 0) + 1, 1);
    assert(fixture);
    memcpy(fixture, format == 1 ? "CJK1" : "CJK2", 4);
    put16(4, count);
    put16(6, GLYPH_COUNT);
    put16(8, uiCount);
    size = textAt;
    for (unsigned i = 0; i < count; i++) {
        size_t at = header + stride * i;
        put16(at, i == 1 || i == 3 ? 0x4e01 : 0x4f00);
        put16(at + 2, 0x4e01);
        if (i == 3) put16(at + 4, 0x4f00);
        fixture[at + 12] = i == 3 ? 3 : 2;
        if (format == 1) {
            memcpy(fixture + at + 14, "legacy", 6);
            memcpy(fixture + at + 45, "description", 11);
            continue;
        }
        // Numeric order puts U+4E01 ahead of U+4F00 even though its low byte
        // is larger. IDs 0 and 2 spell the same word. ID 1 prefixes ID 3.
        static const uint16_t first[] = {1, 3, 0, 2};
        put16(orderAt + 2 * i, i < 4 ? first[i] : i);
        put32(offsetsAt + 4 * i, size - textAt);
        if (i == 0) {
            memcpy(fixture + size, "\xc3\xa9\xe4\xb8\x81", 5);
            size += 5;
        } else if (i == 2 && longText) {
            for (unsigned j = 0; j < 21; j++) {
                memcpy(fixture + size, "\xe4\xb8\x81", 3);
                size += 3;
            }
        }
        fixture[size++] = 0;
        if (longText) {
            memset(fixture + size, 'a' + (i % 26), 255);
            size += 255;
        } else {
            memcpy(fixture + size, "meaning", 7);
            size += 7;
        }
        fixture[size++] = 0;
    }
    if (format == 2) {
        put32(offsetsAt + 4 * count, size - textAt);
        put32(16, size - textAt);
    }
    for (size_t i = 0; i < GLYPH_COUNT; i++) {
        put16(glyphsAt + GLYPH_STRIDE * i, codes[i]);
        put16(glyphsAt + GLYPH_STRIDE * i + 2, 0x8000);
    }
    for (size_t i = 0; i < uiCount; i++) put16(labelsAt + UI_STRIDE * i, 0xf000);
    fixture[textAt - ASCII_SIZE + 7] = 0x99;
    checksum(header);
    save(size);
}

static void assertCleared(const CjPack *pack)
{
    assert(!pack->format && !pack->allocatedBytes && !pack->glyphCount);
    assert(!pack->lex.words && !pack->lex.count && !pack->lex.order && !pack->lex.orderCount);
    assert(!pack->data && !pack->glyphs && !pack->labels && !pack->ascii);
#ifdef CJ_PACK_TEST_FAULTS
    assert(openFiles == 0 && liveAllocations == 1); // fixture only
#endif
}

static void testLegacy(void)
{
    makeFixture(1, 5, 31, false);
    CjPack pack = {0};
    assert(cjPackProbe(fixturePath, 31));
    assert(!cjPackProbe(fixturePath, UI_COUNT));
    assert(cjPackOpen(&pack, fixturePath, 0, 31));
    assert(pack.error == CJ_PACK_NONE && pack.format == 1);
    assert(pack.allocatedBytes == size + 5 * sizeof(CjWord));
    assert(pack.lex.count == 5 && !pack.lex.order && !pack.lex.orderCount);
    const char *reading, *meaning;
    assert(cjPackText(&pack, 0, &reading, &meaning));
    assert(reading == pack.lex.words[0].reading && !strcmp(reading, "legacy"));
    assert(meaning == pack.lex.words[0].meaning && !strcmp(meaning, "description"));
    assert(!cjPackText(&pack, 5, &reading, &meaning) && !reading && !meaning);
    cjPackClose(&pack);
    assertCleared(&pack);
}

static void testLargeAndCached(void)
{
    makeFixture(2, 257, UI_COUNT, true);
    CjPack pack = {0};
    assert(size > 65536);
#ifdef CJ_PACK_TEST_FAULTS
    unsigned probeReads=reads;
#endif
    assert(cjPackHeaderProbe(fixturePath,UI_COUNT));
#ifdef CJ_PACK_TEST_FAULTS
    assert(reads-probeReads==2); // CJK2 header, never scan the payload.
#endif
    assert(!cjPackHeaderProbe(fixturePath,UI_COUNT-1));
    assert(cjPackProbe(fixturePath, UI_COUNT));
    assert(cjPackOpen(&pack, fixturePath, 0, UI_COUNT));
    assert(pack.error == CJ_PACK_NONE && pack.format == 2);
    assert(pack.lex.count == 257 && pack.lex.orderCount == 257);
    assert(pack.lex.order[0] == 1 && pack.lex.order[1] == 3);
    assert(pack.lex.order[2] == 0 && pack.lex.order[3] == 2 && pack.lex.order[256] == 256);
    assert(pack.lex.words[0].text[0] == 0x4f00 && pack.lex.words[0].len == 2);
    assert(pack.lex.words[3].text[2] == 0x4f00 && pack.lex.words[3].len == 3);
    assert(!pack.lex.words[0].reading && !pack.lex.words[0].meaning);
    assert(pack.glyphCount == 4 && pack.glyphs[0].code == 0xe9 && pack.glyphs[0].rows[0] == 0x8000);
    assert(pack.labels[31][0] == 0xf000 && pack.labels[31][14] == 0);
    assert(pack.ascii[0][7] == 0x99);
    assert(pack.allocatedBytes == textAt - orderAt + 257 * sizeof(CjWord));

    const char *reading, *meaning;
    assert(cjPackText(&pack, 0, &reading, &meaning));
    assert(!strcmp(reading, "\xc3\xa9\xe4\xb8\x81"));
    assert(strlen(meaning) == 255 && meaning[0] == 'a' && meaning[254] == 'a');
    const char *cachedReading = reading, *cachedMeaning = meaning;
#ifdef CJ_PACK_TEST_FAULTS
    unsigned before = reads;
#endif
    assert(cjPackText(&pack, 0, &reading, &meaning));
    assert(reading == cachedReading && meaning == cachedMeaning);
#ifdef CJ_PACK_TEST_FAULTS
    assert(reads == before && openFiles == 1);
#endif
    assert(cjPackText(&pack, 1, &reading, &meaning));
    assert(!*reading && strlen(meaning) == 255 && *meaning == 'b');
    assert(cjPackText(&pack, 2, &reading, &meaning));
    assert(strlen(reading) == 63 && *meaning == 'c');
    assert(cjPackText(&pack, 256, &reading, &meaning));
    assert(!*reading && *meaning == 'w');
    assert(cjPackText(&pack, 0, &reading, &meaning) && *meaning == 'a');
    assert(!cjPackText(&pack, 257, &reading, &meaning) && !reading && !meaning);
    cjPackClose(&pack);
    cjPackClose(&pack);
    assertCleared(&pack);
}

static void testMaximumCount(void)
{
    makeFixture(2, 32768, UI_COUNT, false);
    CjPack pack = {0};
    assert(cjPackOpen(&pack, fixturePath, 0, UI_COUNT));
    assert(pack.lex.count == 32768 && pack.lex.order[32767] == 32767);
    const char *reading, *meaning;
    assert(cjPackText(&pack, 32767, &reading, &meaning));
    assert(!*reading && !strcmp(meaning, "meaning"));
    cjPackClose(&pack);
}

static void assertBad(CjPack *pack, unsigned locale, unsigned uiCount)
{
    assert(!cjPackOpen(pack, fixturePath, locale, uiCount));
    assert(pack->error == CJ_PACK_FORMAT);
    assertCleared(pack);
}

static void testMalformedHeaderAndLength(void)
{
    CjPack pack = {0};
    const struct { size_t offset; unsigned char value; } malformed[] = {
        {3, '3'}, {4, 0}, {5, 0x81}, {6, 0}, {7, 0x21},
        {8, 33}, {10, 1}, {12, 0}, {17, 0xff}, {19, 0xff}, {23, 1}
    };
    for (size_t i = 0; i < sizeof malformed / sizeof *malformed; i++) {
        makeFixture(2, 5, UI_COUNT, false);
        fixture[malformed[i].offset] = malformed[i].value;
        save(size);
        assert(!cjPackProbe(fixturePath, UI_COUNT));
        assertBad(&pack, 0, UI_COUNT);
    }
    makeFixture(2, 5, UI_COUNT, false);
    assertBad(&pack, 0, 31);
    const size_t cuts[] = {0, 15, 16, 23, 24, orderAt, offsetsAt + 2, glyphsAt, labelsAt, textAt, size - 1, size + 1};
    for (size_t i = 0; i < sizeof cuts / sizeof *cuts; i++) {
        save(cuts[i]);
        assert(!cjPackProbe(fixturePath, UI_COUNT));
        assertBad(&pack, 0, UI_COUNT);
    }
    makeFixture(1, 5, UI_COUNT, false);
    fixture[21] ^= 1;
    save(size);
    assert(!cjPackProbe(fixturePath, UI_COUNT));
    assertBad(&pack, 0, UI_COUNT);
    assert(remove(fixturePath) == 0);
    assert(!cjPackProbe(fixturePath, UI_COUNT));
    assert(!cjPackOpen(&pack, fixturePath, 0, UI_COUNT));
    assert(pack.error == CJ_PACK_IO);
    assertCleared(&pack);
}

static void testMalformedPayload(void)
{
    CjPack pack = {0};
    makeFixture(2, 5, UI_COUNT, false);
    const struct { size_t offset; unsigned char value; } malformed[] = {
        {V2_HEADER + 12, 1}, {V2_HEADER + 12, 7}, {V2_HEADER + 13, 1},
        {V2_HEADER + 4, 1}, {V2_HEADER + 2, 2}, {V2_HEADER + 3, 0xd8},
        {orderAt, 0}, {orderAt, 5},                         // duplicate and out-of-range
        {offsetsAt, 1}, {offsetsAt + 4, 0}, {offsetsAt + 4, 255},
        {offsetsAt + 8, 1}, {offsetsAt + 4 * 5, 1}, {offsetsAt + 4 * 5 + 3, 255},
        {glyphsAt + 3, 0}, {glyphsAt + GLYPH_STRIDE + 3, 0},  // blank reading / tile glyph
        {labelsAt + 1, 0}, {labelsAt + 2, 1}, {labelsAt + 29, 0xf0},
        {textAt, 0x80}, {textAt, 0xc0}, {textAt, 0xf0}, {textAt + 1, 0xff},
        {textAt + 5, 'x'}, {textAt + 6, 0x1f}, {textAt + 6, 0x80},
        {textAt + 7, 0}, {size - 1, 'x'}
    };
    for (size_t i = 0; i < sizeof malformed / sizeof *malformed; i++) {
        makeFixture(2, 5, UI_COUNT, false);
        fixture[malformed[i].offset] = malformed[i].value;
        checksum(V2_HEADER);
        save(size);
        assert(cjPackProbe(fixturePath, UI_COUNT));
        assertBad(&pack, 0, UI_COUNT);
    }
    makeFixture(2, 5, UI_COUNT, false);
    put16(glyphsAt + GLYPH_STRIDE, codes[0]);
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // duplicate glyph
    makeFixture(2, 5, UI_COUNT, false);
    put16(orderAt + 4, 2);
    put16(orderAt + 6, 0);
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // duplicate spelling, reversed ID tie
    makeFixture(2, 5, UI_COUNT, false);
    put16(orderAt, 3);
    put16(orderAt + 2, 1);
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // prefix after longer word
    makeFixture(2, 5, UI_COUNT, false);
    put16(orderAt, 0);
    put16(orderAt + 2, 2);
    put16(orderAt + 4, 4);
    put16(orderAt + 6, 1);
    put16(orderAt + 8, 3);
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // byte order differs from u16 order
    makeFixture(2, 5, UI_COUNT, false);
    memcpy(fixture + textAt, "\xed\xa0\x80\xc3\xa9", 5);
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // surrogate in UTF-8
    makeFixture(2, 5, UI_COUNT, false);
    fixture[textAt + 1] = 0xa8;
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // valid UTF-8, absent glyph
    makeFixture(2, 5, UI_COUNT, false);
    put16(glyphsAt, 0x0080);
    fixture[textAt] = 0xc2;
    fixture[textAt + 1] = 0x80;
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // control code, even with a glyph
    makeFixture(2, 5, UI_COUNT, true);
    fixture[textAt + 5] = 'x';
    fixture[textAt + 64] = 0;
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // too-long reading in structurally sized record
    makeFixture(2, 5, UI_COUNT, true);
    put32(offsetsAt + 4, 263);
    fixture[textAt + 261] = 'u';
    fixture[textAt + 262] = 0;
    checksum(V2_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // 256-byte meaning in bounded span
}

static void testLocaleAndLegacyValidation(void)
{
    CjPack pack = {0};
    makeFixture(1, 5, UI_COUNT, false);
    assertBad(&pack, 3, UI_COUNT);
    assertBad(&pack, 5, UI_COUNT);
    assertBad(&pack, 6, UI_COUNT);
    assertBad(&pack, 7, UI_COUNT);
    memset(fixture + V1_HEADER + 14, 'r', 31);
    checksum(V1_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // missing inline terminator
    makeFixture(1, 5, UI_COUNT, false);
    fixture[V1_HEADER + 14] = 0x80;
    checksum(V1_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // inline CJK1 text is ASCII
    makeFixture(1, 5, UI_COUNT, false);
    put16(glyphsAt, 0);
    checksum(V1_HEADER);
    save(size);
    assertBad(&pack, 0, UI_COUNT);                          // invalid glyph ID, even when unused

    for (unsigned format = 1; format <= 2; format++) {
        makeFixture(format, 5, UI_COUNT, false);
        unsigned header = format == 1 ? V1_HEADER : V2_HEADER;
        unsigned stride = format == 1 ? V1_STRIDE : V2_STRIDE;
        for (size_t at = header; at < orderAt; at += stride) {
            for (size_t tile = 0; tile < fixture[at + 12]; tile++) {
                size_t tileAt = at + tile * 2;
                put16(tileAt, fixture[tileAt + 1] == 0x4e ? 0xe000 : 0xefff);
            }
        }
        put16(glyphsAt + GLYPH_STRIDE, 0xe000);
        put16(glyphsAt + 2 * GLYPH_STRIDE, 0xefff);
        if (format == 2) memcpy(fixture + textAt + 2, "\xee\x80\x80", 3);
        checksum(header);
        save(size);
        assert(cjPackOpen(&pack, fixturePath, 4, UI_COUNT));
        assert(pack.lex.words[0].text[0] == 0xefff);
        put16(header, 0xf000);                             // existing UI glyph, invalid Hindi tile
        checksum(header);
        save(size);
        assertBad(&pack, 4, UI_COUNT);                    // failed replacement also releases the old pack
    }
}

#ifdef CJ_PACK_TEST_FAULTS
static void testAllocationRetry(void)
{
    CjPack pack = {0};
    for (unsigned format = 1; format <= 2; format++) {
        makeFixture(format, 5, UI_COUNT, false);
        for (unsigned failure = 1; failure <= 2; failure++) {
            allocFailure = failure;
            assert(!cjPackOpen(&pack, fixturePath, 0, UI_COUNT));
            assert(pack.error == CJ_PACK_MEMORY);
            assertCleared(&pack);
            assert(!allocFailure);
            assert(cjPackOpen(&pack, fixturePath, 0, UI_COUNT));
            assert(pack.error == CJ_PACK_NONE);
            cjPackClose(&pack);
        }
    }
}
static void testShortReadCache(void)
{
    CjPack pack = {0};
    makeFixture(2, 5, UI_COUNT, false);
    assert(cjPackOpen(&pack, fixturePath, 0, UI_COUNT));
    const char *reading, *meaning;
    assert(cjPackText(&pack, 0, &reading, &meaning) && *reading);
    shortRead = true;
    unsigned before = reads;
    assert(!cjPackText(&pack, 1, &reading, &meaning) && !reading && !meaning);
    assert(reads == before + 1);
    assert(!cjPackText(&pack, 1, &reading, &meaning) && !reading && !meaning);
    assert(reads == before + 1);
    assert(cjPackText(&pack, 2, &reading, &meaning) && !*reading && !strcmp(meaning, "meaning"));
    assert(cjPackText(&pack, 1, &reading, &meaning) && !*reading && !strcmp(meaning, "meaning"));
    cjPackClose(&pack);
    assertCleared(&pack);
}
#endif

int main(int argc, char **argv)
{
    assert(argc == 2);
    fixturePath = argv[1];
    testLegacy();
    testLargeAndCached();
    testMaximumCount();
    testMalformedHeaderAndLength();
    testMalformedPayload();
    testLocaleAndLegacyValidation();
#ifdef CJ_PACK_TEST_FAULTS
    testAllocationRetry();
    testShortReadCache();
#endif
    free(fixture);
#ifdef CJ_PACK_TEST_FAULTS
    assert(liveAllocations == 0 && openFiles == 0);
#endif
    assert(remove(fixturePath) == 0);
    puts("CJK1/CJK2 pack reader tests passed");
    return 0;
}

#include "cjk_pack.h"

#include <stdlib.h>
#include <string.h>

static void write16(unsigned n)
{
    fputc(n & 0xff, stdout);
    fputc((n >> 8) & 0xff, stdout);
}

static void write32(size_t n)
{
    write16(n & 0xffff);
    write16((n >> 16) & 0xffff);
}

int main(int argc, char **argv)
{
    if (argc != 4) return 1;
    unsigned locale = (unsigned)strtoul(argv[1], NULL, 10);
    unsigned uiCount = (unsigned)strtoul(argv[2], NULL, 10);
    const char *path = argv[3];
    if (!cjPackProbe(path, uiCount)) {
        fprintf(stderr, "Could not probe %s\n", path);
        return 1;
    }
    CjPack pack = {0};
    if (!cjPackOpen(&pack, path, locale, uiCount)) {
        fprintf(stderr, "Could not open %s (pack error %d)\n", path, pack.error);
        return 1;
    }

    // Normalize host pointers out of the allocation count for the DS budget.
    size_t dsBytes = pack.allocatedBytes - sizeof(CjWord) * pack.lex.count + 24u * pack.lex.count;
    write16(pack.format);
    write16(pack.lex.count);
    write16(pack.glyphCount);
    write32(dsBytes);
    for (unsigned i = 0; i < pack.lex.count; i++) {
        const CjWord *word = &pack.lex.words[i];
        const char *reading, *meaning;
        if (!cjPackText(&pack, i, &reading, &meaning)) {
            fprintf(stderr, "Could not read word %u in %s\n", i, path);
            cjPackClose(&pack);
            return 1;
        }
        fputc(word->len, stdout);
        for (unsigned j = 0; j < word->len; j++) write16(word->text[j]);
        fwrite(reading, 1, strlen(reading) + 1, stdout);
        fwrite(meaning, 1, strlen(meaning) + 1, stdout);
    }
    for (unsigned i = 0; i < pack.lex.orderCount; i++) write16(pack.lex.order[i]);
    for (unsigned i = 0; i < pack.glyphCount; i++) {
        write16(pack.glyphs[i].code);
        for (unsigned j = 0; j < 16; j++) write16(pack.glyphs[i].rows[j]);
    }
    for (unsigned i = 0; i < uiCount; i++)
        for (unsigned j = 0; j < 15; j++) write16(pack.labels[i][j]);
    fwrite(pack.ascii, 1, 95 * 10, stdout);
    cjPackClose(&pack);
    return fflush(stdout) != 0 || ferror(stdout);
}

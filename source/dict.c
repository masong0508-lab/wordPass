// Dictionary: sorted packed records, binary search per length (format WPD3, lengths 3..20).
// Record width depends on word length (5 bits per letter, left aligned, big-endian); bit 0
// of the last byte is the tier: 0 common, 1 rare.
#include "game.h"
#include <string.h>
#include "dict_bin.h"
#include "variants_bin.h"
#ifdef WP_LATIN_GROWTH
#include <fcntl.h>
#include <unistd.h>
#endif

#define MIN_LEN 3
#define MAX_LEN MAX_WORD
#define REC_MAX 13

// bytes per record for words of length 0..20; every width leaves at least two spare bits
static const u8 recLen[MAX_LEN + 1] = { 0, 0, 0, 4, 4, 4, 4, 5, 6, 7, 7, 8, 8, 9, 9, 10, 11, 11, 12, 13, 13 };

// One sorted table per file: the dictionary (WPD3) and the spelling variants (WPV1) share a layout.
static const u8 tightLen[MAX_LEN+1]={0,0,0,2,3,4,4,5,6,6,7,7,8,9,9,10,11,11,12,12,13};
typedef struct {
    const u8 *base[MAX_LEN + 1];
    u32 count[MAX_LEN + 1];
    const u8 *width;
    // Exact packed key, not a hash. Reuse the tier while a selected word
    // stays unchanged; tableInit clears both positive and negative hits.
    u8 lastKey[REC_MAX],lastLen,lastTier;
} Table;
static Table dict, variants;
#ifdef WP_DICT_CACHE_QA
unsigned long dictLookupProbes;
#define DICT_PROBE() (++dictLookupProbes)
#else
#define DICT_PROBE() ((void)0)
#endif
static int longLanguage = -1;
#include "long_words.h"
#include "long_index.h"
#ifdef WP_LONG_INVENTORY
#include "long_growth.h"
#include "long_growth_store.h"
_Static_assert((int)WLG_LOCALES==(int)LANG_COUNT,"long-growth locale mismatch");
static WlgStore longGrowth;
static void longGrowthEnsure(void){
    if(longLanguage<0||longLanguage>=LANG_COUNT||longGrowth.tried)return;
#ifdef ARM9
    const char *root="nitro:/lang/";
#else
    const char *root="data/lang/";
#endif
    (void)wlgStoreEnsure(&longGrowth,root,langCode(longLanguage),(unsigned)longLanguage,
                         wpLongGrowthMeta[longLanguage][0],wpLongGrowthMeta[longLanguage][1]);
}
#endif
#define LONG_COUNT (sizeof longWords/sizeof *longWords)
_Static_assert(sizeof longStable/sizeof *longStable==LONG_COUNT,"long-word index stale");
_Static_assert(sizeof longSorted/sizeof *longSorted==LONG_COUNT,"long-word sort stale");
_Static_assert(sizeof longOffsets/sizeof *longOffsets==LANG_COUNT+1,"long-word locale index stale");

// Iterate only the active language, retaining the original source order.
const char *dictLongEntry(unsigned index)
{
    if(longLanguage<0||longLanguage>=LANG_COUNT)return NULL;
    unsigned start=longOffsets[longLanguage],end=longOffsets[longLanguage+1];
    if(index<end-start)return longWords[longStable[start+index]].word;
#ifdef WP_LONG_INVENTORY
    longGrowthEnsure();
    return wlgStoreEntry(&longGrowth,index-(end-start));
#else
    return NULL;
#endif
}


// Recognition only: leave the historical WPD3, board and save limits intact.
#define LONG_MAX 64
static int longLookup(const char *word, int len)
{
    if (longLanguage < 0 || !word || len <= MAX_LEN || len > LONG_MAX) return 0;
    char normalized[LONG_MAX + 1];
    for (int i = 0; i < len; i++) {
        unsigned ch = (unsigned char)word[i] | 32u;
        if (ch < 'a' || ch > 'z') return 0;
        normalized[i] = (char)ch;
    }
    normalized[len] = 0;
    unsigned lo=longOffsets[longLanguage],hi=longOffsets[longLanguage+1];
    while(lo<hi){
        unsigned mid=lo+(hi-lo)/2;
        int cmp=strcmp(normalized,longWords[longSorted[mid]].word);
        if(!cmp)return 2;
        if(cmp<0)hi=mid;else lo=mid+1;
    }
#ifdef WP_LONG_INVENTORY
    longGrowthEnsure();
    return wlgStoreLookup(&longGrowth,normalized);
#else
    return 0;
#endif
}

// bytes = how many bytes the image really has (a loaded language file), or IMAGE_TRUSTED for the compiled-in tables.
// An image whose magic is wrong, whose header is cut short, whose records would run past its end or that holds no
// words at all leaves the table empty and returns false.
static bool tableInit(Table *t, const u8 *p, size_t bytes, const char *magic)
{
    memset(t, 0, sizeof(*t));
    const size_t hdr = 4 + 4 * (size_t)(MAX_LEN - MIN_LEN + 1);
    // A two-byte truncated file must never be compared as four-byte magic.
    if (!p || (bytes != IMAGE_TRUSTED && bytes < hdr)) return false;
    bool compact=!memcmp(magic,"WPD3",4)&&!memcmp(p,"WPC3",4);
    if(!compact&&memcmp(p,magic,4))return false;
    const u8 *width=compact?tightLen:recLen;
    const u8 *q = p + 4;
    u32 counts[MAX_LEN + 1];
    unsigned long long total = hdr, words = 0;
    for (int n = MIN_LEN; n <= MAX_LEN; n++) {
        counts[n] = q[0] | (q[1] << 8) | (q[2] << 16) | ((u32)q[3] << 24);
        q += 4;
        total += (unsigned long long)counts[n] * width[n];
        words += counts[n];
    }
    if (bytes != IMAGE_TRUSTED && (total != bytes || words == 0)) return false;
    t->width=width;
    for (int n = MIN_LEN; n <= MAX_LEN; n++) {
        t->base[n] = q;
        t->count[n] = counts[n];
        q += (size_t)counts[n] * width[n];
    }
    return true;
}

void dictInit(void)
{
#ifdef WP_LONG_INVENTORY
    wlgStoreClose(&longGrowth);
#endif
#ifdef WP_LATIN_GROWTH
    dictExtraClose();
#endif
    longLanguage = tableInit(&dict, dict_bin, IMAGE_TRUSTED, "WPD3") ? LANG_EN : -1;
    tableInit(&variants, variants_bin, IMAGE_TRUSTED, "WPV1");
}

// Point the validation table at another WPD3 image of `bytes` bytes (a language loaded from the filesystem); the
// spelling variants stay as dictInit left them (they only apply to English). False (and an empty table) when the
// image is not what it says it is.
bool dictSetForLanguage(const u8 *p, size_t bytes, int language) {
#ifdef WP_LONG_INVENTORY
    wlgStoreClose(&longGrowth);
#endif
#ifdef WP_LATIN_GROWTH
    dictExtraClose();
#endif
    bool ok = tableInit(&dict, p, bytes, "WPD3");
    longLanguage = ok && language >= 0 && language < LANG_COUNT ? language : -1;
    return ok;
}

bool dictSet(const u8 *p, size_t bytes) {
    return dictSetForLanguage(p, bytes, p == dict_bin && bytes == IMAGE_TRUSTED ? LANG_EN : -1);
}

// 5 bits per letter, big-endian, left aligned in rec bytes, tier bit clear. A letter at bit
// offset b lands in the 16-bit window starting at byte b / 8 (5 + 7 bits never overflow it).
static void packWord(const char *w, int len, u8 *out, int rec)
{
    memset(out, 0, rec);
    for (int i = 0; i < len; i++) {
        u32 x = (u32)((w[i] | 0x20) - 'a') << (11 - ((5 * i) & 7));
        int at = (5 * i) >> 3;
        out[at] |= (u8)(x >> 8);
        if (at + 1 < rec) out[at + 1] |= (u8)x;
    }
}

// Binary search of one table: 0 = absent, else 1 + the tier bit (bit 0 of the last byte).
static int tableLookup(const Table *t, const char *word, int len)
{
    if (!word || len < MIN_LEN || len > MAX_LEN || !t->base[len]) return 0;
    const int rec = t->width[len];
    u8 key[REC_MAX];
    packWord(word, len, key, rec);
    const u8 *base = t->base[len];
    int lo = 0, hi = (int)t->count[len] - 1;
    if (rec == 2 || rec == 3) {
        // Compact 3/4-letter keys retain the short-word integer fast path.
        // Byte loads also work for unaligned packed records on ARM9.
        u32 k=((u32)key[0]<<8)|key[1];
        if(rec==3)k=(k<<8)|key[2];
        while(lo<=hi){
            DICT_PROBE();
            int mid=lo+((hi-lo)>>1);
            const u8 *r=base+(size_t)mid*rec;
            u32 v=((u32)r[0]<<8)|r[1];
            if(rec==3)v=(v<<8)|r[2];
            u32 exact=v&~1u;
            if(exact==k)return 1+(int)(v&1);
            if(exact<k)lo=mid+1;else hi=mid-1;
        }
        return 0;
    }
    if (rec == 4) {
        // Four-byte keys retain the original hot search path.
        u32 k = ((u32)key[0] << 24) | ((u32)key[1] << 16) | ((u32)key[2] << 8) | key[3];
        while (lo <= hi) {
            DICT_PROBE();
            int mid = (lo + hi) >> 1;
            const u8 *r = base + mid * 4;
            u32 v = ((u32)r[0] << 24) | ((u32)r[1] << 16) | ((u32)r[2] << 8) | r[3];
            u32 vc = v & ~1u;
            if (vc == k) return 1 + (int)(v & 1);
            if (vc < k) lo = mid + 1; else hi = mid - 1;
        }
        return 0;
    }
    const int last = rec - 1;
    while (lo <= hi) {
        DICT_PROBE();
        int mid = (lo + hi) >> 1;
        const u8 *r = base + (size_t)mid * rec;
        int cmp = memcmp(r, key, last);
        if (cmp == 0) cmp = (int)(r[last] & 0xFE) - (int)key[last];
        if (cmp == 0) return 1 + (r[last] & 1);
        if (cmp < 0) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

// Only manual selection uses this cache. Bulk hint/dead-board searches
// keep the original lookup path and do not evict the live selection.
static int tableLookupCached(Table *t,const char *word,int len){
    if(!word||len<MIN_LEN||len>MAX_LEN||!t->base[len])return 0;
    unsigned rec=t->width[len];u8 key[REC_MAX];
    packWord(word,len,key,(int)rec);
    if(t->lastLen==len&&!memcmp(t->lastKey,key,rec))return t->lastTier;
    memcpy(t->lastKey,key,rec);t->lastLen=(u8)len;
    t->lastTier=(u8)tableLookup(t,word,len);
    return t->lastTier;
}

// Sample a known packed headword by length and seed. Keep all published
// dictionary indices unchanged and validate the decoded alphabet.
bool dictSampleWord(int len,u32 seed,char out[MAX_WORD+1])
{
    out[0]=0;
    if(len<MIN_LEN||len>MAX_LEN||!dict.base[len]||!dict.count[len])return false;
    unsigned stride=dict.width[len];
    const u8 *p=dict.base[len]+(size_t)(seed%dict.count[len])*stride;
    for(int i=0;i<len;i++){
        unsigned at=(unsigned)(5*i)>>3,shift=(unsigned)(5*i)&7u;
        unsigned window=(unsigned)p[at]<<8;
        if(at+1<stride)window|=p[at+1];
        unsigned ch=(window>>(11-shift))&31u;
        if(ch>=26){out[0]=0;return false;}
        out[i]=(char)('a'+ch);
    }
    out[len]=0;return true;
}

// 0 = not a word, 1 = common, 2 = rare
int dictLookup(const char *word, int len) {
    if (len > MAX_LEN) return longLookup(word, len);
    return tableLookup(&dict, word, len);
}
int dictLookupCached(const char *word,int len){
    if(len>MAX_LEN)return longLookup(word,len);
    return tableLookupCached(&dict,word,len);
}

#ifdef WP_LATIN_GROWTH
// The supplement is an optional immutable NitroFS WPD3 file. Keep the full
// published dictionary in RAM for the existing hot search path. Cache the
// last manual query, one tiny block of adjacent records, and the most
// recently sampled raw record. Never retain a second language's data.
static int extraFd = -1;
static u32 extraOffset[MAX_LEN + 1], extraCount[MAX_LEN + 1];
static char extraKey[MAX_LEN];
static int extraLen, extraResult;
enum { EXTRA_BLOCK=16 };
static u8 extraBlock[EXTRA_BLOCK*REC_MAX],extraSample[REC_MAX];
static u32 extraBlockFirst,extraBlockCount,extraSampleIndex;
static int extraBlockLen,extraSampleLen;
#ifdef WP_EN_FI_GROWTH
static bool extraEnglishTried;
#endif

void dictExtraClose(void)
{
    if (extraFd >= 0) close(extraFd);
    extraFd = -1; extraLen = 0; extraResult = 0;
    extraBlockLen=extraSampleLen=0;extraBlockCount=0;
#ifdef WP_EN_FI_GROWTH
    extraEnglishTried=false;
#endif
}

static bool extraRead(u32 off, u8 *out, size_t count)
{
    if (lseek(extraFd, (off_t)off, SEEK_SET) != (off_t)off) return false;
    while (count) {
        ssize_t n = read(extraFd, out, count);
        if (n <= 0 || (size_t)n > count) return false;
        out += n; count -= (size_t)n;
    }
    return true;
}

// Keep all original exact binary-search comparisons. Fetch a bounded
// group of records only when a requested ordinal is not already resident.
// A sampled key is pinned separately, not trusted as a lookup result:
// malformed or unordered dictionaries do not gain an acceptance shortcut.
static bool extraRecord(int len,u32 index,u8 out[REC_MAX]){
    if(extraFd<0||len<MIN_LEN||len>MAX_LEN||index>=extraCount[len])return false;
    unsigned stride=recLen[len];
    if(extraSampleLen==len&&extraSampleIndex==index){
        memcpy(out,extraSample,stride);return true;
    }
    if(extraBlockLen!=len||index<extraBlockFirst||index-extraBlockFirst>=extraBlockCount){
        u32 first=index&~(u32)(EXTRA_BLOCK-1),count=extraCount[len]-first;
        if(count>EXTRA_BLOCK)count=EXTRA_BLOCK;
        extraBlockLen=0;
        if(!extraRead(extraOffset[len]+first*stride,extraBlock,(size_t)count*stride))return false;
        extraBlockFirst=first;extraBlockCount=count;extraBlockLen=len;
    }
    memcpy(out,extraBlock+(index-extraBlockFirst)*stride,stride);
    return true;
}

static bool extraOpenCount(const char *path,unsigned expected)
{
    dictExtraClose();
    extraFd = open(path, O_RDONLY);
    if (extraFd < 0) return false;
    off_t size = lseek(extraFd, 0, SEEK_END);
    u8 header[76];
    if (size < (off_t)sizeof header || size > 1024 * 1024 ||
        !extraRead(0, header, sizeof header) || memcmp(header, "WPD3", 4)) goto damaged;
    u32 off = sizeof header, words = 0;
    for (int n = MIN_LEN; n <= MAX_LEN; n++) {
        const u8 *q = header + 4 + 4 * (n - MIN_LEN);
        u32 count = q[0] | ((u32)q[1] << 8) | ((u32)q[2] << 16) | ((u32)q[3] << 24);
        if (count > expected - words || count > ((u32)size - off) / recLen[n]) goto damaged;
        extraCount[n] = count; extraOffset[n] = off;
        off += count * recLen[n]; words += count;
    }
    if (off != (u32)size || words != expected) goto damaged;
    return true;
damaged:
    dictExtraClose();
    return false;
}

bool dictExtraOpen(const char *path)
{
    return extraOpenCount(path,100000);
}
static bool extraReady(void){
#ifdef WP_EN_FI_GROWTH
    if(extraFd<0&&longLanguage==LANG_EN&&!extraEnglishTried){
        // Only explicit Full-library manual validation/Hunt calls reach this.
        // Native and historical Daily play never need an English extra file.
#ifdef ARM9
        (void)extraOpenCount("nitro:/lang/en-extra.bin",638);
#else
        (void)extraOpenCount("data/lang/en-extra.bin",638);
#endif
        extraEnglishTried=true;
    }
#endif
    return extraFd>=0;
}
bool dictExtraSampleWord(int len,u32 seed,char out[MAX_WORD+1])
{
    if(!out)return false;
    out[0]=0;
    if(len<MIN_LEN||len>MAX_LEN||!extraReady()||!extraCount[len])return false;
    unsigned stride=recLen[len];
    u32 index=seed%extraCount[len];
    u8 record[REC_MAX];
    if(!extraRecord(len,index,record)){
        dictExtraClose();
#ifdef WP_EN_FI_GROWTH
        extraEnglishTried=true;
#endif
        return false;
    }
    if(!(record[stride-1]&1))return false;
    for(int i=0;i<len;i++){
        unsigned bit=5u*(unsigned)i,at=bit>>3;
        unsigned window=(unsigned)record[at]<<8;
        if(at+1<stride)window|=record[at+1];
        unsigned ch=(window>>(11-(bit&7)))&31u;
        if(ch>=26){out[0]=0;return false;}
        out[i]=(char)('a'+ch);
    }
    out[len]=0;
    memcpy(extraSample,record,stride);
    extraSampleIndex=index;extraSampleLen=len;
    return true;
}

int dictExtraLookup(const char *word, int len)
{
    if (!word || len < MIN_LEN || len > MAX_LEN || !extraReady()) return 0;
    char normalized[MAX_LEN];
    for (int i = 0; i < len; i++) {
        unsigned c = (unsigned char)word[i] | 32u;
        if (c < 'a' || c > 'z') return 0;
        normalized[i] = (char)c;
    }
    if (extraLen == len && !memcmp(extraKey, normalized, (size_t)len)) return extraResult;
    memcpy(extraKey, normalized, (size_t)len); extraLen = len; extraResult = 0;
    int rec = recLen[len];
    u8 key[REC_MAX], record[REC_MAX];
    packWord(normalized, len, key, rec);
    key[rec - 1] |= 1; // new entries must always remain rare
    u32 lo = 0, hi = extraCount[len];
    while (lo < hi) {
        u32 mid = lo + (hi - lo) / 2;
        if (!extraRecord(len,mid,record)) {
            dictExtraClose();
#ifdef WP_EN_FI_GROWTH
            extraEnglishTried=true;
#endif
            return 0;
        }
        int cmp = memcmp(record, key, (size_t)rec);
        if (!cmp) { extraResult = 2; break; }
        if (cmp < 0) lo = mid + 1; else hi = mid;
    }
    return extraResult;
}
#endif

// Does a dictionary word in this inclusive length range begin with prefix?
// The packed records are lexicographically ordered, so a masked binary search
// can prune impossible board paths without a trie, heap allocation or index.
// Both tiers count here; the caller still applies library/spelling rules to a
// completed word. A rare-only prefix can cause extra work, never a false hint.
bool dictHasPrefix(const char *prefix, int len, int minLen, int maxLen)
{
    if (!prefix || len < 1 || len > MAX_LEN) return false;
    if (minLen < MIN_LEN) minLen = MIN_LEN;
    if (minLen < len) minLen = len;
    if (maxLen > MAX_LEN) maxLen = MAX_LEN;
    if (minLen > maxLen) return false;
    for (int i = 0; i < len; i++) {
        unsigned ch = (unsigned char)prefix[i] | 0x20u;
        if (ch < 'a' || ch > 'z') return false;
    }
    u8 key[REC_MAX];
    packWord(prefix, len, key, REC_MAX);
    int whole = (len * 5) >> 3, partial = (len * 5) & 7;
    unsigned mask = partial ? 0xffu << (8 - partial) : 0;
    for (int length = minLen; length <= maxLen; length++) {
        int lo = 0, hi = (int)dict.count[length] - 1;
        const int stride = dict.width?dict.width[length]:recLen[length];
        while (lo <= hi) {
            int mid = lo + ((hi - lo) >> 1);
            const u8 *record = dict.base[length] + (size_t)mid * stride;
            int cmp = memcmp(record, key, (size_t)whole);
            if (!cmp && partial)
                cmp = (int)(record[whole] & mask) - (int)(key[whole] & mask);
            if (!cmp) return true;
            if (cmp < 0) lo = mid + 1;
            else hi = mid - 1;
        }
    }
    return false;
}

// 0 = spelled the same everywhere (or unknown), 1 = American spelling only, 2 = British only
int dictSpelling(const char *word, int len) { return tableLookup(&variants, word, len); }
int dictSpellingCached(const char *word,int len){return tableLookupCached(&variants,word,len);}

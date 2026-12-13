#ifndef WORDPASS_CJK_INTEGRATED_H
#define WORDPASS_CJK_INTEGRATED_H
#include <nds.h>
#include <stdbool.h>
#if defined(WP_21_MAIN)
#define CJ_LOCALE_COUNT 8
#elif defined(WP_20_MAIN)
#define CJ_LOCALE_COUNT 7
#else
#define CJ_LOCALE_COUNT 3
#endif
#define CJ_PICK_Y0 23
#define CJ_PICK_DY (CJ_LOCALE_COUNT>7?21:23)
#define CJ_PICK_HEIGHT (CJ_PICK_DY-2)
const char *cjkLocaleName(int locale);
void cjkProbe(void);
bool cjkAvailable(int locale);
bool cjkEnter(int locale,u32 seed,int dailyDate,bool training,int difficulty,const char *cfg);
extern int cjkDailyRanked; // 0 practice, 1 ranked attempt, 2 result recorded
void cjkLeave(void);
#ifdef WP_NATIVE_HUNT
bool cjkHuntEnter(int locale,unsigned size,u32 seed,bool left,const char *cfg);
// Called only with the matching cache of a persistent lower LCD bank.
struct VsRaster;
void cjkDrawHuntBank(u16 *target,struct VsRaster *cache,bool force);
void cjkHuntTopSignatures(uint32_t sig[4]);
#endif
// Pure frontend cue: consumed once by the shared ARM9 audio engine.
enum { CJ_AUDIO_NONE,CJ_AUDIO_TAP,CJ_AUDIO_UNTAP,CJ_AUDIO_INVALID,CJ_AUDIO_WORD };
typedef struct { unsigned kind,len; u32 points; bool burn; } CjAudioCue;
CjAudioCue cjkTakeAudio(void);
bool cjkInput(u32 down,u32 held,u32 up,const touchPosition *t);
void cjkDraw(u16 *target,bool upper,int y0,int y1);
extern unsigned cjkEpoch;
#endif

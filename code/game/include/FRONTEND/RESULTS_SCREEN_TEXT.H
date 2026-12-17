#ifndef FRONTEND_RESULTS_SCREEN_TEXT_H
#define FRONTEND_RESULTS_SCREEN_TEXT_H
#include "TYPES.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/EFFECTRENDER.H"
/* PAL resources provide a string per selected language. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern const char g_resultsNumberFormat[], g_resultsPercentFormat[];
static inline const char *resultsNumberFormat(void) { return g_resultsNumberFormat; }
static inline const char *resultsPercentFormat(void) { return g_resultsPercentFormat; }
#if __SIZEOF_POINTER__ > 4
static inline char *resultsRankText(s32 rank) { return GUEST_GET(GUEST_GET(g_resultsRankTexts[rank], N64cGuestPtr *)[g_languageIndex], char *); }
#else
#line 11
static inline char *resultsRankText(s32 rank) { return g_resultsRankTexts[rank][g_languageIndex]; }
#endif
#else
extern const char g_resultRowIntFormat[], g_resultRowPercentFormat[];
static inline const char *resultsNumberFormat(void) { return g_resultRowIntFormat; }
static inline const char *resultsPercentFormat(void) { return g_resultRowPercentFormat; }
#if __SIZEOF_POINTER__ > 4
static inline char *resultsRankText(s32 rank) { return GUEST_GET(GUEST_GET(g_resultsRankTexts[rank], N64cGuestPtr *)[0], char *); }
#else
#line 16
static inline char *resultsRankText(s32 rank) { return g_resultsRankTexts[rank][0]; }
#endif
#endif
#endif

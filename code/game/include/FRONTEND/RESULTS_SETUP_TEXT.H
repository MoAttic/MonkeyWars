#ifndef FRONTEND_RESULTS_SETUP_TEXT_H
#define FRONTEND_RESULTS_SETUP_TEXT_H
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
extern void *g_resultUnavailableText, *g_resultFirstHeadingText, *g_resultModeHeadingText, *g_resultTrialModeText, *g_resultChallengeModeText;
static inline char *resultsUnavailable(Shared_Game *game) { return ((char *)(g_resultUnavailableText)); }
static inline char *resultsFirstHeading(void) { return ((char *)(g_resultFirstHeadingText)); }
static inline char *resultsSecondHeading(void) { return ((char *)(g_resultModeHeadingText)); }
static inline char *resultsThirdHeading(void) { return ((char *)(g_resultTrialModeText)); }
static inline char *resultsFourthHeading(void) { return ((char *)(g_resultChallengeModeText)); }
enum { RESULTS_HEADING1=570, RESULTS_HEADING2=571 };
#endif

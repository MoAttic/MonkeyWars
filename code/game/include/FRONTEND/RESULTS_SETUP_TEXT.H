#ifndef FRONTEND_RESULTS_SETUP_TEXT_H
#define FRONTEND_RESULTS_SETUP_TEXT_H
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern ResultsHeadingCharacter g_resultCharacterHeadingTranslations[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultCharacterUnlockTranslations[], g_resultPreviouslyCompletedTranslations[], g_resultCampaignCompleteTranslations[], g_resultTrialsCompleteTranslations[];
#else
#line 7
extern char *g_resultCharacterUnlockTranslations[], *g_resultPreviouslyCompletedTranslations[], *g_resultCampaignCompleteTranslations[], *g_resultTrialsCompleteTranslations[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultUnavailableTranslations[], g_resultFirstHeadingTranslations[], g_resultModeHeadingTranslations[], g_resultTrialModeTranslations[], g_resultChallengeModeTranslations[];
#else
#line 8
extern char *g_resultUnavailableTranslations[], *g_resultFirstHeadingTranslations[], *g_resultModeHeadingTranslations[], *g_resultTrialModeTranslations[], *g_resultChallengeModeTranslations[];
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsUnavailable(Shared_Game *game) { return GUEST_GET(g_resultUnavailableTranslations[game->language], char *); }
#else
#line 9
static inline char *resultsUnavailable(Shared_Game *game) { return g_resultUnavailableTranslations[game->language]; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsFirstHeading(void) { return GUEST_GET(g_resultFirstHeadingTranslations[g_languageIndex], char *); }
#else
#line 10
static inline char *resultsFirstHeading(void) { return g_resultFirstHeadingTranslations[g_languageIndex]; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsSecondHeading(void) { return GUEST_GET(g_resultModeHeadingTranslations[g_languageIndex], char *); }
#else
#line 11
static inline char *resultsSecondHeading(void) { return g_resultModeHeadingTranslations[g_languageIndex]; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsThirdHeading(void) { return GUEST_GET(g_resultTrialModeTranslations[g_languageIndex], char *); }
#else
#line 12
static inline char *resultsThirdHeading(void) { return g_resultTrialModeTranslations[g_languageIndex]; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsFourthHeading(void) { return GUEST_GET(g_resultChallengeModeTranslations[g_languageIndex], char *); }
#else
#line 13
static inline char *resultsFourthHeading(void) { return g_resultChallengeModeTranslations[g_languageIndex]; }
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultUnavailableText, g_resultFirstHeadingText, g_resultModeHeadingText, g_resultTrialModeText, g_resultChallengeModeText;
#else
#line 15
extern char *g_resultUnavailableText, *g_resultFirstHeadingText, *g_resultModeHeadingText, *g_resultTrialModeText, *g_resultChallengeModeText;
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsUnavailable(Shared_Game *game) { return GUEST_GET(g_resultUnavailableText, char *); }
#else
#line 16
static inline char *resultsUnavailable(Shared_Game *game) { return g_resultUnavailableText; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsFirstHeading(void) { return GUEST_GET(g_resultFirstHeadingText, char *); }
#else
#line 17
static inline char *resultsFirstHeading(void) { return g_resultFirstHeadingText; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsSecondHeading(void) { return GUEST_GET(g_resultModeHeadingText, char *); }
#else
#line 18
static inline char *resultsSecondHeading(void) { return g_resultModeHeadingText; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsThirdHeading(void) { return GUEST_GET(g_resultTrialModeText, char *); }
#else
#line 19
static inline char *resultsThirdHeading(void) { return g_resultTrialModeText; }
#endif
#if __SIZEOF_POINTER__ > 4
static inline char *resultsFourthHeading(void) { return GUEST_GET(g_resultChallengeModeText, char *); }
#else
#line 20
static inline char *resultsFourthHeading(void) { return g_resultChallengeModeText; }
#endif
#endif
#if defined(VERSION_DE)
enum { RESULTS_HEADING1=567, RESULTS_HEADING2=566 };
#elif defined(VERSION_EU_X)
enum { RESULTS_HEADING1=575, RESULTS_HEADING2=576 };
#else
enum { RESULTS_HEADING1=570, RESULTS_HEADING2=571 };
#endif
#endif

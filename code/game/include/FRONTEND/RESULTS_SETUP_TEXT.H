#ifndef FRONTEND_RESULTS_SETUP_TEXT_H
#define FRONTEND_RESULTS_SETUP_TEXT_H
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern ResultsHeadingCharacter g_resultCharacterHeadingTranslations[];
extern void *g_resultCharacterUnlockTranslations[], *g_resultPreviouslyCompletedTranslations[], *g_resultCampaignCompleteTranslations[], *g_resultTrialsCompleteTranslations[];
extern void *g_resultUnavailableTranslations[], *g_resultFirstHeadingTranslations[], *g_resultModeHeadingTranslations[], *g_resultTrialModeTranslations[], *g_resultChallengeModeTranslations[];
static inline char *resultsUnavailable(Shared_Game *game) { return ((char *)(g_resultUnavailableTranslations[game->language])); }
static inline char *resultsFirstHeading(void) { return ((char *)(g_resultFirstHeadingTranslations[g_languageIndex])); }
static inline char *resultsSecondHeading(void) { return ((char *)(g_resultModeHeadingTranslations[g_languageIndex])); }
static inline char *resultsThirdHeading(void) { return ((char *)(g_resultTrialModeTranslations[g_languageIndex])); }
static inline char *resultsFourthHeading(void) { return ((char *)(g_resultChallengeModeTranslations[g_languageIndex])); }
#else
extern void *g_resultUnavailableText, *g_resultFirstHeadingText, *g_resultModeHeadingText, *g_resultTrialModeText, *g_resultChallengeModeText;
static inline char *resultsUnavailable(Shared_Game *game) { return ((char *)(g_resultUnavailableText)); }
static inline char *resultsFirstHeading(void) { return ((char *)(g_resultFirstHeadingText)); }
static inline char *resultsSecondHeading(void) { return ((char *)(g_resultModeHeadingText)); }
static inline char *resultsThirdHeading(void) { return ((char *)(g_resultTrialModeText)); }
static inline char *resultsFourthHeading(void) { return ((char *)(g_resultChallengeModeText)); }
#endif
#if defined(VERSION_DE)
enum { RESULTS_HEADING1=567, RESULTS_HEADING2=566 };
#elif defined(VERSION_EU_X)
enum { RESULTS_HEADING1=575, RESULTS_HEADING2=576 };
#else
enum { RESULTS_HEADING1=570, RESULTS_HEADING2=571 };
#endif
#endif

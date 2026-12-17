#ifndef FRONTEND_GAME_OPTIONS_LABELS_H
#define FRONTEND_GAME_OPTIONS_LABELS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#if defined(VERSION_DE)
enum { OPTIONS_HAS_FIRST_LIST = 0, OPTIONS_RESOURCE_SHIFT = 4 };
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListPrimaryLabels, g_optionsSecondListSecondaryLabels, g_optionsSecondListTertiaryLabels;
#else
#line 7
extern char *g_optionsSecondListPrimaryLabels, *g_optionsSecondListSecondaryLabels, *g_optionsSecondListTertiaryLabels;
#endif
#else
enum { OPTIONS_HAS_FIRST_LIST = 1, OPTIONS_RESOURCE_SHIFT = 0 };
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsFirstListPrimaryLabel, g_optionsFirstListSecondaryLabel, g_optionsResolutionFirstChoiceLabels, g_optionsResolutionSecondChoiceLabels, g_optionsResolutionThirdChoiceLabels;
#else
#line 10
extern char *g_optionsFirstListPrimaryLabel, *g_optionsFirstListSecondaryLabel, *g_optionsResolutionFirstChoiceLabels, *g_optionsResolutionSecondChoiceLabels, *g_optionsResolutionThirdChoiceLabels;
#endif
#endif
static inline char *gameOptionsLabel(s32 index) {
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
switch (index) { case 3: return GUEST_GET(g_optionsSecondListPrimaryLabels, char *); case 4: return GUEST_GET(g_optionsSecondListSecondaryLabels, char *); case 5: return GUEST_GET(g_optionsSecondListTertiaryLabels, char *); }
#else
#line 14
switch (index) { case 3: return g_optionsSecondListPrimaryLabels; case 4: return g_optionsSecondListSecondaryLabels; case 5: return g_optionsSecondListTertiaryLabels; }
#endif
#else
#if __SIZEOF_POINTER__ > 4
switch (index) { case 0: return GUEST_PTR(g_toggleListClearLabel[0], char *); case 1: return GUEST_GET(g_optionsFirstListPrimaryLabel, char *); case 2: return GUEST_GET(g_optionsFirstListSecondaryLabel, char *); case 3: return GUEST_GET(g_optionsResolutionFirstChoiceLabels, char *); case 4: return GUEST_GET(g_optionsResolutionSecondChoiceLabels, char *); case 5: return GUEST_GET(g_optionsResolutionThirdChoiceLabels, char *); }
#else
#line 16
switch (index) { case 0: return (char *)g_toggleListClearLabel[0]; case 1: return g_optionsFirstListPrimaryLabel; case 2: return g_optionsFirstListSecondaryLabel; case 3: return g_optionsResolutionFirstChoiceLabels; case 4: return g_optionsResolutionSecondChoiceLabels; case 5: return g_optionsResolutionThirdChoiceLabels; }
#endif
#line 17
#endif
return 0;
}
#endif

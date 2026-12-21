#ifndef FRONTEND_GAME_OPTIONS_LABELS_H
#define FRONTEND_GAME_OPTIONS_LABELS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#if defined(VERSION_DE)
enum { OPTIONS_HAS_FIRST_LIST = 0, OPTIONS_RESOURCE_SHIFT = 4 };
extern void *g_optionsSecondListPrimaryLabels, *g_optionsSecondListSecondaryLabels, *g_optionsSecondListTertiaryLabels;
#else
enum { OPTIONS_HAS_FIRST_LIST = 1, OPTIONS_RESOURCE_SHIFT = 0 };
extern void *g_optionsFirstListPrimaryLabel, *g_optionsFirstListSecondaryLabel, *g_optionsResolutionFirstChoiceLabels, *g_optionsResolutionSecondChoiceLabels, *g_optionsResolutionThirdChoiceLabels;
#endif
static inline char *gameOptionsLabel(s32 index) {
#if defined(VERSION_DE)
switch (index) { case 3: return ((char *)(g_optionsSecondListPrimaryLabels)); case 4: return ((char *)(g_optionsSecondListSecondaryLabels)); case 5: return ((char *)(g_optionsSecondListTertiaryLabels)); }
#else
switch (index) { case 0: return ((char *)(g_toggleListClearLabel[0])); case 1: return ((char *)(g_optionsFirstListPrimaryLabel)); case 2: return ((char *)(g_optionsFirstListSecondaryLabel)); case 3: return ((char *)(g_optionsResolutionFirstChoiceLabels)); case 4: return ((char *)(g_optionsResolutionSecondChoiceLabels)); case 5: return ((char *)(g_optionsResolutionThirdChoiceLabels)); }
#line 17
#endif
return 0;
}
#endif

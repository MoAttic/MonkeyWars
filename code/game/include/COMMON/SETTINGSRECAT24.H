#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SETTINGSRECAT24_H
#define COMMON_SETTINGSRECAT24_H
#include "TYPES.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void ScenarioSetup_HideResultCatalogueWidgets(void);

struct StateFrontendUpdatePlayerCountScreen;
struct StateFrontendUpdatePlayerCountScreen {
    void *menu;
#line 53
    void *list;
#line 55
    s32 delay;
    s32 target;
};

struct IntPair;


extern void Frontend_ContinueCupOrOpenResults(void);

struct ResourceBank;
typedef struct ResourceBank ResourceBank;

struct ResourceBank;
struct ResourceBank {
    u16 ids[20];
};

extern void Frontend_AwardResultAchievements(s32 awarded[][2]);



extern void Frontend_OpenControllerModeResults(void);


extern void Frontend_HideResultBadgeGroup(s32 rootWidgetId);


extern s32 Frontend_GetMatchEndReason(void);



extern void Frontend_InitMatchResultsMenu(void);

/* Results-screen group identifiers from each native menu resource set. */
enum { RESULTS_RANK_GROUP = 617, RESULTS_SECONDARY_GROUP = 622, RESULTS_MENU_SHIFT=0, RESULTS_RIGHT_ITEM=615 };
#if defined(__has_include)
#endif
#endif

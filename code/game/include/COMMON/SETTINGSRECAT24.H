#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SETTINGSRECAT24_H
#define COMMON_SETTINGSRECAT24_H
#include "TYPES.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void ScenarioSetup_HideResultCatalogueWidgets(void);


extern void Frontend_AwardResultMilestones(void);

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

struct MatchScoreScreen;
typedef struct MatchScoreScreen MatchScoreScreen;
typedef struct MatchScoreScreen MatchScoreScreenView;


struct ResourceBank;
typedef struct ResourceBank ResourceBank;

struct ResourceBank;
struct ResourceBank {
    u16 ids[20];
};


struct MatchScoreScreen {
    s32 transition[7];
    s32 active;
    char pad20[0xC0];
    void *window;
#line 85
    s32 buttonAddress;
    s32 first, count;
    union { s32 players[8]; void * data; }; /* data is a guest word on 64 bit */
    s32 icons[8][2];
    char killText[4][25], scoreText[4][25], ratioText[4][25], valueText[4][25];
    char name[64];
    s32 phase, mode, dirty, selection;
};




extern void Frontend_AwardResultAchievements(void);



extern void Frontend_OpenControllerModeResults(void);


extern void Frontend_HideResultBadgeGroup(s32 rootWidgetId);


extern s32 Frontend_GetMatchEndReason(void);



extern void Frontend_InitMatchResultsMenu(void);

/* Results-screen group identifiers from each native menu resource set. */
enum { RESULTS_RANK_GROUP = 617, RESULTS_SECONDARY_GROUP = 622, RESULTS_MENU_SHIFT=0, RESULTS_RIGHT_ITEM=615 };
#if defined(__has_include)
#endif
#endif

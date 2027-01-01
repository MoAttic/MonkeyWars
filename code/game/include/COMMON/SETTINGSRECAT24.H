#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SETTINGSRECAT24_H
#define COMMON_SETTINGSRECAT24_H
#include "TYPES.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/ITEMRECAT20V1.H"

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


/** Starts the finished match again: the same arena, mode, fighters and rules. */
extern void Frontend_ReplayMatch(void);
/** Starts the next Quickmatch after one, else the next arena of the rotation, which must have one. */
extern void Frontend_StartNextMatch(void);

struct ResourceBank;
typedef struct ResourceBank ResourceBank;

struct ResourceBank;
struct ResourceBank {
    u16 ids[20];
};

extern void Frontend_AwardResultAchievements(s32 awarded[][2]);


extern void Frontend_OpenControllerModeResults(void);


extern s32 Frontend_GetMatchEndReason(void);


extern void Frontend_InitMatchResultsMenu(void);

/* Results-screen group identifiers from each native menu resource set. */
enum { RESULTS_RANK_GROUP = 617, RESULTS_SECONDARY_GROUP = 622, RESULTS_MENU_SHIFT=0, RESULTS_RIGHT_ITEM=615 };
#if defined(__has_include)
#endif
#endif

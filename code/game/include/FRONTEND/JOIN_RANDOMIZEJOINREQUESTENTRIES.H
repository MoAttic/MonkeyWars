#include "PORT/STORAGE_VIEW.H"
#ifndef FRONTEND_JOIN_RANDOMIZEJOINREQUESTENTRIES_H
#define FRONTEND_JOIN_RANDOMIZEJOINREQUESTENTRIES_H
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/REQUESTRECAT10.H"
extern unsigned int g_rewardScoreBudgets[25];
#define g_rewardScoreBudgets STORAGE_VIEW(g_rewardScoreBudgets, s32 [])
extern unsigned int g_rewardItemTiers[102];
#define g_rewardItemTiers STORAGE_VIEW(g_rewardItemTiers, struct IntPair [][17])
extern struct PlayerJoinRequestEntry g_joinRequestEntries[3];
extern void Join_RandomizeJoinRequestEntries(s32, s32);
#endif

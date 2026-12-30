#ifndef FRONTEND_SETUP_CUP_H
#define FRONTEND_SETUP_CUP_H
#include "TYPES.H"

int ScenarioSetup_CategoryToList(int category);
int ScenarioSetup_GetCategoryEntryCount(int index);
s32 ScenarioSetup_IsCupComplete(void);
s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
void ScenarioSetup_SetCupCategory(s32 value);
void ScenarioSetup_SetCupStageCount(s32 value);
s32 ScenarioSetup_StartRandomCupStage(void);
#endif

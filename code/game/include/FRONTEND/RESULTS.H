#include "PORT/STORAGE_VIEW.H"
#ifndef FRONTEND_RESULTS_H
#define FRONTEND_RESULTS_H
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern unsigned int g_arenaCompatibilityTable[192];
#define g_arenaCompatibilityTable STORAGE_VIEW(g_arenaCompatibilityTable, struct Pair [])
extern char g_resultsBestTimeFormatEuro[];
extern char g_resultsBestTimePlaceholderEuro[];
extern s32 Results_IsUnlockLinked(s32 a, s32 b);
#endif

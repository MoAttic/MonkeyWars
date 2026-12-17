#include "PORT/STORAGE_VIEW.H"
#ifndef WEAPONS_BARREL_SPAWNFLAGGEDEFFECTS_H
#define WEAPONS_BARREL_SPAWNFLAGGEDEFFECTS_H
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern const float g_barrelFlaggedEffectRandomRanges[4];
#define g_barrelFlaggedEffectRandomRanges STORAGE_VIEW(g_barrelFlaggedEffectRandomRanges, f32)
#endif

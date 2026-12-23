#ifndef COMMON_RENDERSETTINGS_H
#define COMMON_RENDERSETTINGS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
/* The session's render settings: Ovlgame_InitializeRenderDirection normalises the light direction and sets ready. */
typedef struct RenderSettings {
    s32 lockFlag;
    CVector3 direction;
    s32 ready;
} RenderSettings;
#if defined(__has_include)
#endif
#endif

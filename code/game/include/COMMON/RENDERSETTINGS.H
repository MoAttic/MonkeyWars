#ifndef COMMON_RENDERSETTINGS_H
#define COMMON_RENDERSETTINGS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
/* The session's render settings at +0x26D8C: Ovlgame_InitializeRenderDirection normalises the light direction and sets ready. */
typedef struct RenderSettings {
    s32 lockFlag;
    u8 reserved4[0x10];
    CVector3 direction; /* +0x14 */
    s32 ready; /* +0x20 */
} RenderSettings;
#if defined(__has_include)
#endif
#endif

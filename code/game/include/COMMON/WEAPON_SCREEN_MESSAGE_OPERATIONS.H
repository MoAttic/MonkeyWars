#ifndef COMMON_WEAPON_SCREEN_MESSAGE_OPERATIONS_H
#define COMMON_WEAPON_SCREEN_MESSAGE_OPERATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"


extern float g_frameElapsedTime;

#include "COMMON/MENU_UI_PROVIDERS.H"

extern s32 g_resultExitPending;
extern s32 Tsmos_IsFrontendActive(void);
extern void Onscrn_SetupSpriteMode(s32);
extern void Onscrn_SetSpriteEnvColor(s32 red, s32 green, s32 blue, s32 alpha);
extern void Playerai_DrawProjectedAimIcon(void *, CVector3 *, s32, f32, f32, f32);
#endif

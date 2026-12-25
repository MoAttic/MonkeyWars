#ifndef COMMON_WEAPON_SCREEN_MESSAGE_OPERATIONS_H
#define COMMON_WEAPON_SCREEN_MESSAGE_OPERATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"


extern float g_frameElapsedTime;

#include "COMMON/MENU_UI_PROVIDERS.H"

struct GameplayCamera;
extern void Playerai_DrawProjectedAimIcon(struct GameplayCamera *, CVector3 *, s32, f32, f32, f32);
#endif

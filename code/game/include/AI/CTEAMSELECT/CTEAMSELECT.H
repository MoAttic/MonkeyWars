#ifndef AI_CTEAMSELECT_CTEAMSELECT_H
#define AI_CTEAMSELECT_CTEAMSELECT_H
#include "TYPES.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "MENU/TEAMMENU.H"
#include "COMMON/SHAREDPLAYER.H"

void TeamSelect_DrawWeaponIcons(CBarrel *menu, Item *items, s32 count, SharedPlayer *player);
void TeamSelect_DrawWeaponWheelSprites(CBarrel *menu, void *unusedView, SharedPlayer *player);
s32 TeamSelect_GetEightWayStickSlot(SharedPlayer *player);
void TeamSelect_UpdateDraftPanel(CBarrel *state, SharedPlayer *player, s32 unused2);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_CONTROLLER_MENU_OPERATIONS_H
#define COMMON_CONTROLLER_MENU_OPERATIONS_H
#include "COMMON/ACTORRECAT260.H"
#include "COMMON/MENU_ITEM_METRICS.H"
void Player_ConfigureAndProbeControllerPak(MenuBuildState *menu);
void Player_ConfigureControllerPakMenu(MenuBuildState *menu);
void Player_MenuFlagsNoOp(void);
MenuListCallback Player_ConfigurePlayerMenuFlags;
MenuEntryConfirmCallback Player_RespawnItemPlayer;
int Player_ResumePlayerFromMenu(int unused, MenuBuildState *menu);
MenuEntryDrawCallback Player_DrawPulsingMenuSprite;
MenuEntryUpdateCallback Player_FormatPlayerPartnerStatus;
s32 Player_SetNestedItemFlag(void *unused, MenuBuildState *menu);
MenuHoldCallback Player_UpdatePlayerRespawnDelay;
#endif

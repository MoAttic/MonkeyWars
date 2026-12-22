/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_CONTROLLER_MENU_OPERATIONS_H
#define COMMON_CONTROLLER_MENU_OPERATIONS_H
#include "COMMON/ACTORRECAT260.H"
#include "COMMON/MENU_ITEM_METRICS.H"
void Player_ConfigureAndProbeControllerPak(MenuBuildState *menu);
void Player_ConfigureControllerPakMenu(MenuBuildState *menu);
void Player_MenuFlagsNoOp(void);
void Player_ConfigurePlayerMenuFlags(MenuBuildState *menu);
void Player_SetFragTagItemFlag(struct MenuPromptKindView *record);
s32 Player_RespawnItemPlayer(void *unused, MenuBuildState *menu);
int Player_ResumePlayerFromMenu(int unused, MenuBuildState *menu);
void Player_DrawPulsingMenuSprite(MenuBuildEntry *sprite, CItemInfo *caption,
                                 void *event, MenuBuildState *style);
s32 Player_SetNestedItemFlag(void *unused, MenuBuildState *menu);
s32 Player_UpdatePlayerRespawnDelay(MenuBuildState *menu);
#endif

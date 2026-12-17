/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_CONTROLLER_MENU_OPERATIONS_H
#define COMMON_CONTROLLER_MENU_OPERATIONS_H
#include "COMMON/ACTORRECAT260.H"
#include "COMMON/MENU_ITEM_METRICS.H"
void Player_ConfigureAndProbeControllerPak(ControllerPakMenuContext *menu);
void Player_ConfigureControllerPakMenu(ControllerPakMenuContext *menu);
void Player_MenuFlagsNoOp(void);
void Player_ConfigurePlayerMenuFlags(PlayerMenuFlagContext *player);
void Player_SetFragTagItemFlag(struct MenuPromptKindView *record);
s32 Player_RespawnItemPlayer(void *unused, PlayerRespawnMenuContext *menu);
int Player_ResumePlayerFromMenu(int unused, PlayerMenuResumeContext *player);
void Player_DrawPulsingMenuSprite(PulsingMenuSpriteView *sprite, CItemInfo *caption,
                                 s32 event, MenuStyle *style);
s32 Player_SetNestedItemFlag(void *unused, struct NestedPlayerMenuFlagContext *root);
s32 Player_UpdatePlayerRespawnDelay(PlayerRespawnMenuContext *menu);
#endif

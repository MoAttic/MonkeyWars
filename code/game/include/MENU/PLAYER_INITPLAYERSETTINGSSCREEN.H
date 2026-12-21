#ifndef MENU_PLAYER_INITPLAYERSETTINGSSCREEN_H
#define MENU_PLAYER_INITPLAYERSETTINGSSCREEN_H
#include "COMMON/MENULISTSCREEN.H"
s32 Player_InitPlayerSettingsScreen(void *root);
extern void Player_StorePlayerSettingsEntry(s32);

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7D ((u8 *)(ProfileStorage() + 0x18a))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte79 ((u8 *)(ProfileStorage() + 0x18b))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7A ((u8 *)(ProfileStorage() + 0x18c))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte82 ((u8 *)(ProfileStorage() + 0x18d))

void Player_SelectPlayerSettingsEntry(s32);
#endif

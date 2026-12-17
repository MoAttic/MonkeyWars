#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LONE_WEAPON_LOCKED_NOTICE_TEXT_H
#define COMMON_LONE_WEAPON_LOCKED_NOTICE_TEXT_H
#include "TYPES.H"
extern int g_weaponLockedNoticeText;
#define g_weaponLockedNoticeText STORAGE_VIEW(g_weaponLockedNoticeText, s32 [])
#endif

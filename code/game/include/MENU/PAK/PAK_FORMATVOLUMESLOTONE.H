#ifndef MENU_PAK_PAK_FORMATVOLUMESLOTONE_H
#define MENU_PAK_PAK_FORMATVOLUMESLOTONE_H
#include "COMMON/MENURECAT20V1.H"
extern s32 Pak_FormatVolumeSlotOne(struct Field *field);
#include "COMMON/SHARED_GAMESLOT.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneValueLabel[];
#else
#line 7
extern char *g_volumeOneValueLabel[];
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeOneValueLabel;
#else
#line 9
extern char *g_volumeOneValueLabel;
#endif
#endif
#endif

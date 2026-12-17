#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_PLAYERPROFILES_H
#define COMMON_PLAYERPROFILES_H
#include "COMMON/SHAREDPLAYER.H"
/* The four player profile records (0x190 bytes each): name, achievements, per-level times and flags. */
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, Profile [4])
#endif

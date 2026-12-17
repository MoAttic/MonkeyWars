#include "include_asm.h"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_player_name_buffers_us_rev1.c */
extern char g_multiplayerSavedPlayerNames[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_PlayerNameBuffersWords1[4] = {
    { 0x800E63CCu }, { 0x800E63E4u }, { 0x800E63FCu }, { 0x800E6414u },
};
#else
#line 6
void *g_PlayerNameBuffersWords1[4] = {
    g_multiplayerSavedPlayerNames, (void *)(g_multiplayerSavedPlayerNames + 24), (void *)(g_multiplayerSavedPlayerNames + 48), (void *)(g_multiplayerSavedPlayerNames + 72),
};
#endif
#endif

#if defined(VERSION_US_REV1)
unsigned short k_DebugMenuRetainedStorageEncodedHalfwords[1] = {
    0x6F73,
};
#endif

#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_GAMEPLAY_SOUND_TABLE_H
#define COMMON_GAMEPLAY_SOUND_TABLE_H
#include "TYPES.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#if __SIZEOF_POINTER__ > 4
typedef struct GameplaySoundEntry { N64cGuestPtr sound; s32 hook; } GameplaySoundEntry;
#else
#line 5
typedef struct GameplaySoundEntry { s32 *sound; s32 hook; } GameplaySoundEntry;
#endif
#line 6
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern GameplaySoundEntry g_gameplayEventMessageTable[];
extern f32 g_gameplaySoundTable, g_triggerSoundWeightEu;
#else
extern GameplaySoundEntry g_gameplaySoundTable[];
extern f32 k_gameplaySoundWeight_de, k_triggerSoundWeight_de;
#endif
#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define gameplaySoundValue(index) (GUEST_GET(g_gameplayEventMessageTable[index].sound, s32 *)[g_frontendScreenStatus.settings.language])
#else
#define gameplaySoundValue(index) (*GUEST_GET(g_gameplaySoundTable[index].sound, s32 *))
#endif
#else
#line 13
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define gameplaySoundValue(index) (g_gameplayEventMessageTable[index].sound[g_frontendScreenStatus.settings.language])
#else
#define gameplaySoundValue(index) (*g_gameplaySoundTable[index].sound)
#endif
#endif
#line 18
static inline s32 gameplaySoundHook(s32 index) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return g_gameplayEventMessageTable[index].hook;
#else
    return g_gameplaySoundTable[index].hook;
#endif
}
static inline f32 gameplaySoundWeight(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return g_gameplaySoundTable;
#else
    return k_gameplaySoundWeight_de;
#endif
}
static inline f32 triggerSoundWeight(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return g_triggerSoundWeightEu;
#else
    return k_triggerSoundWeight_de;
#endif
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_GAMEPLAY_SOUND_TABLE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_GAMEPLAY_SOUND_TABLE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

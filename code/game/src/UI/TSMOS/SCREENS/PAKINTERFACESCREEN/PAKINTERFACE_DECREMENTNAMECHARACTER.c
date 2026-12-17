#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"

extern void *SmpOverlay_GetSlotValue(void *, s32);

/* Steps the selected name character of an entry back by one, wrapping below the printable range to 'Z'. */
void PAKInterface_DecrementNameCharacter(s32 player) {
    u8 value;

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->selected[player] = 0;
#else
#line 11
    g_pakProfileScreenState->selected[player] = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player);
#else
#line 12
    SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player);
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameCursor].available == 0) {
#else
#line 13
    if (g_pakProfileScreenState->players[player].name[g_pakProfileScreenState->players[player].nameCursor].available == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameCursor].available = 65;
#else
#line 14
        g_pakProfileScreenState->players[player].name[g_pakProfileScreenState->players[player].nameCursor].available = 65;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    value = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameCursor].available;
#else
#line 16
    value = g_pakProfileScreenState->players[player].name[g_pakProfileScreenState->players[player].nameCursor].available;
#endif
    value--;
    if (value < 32) {
        value = 90;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameCursor].available = value;
#else
#line 21
    g_pakProfileScreenState->players[player].name[g_pakProfileScreenState->players[player].nameCursor].available = value;
#endif
}

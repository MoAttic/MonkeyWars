#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_FINDEMPTYPLAYERLINK.H"
#include "FRONTEND/PAKINTERFACE_ADDPLAYERPROFILELINK.H"

/* Takes a free slot from PAKInterface_FindEmptyPlayerLink and fills it with two values, marking it set, as
   Frontend_SetPlayerProfileLink does for an index; returns one, or zero when no slot is free. */






s32 PAKInterface_AddPlayerProfileLink(s32 first, s32 second) {
    s32 result = 0;
    s32 index = PAKInterface_FindEmptyPlayerLink();
    s32 taken;

    if (index >= 0) {
        taken = 1;
        result = taken;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[index].player = first;
#else
#line 23
        g_pakProfileScreenState->links[index].player = first;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[index].entry = second;
#else
#line 24
        g_pakProfileScreenState->links[index].entry = second;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[index].state = result;
#else
#line 25
        g_pakProfileScreenState->links[index].state = result;
#endif
    }
    taken = result;
    return taken;
}

#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"

extern void *SmpOverlay_GetSlotValue(void *, s32);

enum { NAME_FIRST_CHARACTER = 32, NAME_LAST_CHARACTER = 90, NAME_DEFAULT_CHARACTER = 65 };

/* Steps the selected name character back by one, wrapping below the printable range to 'Z'. An empty character starts
   from A. */
void PAKInterface_DecrementNameCharacter(s32 player) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    struct PakProfilePanelState *panel = &menu->players[player];
    __typeof__(panel->name[0].available) *character = &panel->name[panel->nameCursor].available;
    u8 value;

    menu->selected[player] = 0;
    SmpOverlay_GetSlotValue(GUEST_PTR(menu->root, void *), player);
    if (*character == 0) {
        *character = NAME_DEFAULT_CHARACTER;
    }
    value = *character;
    value--;
    if (value < NAME_FIRST_CHARACTER) {
        value = NAME_LAST_CHARACTER;
    }
    *character = value;
}

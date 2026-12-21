#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"

extern void *SmpOverlay_GetSlotValue(void *, s32);

enum { NAME_FIRST_CHARACTER = 32, NAME_PAST_LAST_CHARACTER = 91, NAME_DEFAULT_CHARACTER = 65 };

/* Advances the selected name character, wrapping past Z to a space. An empty character starts from A. */
void PAKInterface_IncrementNameCharacter(s32 player) {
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
    value++;
    if (value >= NAME_PAST_LAST_CHARACTER) {
        value = NAME_FIRST_CHARACTER;
    }
    *character = value;
}

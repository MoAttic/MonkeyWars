#include "MENU/TEAMMENU.H"
#include "MENU/SHARED_MENUITEMRECORD.H"

void Cteamselect_InitTeamChoices(TeamMenu *menu) {
    s32 i;
    f32 scale = g_teamWheelChoiceScale;
    f32 value = g_teamWheelInitialSlotScale;

    menu->cursor = -1;
    for (i = 0; i < 4; i++) {
        menu->slots[i].team = i;
        menu->slots[i].unused = 1; /* read as the enabled word of the slot */
        menu->slots[i].unused2 = 0; /* the image word of the slot */
        menu->slots[i].scale = value;
        menu->slots[i].angle = i * scale;
    }
}

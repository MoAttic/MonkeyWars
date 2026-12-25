#include "MENU/TEAMMENU.H"
#include "MENU/SHARED_MENUITEMRECORD.H"

void Cteamselect_InitTeamChoices(TeamMenu *menu) {
    s32 i;
    f32 scale = g_teamWheelChoiceScale;
    f32 value = g_teamWheelInitialSlotScale;

    menu->cursor = -1;
    for (i = 0; i < 4; i++) {
        menu->slots[i].team = i;
        menu->slots[i].enabled = 1;
        menu->slots[i].image = 0;
        menu->slots[i].scale = value;
        menu->slots[i].angle = (f32)i * scale;
    }
}

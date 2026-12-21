#include "COMMON/VECTOR4F.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "MENU/TEAM/PLAYER_RESETPLAYERFORROUND_DATA.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"

/* 80217388_10.CPP */
/** Reset the team menu: closed, no cursor or hover, and its four team slots fanned 30 degrees apart. */
void TeamSelect_ResetTeamWheel(TeamMenu *menu) {
    s32 i;

    menu->state = 0;
    menu->unused = 0;
    menu->open = 0;
    menu->reset = 0;
    menu->spin = 0;
    menu->cursor = -1;
    menu->count = 4;
    menu->hover = -1;
    for (i = 0; i < 4; i++) {
        menu->slots[i].angle = -(i * g_teamWheelResetAngleStep);
        menu->slots[i].unused2 = 0;
        menu->slots[i].scale = g_teamWheelInitialSlotScale;
    }
}

/* 80217388_11.CPP */
extern void Cteamselect_DrawTeamWheel(void *menu, int unused1, void *player);

/* The team wheel is one overlay centred on the crosshair: its four icons and the Select Team caption between them.
   It declares no HUD anchor, so the widescreen HUD keeps it in the frame with the layout the original game gives it. */
void TeamSelect_DrawTeamWheelSprites(void *menu, void *unused1, void *player) {
    Cteamselect_DrawTeamWheel(((void *)(uintptr_t)(menu)), ((uintptr_t)(unused1)), ((void *)(uintptr_t)(player)));
}

/** Reset a record and mark its word at offset 0x6C as invalid. */
void TeamSelect_CloseTeamWheel(void *record) {
    TeamMenu *menu = record;
    menu->state = 0;
    menu->unused = 0;
    menu->cursor = -1;
    menu->open = 0;
}

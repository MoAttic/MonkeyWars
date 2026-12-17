#include "COMMON/VECTOR4F.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "MENU/TEAM/PLAYER_RESETPLAYERFORROUND_DATA.H"
#include "gbi.h"
#include "COMMON/GFX.H"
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
#if __SIZEOF_POINTER__ > 4
extern void Cteamselect_DrawTeamWheel(void *menu, int unused1, void *player);
#else
extern void Cteamselect_DrawTeamWheel(void *menu, s32 unused1, void *player);
#endif

/* The team wheel is one overlay centred on the crosshair: its four icons and the Select Team caption between them.
   It declares no HUD anchor, so the widescreen HUD keeps it in the frame with the layout the original game gives it. */
#if __SIZEOF_POINTER__ > 4
void TeamSelect_DrawTeamWheelSprites(void *menu, void *unused1, void *player) {
#else
void TeamSelect_DrawTeamWheelSprites(s32 menu, s32 unused1, s32 player) {
#endif
    Gfx *cmd;

    Onscrn_SetupSpriteMode(0xFF);
#if __SIZEOF_POINTER__ > 4
    gDPSetTextureFilter(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TF_BILERP);
#else
#line 38
    gDPSetTextureFilter(g_displayListCursor++, G_TF_BILERP);
#endif
    Cteamselect_DrawTeamWheel(GUEST_PTR(menu, void *), GUEST_WORD(int, unused1), GUEST_PTR(player, void *));
}

/** Reset a record and mark its word at offset 0x6C as invalid. */
void TeamSelect_CloseTeamWheel(void *record) {
    TeamMenu *menu = record;
    menu->state = 0;
    menu->unused = 0;
    menu->cursor = -1;
    menu->open = 0;
}

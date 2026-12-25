#include "COMMON/LEVEL_ACTOR.H"
#include <stdint.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/OBJECT1C8.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/ITEMS/PLAYER_OPENPLAYERDIALOG.H"
#include "COMMON/GAME_SESSION.H"

/* Loads the owner at offset 0x1C of the second argument into g_playerViewRenderContext through Player_GetPlayerIndexDe,
   and hands the owner, its word at 0x698 and a zero with the resource
   g_playerMenuDialogRomResource to Menu_OpenDialog for the block 0x5DC bytes into &g_gameSession.menu[0]. Returns one. */




extern void Player_GetPlayerIndex(void *, SharedPlayer *);
extern void Menu_OpenDialog(void *, void *, intptr_t, intptr_t, intptr_t);

s32 Player_OpenPlayerDialog(void *unused, MenuBuildState *holder) {
    SharedPlayer *owner = holder->selectionPlayer;
#line 22

    if (owner == 0) {
        return 1;
    }
    Player_GetPlayerIndex(&g_gameSession.menu[0], owner);
    Menu_OpenDialog(&g_gameSession.match.messages, g_playerMenuDialogRomResource, ((intptr_t)(owner)), ((intptr_t)(owner->controller)), 0);
    return 1;
}

#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/OBJECT1C8.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/ITEMS/PLAYER_OPENPLAYERDIALOG.H"
#include "MENU/PAK/TIMER_CANCELPENDINGOPERATION.H"

/* Loads the owner at offset 0x1C of the second argument into g_playerViewRenderContext through Player_GetPlayerIndexDe,
   calls Timer_ClearTimerFlag, and hands the owner, its word at 0x698 and a zero with the resource
   g_playerMenuDialogRomResource to Menu_OpenDialog for the block 0x5DC bytes into g_playerViewRenderContext. Returns one. */




#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
extern void Player_GetPlayerIndex(void *, struct MenuItemControllerView *);
extern void Menu_OpenDialog(void *, void *, int, s32, s32);

s32 Player_OpenPlayerDialog(void *unused, struct MenuItemOwnerLinkView *holder) {
#if __SIZEOF_POINTER__ > 4
    struct MenuItemControllerView *owner = GUEST_GET(holder->owner, struct MenuItemControllerView *);
#else
#line 21
    struct MenuItemControllerView *owner = holder->owner;
#endif
#line 22

    Player_GetPlayerIndex(g_playerViewRenderContext, owner);
    Timer_ClearTimerFlag();
    Menu_OpenDialog(&((Shared_MenuData *)g_playerViewRenderContext)->dialogOwner, g_playerMenuDialogRomResource, GUEST_WORD(int, owner), owner->value, 0);
    return 1;
}

#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/OBJECT1C8.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "MENU/PAK/MENU_INITIALIZEMENU.H"
#include "MENU/BUILD/NATIVE.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "SYSTEM/LIST.H"
#include "MENU/ITEMS/ITEMS_CREATEMENU.H"

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from four arguments, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. Adapted from Menu_AllocateMenu with the list and all four values passed as arguments instead of read from a parameter block changed. */

extern void **Cache_AllocateResource(s32, s32, s32, char *);
extern char g_menuText[];

void *Items_CreateMenu(MessageList *owner, MenuBuildDefinition *list, s32 a, s32 b, void *c, s32 d) {
    /* The block holds the native menu state and entries, which are larger than the cartridge's. */
    s32 size = (s32)(sizeof(MenuBuildState) + (size_t)list->count * sizeof(MenuBuildEntry));
    s32 i;
    void **block;
    void *first;

    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == 3) {
            size += 1152;
        }
    }
    block = Cache_AllocateResource(0, size, 59, g_menuText);
    if (block == 0) {
        return 0;
    }
    first = ((void *)(*(void **)block));
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, a, b, c, d, owner);
    List_PrependIntrusive(owner, first);
    if (++owner->rotation >= 4) {
        owner->rotation = 0;
    }
    return first;
}

#if defined(VERSION_EU)
unsigned int g_itemsMenuTextPadding[3] = {
    0x00000000, 0x24040001, 0x03E00008,
};
#endif

/* 80442BC8_12.CPP */
#if defined(VERSION_US_REV1)
/* Does nothing. Nothing in the cartridge image calls it or stores its address as a word. */
void Items_MenuCreationNoOpUsRevisionOne(void) {
}
#endif

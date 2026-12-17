#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "MENU/PAK/MENU_INITIALIZEMENU.H"

/* Allocates a block sized for the entries of the list the parameters point at through Cache_AllocateResource, builds it with Menu_InitializeMenu from the list's own value and three parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. Adapted from Menu_AllocateMenu with the list read from the parameters at 0x18, a null list returning zero, and the first value read from the list at 0x20 instead of the parameters at 0x14 changed. */








extern char g_menuText[];

extern void **Cache_AllocateResource(s32, s32, s32, char *);



#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

/* Returns the length of the first line of a text item's string, taken from Menu_GetDynamicItemText for type 5 items and from the string pointer at 0x14 otherwise, counting until a newline, the end of the string or a null pointer. */





/* Forwards its four arguments to Menu_DrawStyledMenuText, adding the word the object's pointer at offset
   0x14 addresses and a zero as the fifth and sixth. Menu_DrawMenuItemLabel and Menu_DrawLocalizedMenuItemText are the
   same function. */




/* Forwards its four arguments to Menu_DrawStyledMenuText with, as the fifth, a one-character string made
   of the byte at offset 0x17 of the object, and a zero as the sixth. */




/* Forwards its four arguments to Menu_DrawStyledMenuText with what Menu_GetDynamicItemText returns for the object as the fifth and a one as the sixth. Adapted from Menu_DrawLocalizedMenuItemText with the fifth argument taken from Menu_GetDynamicItemText and a one as the sixth changed. */



/* Loads a preview model into the widget state, resets its motion and remembers its original size. */




extern PreviewWidget *Scene_FindActorDefinition(Shared_World *,int,int);

void *Menu_CreateMenuFromParameters(struct MenuCreationOwnerView *owner, struct MenuCreationParameters *params) {
#if __SIZEOF_POINTER__ > 4
    struct Dialog *list = GUEST_GET(params->list, struct Dialog *);
#else
#line 59
    struct Dialog *list = params->list;
#endif
#line 60
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    s32 size;
    s32 i;
    void **block;
    void *first;

    if (list != 0) {
        a = list->value;
        b = params->b;
        c = params->c;
        d = params->d;
        size = list->count * 40 + 472;
        for (i = 0; i < list->count; i++) {
            s32 extra = 0;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(list->entries, struct EntryPakCreateMenuFromParameters *)[i].type == 3) {
#else
#line 77
            if (list->entries[i].type == 3) {
#endif
#line 78
                extra = 1152;
            }
            size += extra;
        }
        block = Cache_AllocateResource(0, size, 59, g_menuText);
        if (block == 0) {
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        first = GUEST_GET(*(N64cGuestPtr *)block, void *);
#else
        first = *block;
#endif
        if (first != 0) {
            Menu_InitializeMenu(first, block, list, a, b, GUEST_PTR(c, void *), d, owner);
            List_PrependIntrusive(owner, first);
            if (++owner->menuFlags >= 4) {
                owner->menuFlags = 0;
            }
            return first;
        }
    }
    return 0;
}

extern u8 *Menu_GetDynamicItemText(LayeredText *item);
extern void Menu_DrawStyledMenuText(void *item, void *second, s32 third, void *fourth, void *text, s32 mode);
int Menu_CountLineChars(LayeredText *item) {
    u8 *p;
    int len;

    len = 0;
    if (item->mode == 5) {
        p = Menu_GetDynamicItemText(item);
    } else {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
p = item->text[g_languageIndex];
#else
#if __SIZEOF_POINTER__ > 4
p = GUEST_GET(*GUEST_GET(item->text, N64cGuestPtr *), u8 *);
#else
#line 113
p = GUEST_PTR(*item->text, void *);
#endif
#line 114
#endif

    }
    while (p != 0 && *p != 0 && *p != '\n') {
        p++;
        len++;
    }
    return len;
}

void Menu_DrawMenuItemLabel(struct Field *object, s32 second, s32 third, s32 fourth) {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
Menu_DrawStyledMenuText(object, second, third, fourth, object->text[g_languageIndex], 0);
#else
#if __SIZEOF_POINTER__ > 4
Menu_DrawStyledMenuText(object, GUEST_PTR(second, void *), third, GUEST_PTR(fourth, void *), GUEST_GET(*GUEST_GET(object->text, N64cGuestPtr *), char *), 0);
#else
#line 129
Menu_DrawStyledMenuText(object, GUEST_PTR(second, void *), third, GUEST_PTR(fourth, void *), *object->text, 0);
#endif
#line 130
#endif

}

void Menu_DrawLocalizedMenuItemText(struct Field *object, s32 second, s32 third, s32 fourth) {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
Menu_DrawStyledMenuText(object, second, third, fourth, object->text[g_languageIndex], 0);
#else
#if __SIZEOF_POINTER__ > 4
Menu_DrawStyledMenuText(object, GUEST_PTR(second, void *), third, GUEST_PTR(fourth, void *), GUEST_GET(*GUEST_GET(object->text, N64cGuestPtr *), char *), 0);
#else
#line 139
Menu_DrawStyledMenuText(object, GUEST_PTR(second, void *), third, GUEST_PTR(fourth, void *), *object->text, 0);
#endif
#line 140
#endif

}

void Menu_DrawMenuCharacter(struct ObjectPakDrawMenuCharacter *object, s32 second, s32 third, s32 fourth) {
    u8 text[2];

    text[0] = object->character;
    text[1] = 0;
    Menu_DrawStyledMenuText(object, GUEST_PTR(second, void *), third, GUEST_PTR(fourth, void *), text, 0);
}

void Menu_DrawDynamicMenuText(LayeredText *object, s32 second, s32 third, s32 fourth) {
#if defined(VERSION_DE)
    Menu_DrawStyledMenuText(object, second, third, fourth, Menu_GetDynamicItemText(object), 1);
#else
    Menu_DrawStyledMenuText(object, GUEST_PTR(second, void *), third, GUEST_PTR(fourth, void *),
#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Menu_GetDynamicItemText
#else
Menu_GetGermanDynamicItemText
#endif
(object), 1);
#endif
}

PreviewWidget *Menu_SelectPreviewModel(MenuPreviewSelectionView *widget,int selection,int kind) {
#if __SIZEOF_POINTER__ > 4
 MenuCharacterPreviewState *state=GUEST_GET(widget->state, MenuCharacterPreviewState *);
#else
#line 167
 MenuCharacterPreviewState *state=widget->state;
#endif
#line 168
 PreviewWidget *model=Scene_FindActorDefinition(&g_world,selection,kind);
 if(!model){state->active=0;return 0;}
 state->selection=selection;
 state->active=1;
 state->model=*model;
 state->model.x=0;state->model.y=0;
 state->model.dx=0;state->model.dy=0;state->model.dz=0;
 state->model.depth=(10240.0f);
 state->size=state->model.size;
 return &state->model;
}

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

void *Menu_CreateMenuFromParameters(MessageList *owner, MenuBuildState *params) {
    MenuBuildDefinition *list = (MenuBuildDefinition *)(uintptr_t)params->value18;
    intptr_t a;
    intptr_t b;
    PakMenuInputStateView *c;
    intptr_t d;
    s32 size;
    s32 i;
    void **block;
    MenuBuildState *first;

    if (list != 0) {
        a = list->value;
        b = params->value1C;
        c = (PakMenuInputStateView *)params->input;
        d = params->value24;
        size = (s32)(sizeof(MenuBuildState) + (size_t)list->count * sizeof(MenuBuildEntry));
        for (i = 0; i < list->count; i++) {
            if (((MenuBuildItem *)(list->items))[i].type == 3) {
                size += 1152;
            }
        }
        block = Cache_AllocateResource(0, size, 59, g_menuText);
        if (block == 0) {
            return 0;
        }
        first = (MenuBuildState *)(*(void **)block);
        if (first != 0) {
            Menu_InitializeMenu(first, block, list, a, b, c, d, owner);
            List_PrependIntrusive(&owner->list, first);
            if (++owner->rotation >= 4) {
                owner->rotation = 0;
            }
            return first;
        }
    }
    return 0;
}

extern u8 *Menu_GetDynamicItemText(void *item);
extern void Menu_DrawStyledMenuText(void *item, void *second, void *third, void *fourth, void *text, s32 mode);
int Menu_CountLineChars(MenuBuildEntry *item) {
    u8 *p;
    int len;

    len = 0;
    if (item->type == 5) {
        p = Menu_GetDynamicItemText(item);
    } else {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        p = ((u8 **)(uintptr_t)(item->resource))[g_languageIndex];
#else
        p = ((u8 *)(*((void **)(uintptr_t)(item->resource))));
#endif
    }
    while (p != 0 && *p != 0 && *p != '\n') {
        p++;
        len++;
    }
    return len;
}

void Menu_DrawMenuItemLabel(MenuBuildEntry *object, void *second, void *third, void *fourth) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Menu_DrawStyledMenuText(object, second, third, fourth, ((void **)(uintptr_t)(object->resource))[g_languageIndex], 0);
#else
    Menu_DrawStyledMenuText(object, second, third, fourth, ((char *)(*((void **)(uintptr_t)(object->resource)))), 0);
#endif
}

void Menu_DrawLocalizedMenuItemText(MenuBuildEntry *object, void *second, void *third, void *fourth) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Menu_DrawStyledMenuText(object, second, third, fourth, ((void **)(uintptr_t)(object->resource))[g_languageIndex], 0);
#else
    Menu_DrawStyledMenuText(object, second, third, fourth, ((char *)(*((void **)(uintptr_t)(object->resource)))), 0);
#endif
}

void Menu_DrawMenuCharacter(MenuBuildEntry *object, void *second, void *third, void *fourth) {
    u8 text[2];

    text[0] = (u8)object->resource;
    text[1] = 0;
    Menu_DrawStyledMenuText(object, second, third, fourth, text, 0);
}

void Menu_DrawDynamicMenuText(MenuBuildEntry *object, void *second, void *third, void *fourth) {
    Menu_DrawStyledMenuText(object, second, third, fourth, Menu_GetDynamicItemText(object), 1);
}

PreviewWidget *Menu_SelectPreviewModel(MenuBuildEntry *widget, int selection, int kind) {
    MenuCharacterPreviewState *state = (MenuCharacterPreviewState *)(widget->extra);
    PreviewWidget *model = Scene_FindActorDefinition(&g_world, selection, kind);
    if (!model) { state->active = 0; return 0; }
    state->selection = selection;
    state->active = 1;
    state->model = *model;
    state->model.x = 0; state->model.y = 0;
    state->model.dx = 0; state->model.dy = 0; state->model.dz = 0;
    state->model.depth = (10240.0f);
    state->size = state->model.size;
    return &state->model;
}

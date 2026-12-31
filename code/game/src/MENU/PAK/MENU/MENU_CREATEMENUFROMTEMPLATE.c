#include <stddef.h>
#include <stdint.h>
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "MENU/PAK/MENU_CREATEMENUFROMTEMPLATE.H"
#include "SYSTEM/LIST.H"
#include "MENU/PAK/MENU_INITIALIZEMENU.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Returns the address sizeof(Profile) bytes into the block at offset 0x20 of an object, or null when the
   object has no block. */

char *Menu_GetObjectDetailData(MenuBuildState *object) {
    char *result = 0;

    if (object->input != NULL) {
        result = ((char *)(object->input)) + sizeof(Profile);
    }
    return result;
}

/* The share of the cell a character takes. An L or an A before a t closes up. */
static f32 glyph_factor(s32 ch, bool beforeT) {
    switch (ch) {
    case 73:
    case 105:
        return 0.5f;
    case 76:
    case 108:
        return beforeT ? 0.7f : 1.0f;
    case 65:
    case 97:
        return beforeT ? 0.8f : 1.0f;
    case 77:
    case 109:
        return 1.2f;
    case 33:
    case 46:
        return 0.4f;
    default:
        return 1.0f;
    }
}

/* Computes a glyph advance using character widths and special spacing before T. */
f32 Menu_GetGlyphAdvance(s32 ch, u8 next_ch, f32 scale, f32 special_advance) {
    const f32 advance[2] = {scale, special_advance};
    const s32 cur = (u8)ch;

    if (cur == '$' || cur == '&' || cur == '~') {
        return advance[1];
    }
    return glyph_factor(cur, next_ch == 't' || next_ch == 'T') * advance[0];
}

/* Sums the glyph advances that Menu_GetGlyphAdvance returns for each character pair of a string at the given scales, stopping at a newline, the end of the string or a null pointer. */

f32 Menu_MeasureLine(u8 *p, f32 sx, f32 sy) {
    f32 total;
    u8 c;

    total = 0.0f;
    while (p != 0 && (c = *p) != 0 && c != '\n') {
        p++;
        total += Menu_GetGlyphAdvance(c, *p, sx, sy);
    }
    return total;
}

/* Returns whether Menu_CreateMenuFromParameters gives a non-zero answer for the third argument. */
extern void *Menu_CreateMenuFromParameters(void *, void *);

s32 Menu_TryCreateMenu(void *first, void *second, void *third) {
    (void)first;
    return Menu_CreateMenuFromParameters(third, second) != 0;
}

/* Returns the word at offset 0x1C of the object that offset 0x14 of a record points to. */

s32 Menu_GetInnerMenuLock(MenuBuildState *outer) {
    return outer->definition->value;
}

/* Adjusts a value from controller input and clamps or wraps it between its limits. */

s32 Control_IsAButtonPressed(void *); /* extern */
 /* extern */
 /* extern */

s32 Menu_AdjustValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap) {
    const s32 range[2] = {minimum, maximum};

    if (Control_IsLeftPressed((struct ControllerProfile *)menu->input))
        value -= step;
    if (Control_IsRightPressed((struct ControllerProfile *)menu->input) || Control_IsAButtonPressed(menu->input))
        value += step;
    if (value < range[0]) {
        return wrap ? range[1] : range[0];
    }
    if (value > range[1]) {
        return wrap ? range[0] : range[1];
    }
    return value;
}

/* Steps a menu value left or right with optional range wrapping. */

 /* extern */
 /* extern */

s32 Menu_StepValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap) {
    const s32 range[2] = {minimum, maximum};
    s32 current = value;

    if (Control_IsLeftPressed((struct ControllerProfile *)menu->input) != 0) {
        current -= step;
        if (current < range[0]) {
            current = wrap != 0 ? range[1] : range[0];
        }
    }
    if (Control_IsRightPressed((struct ControllerProfile *)menu->input) != 0) {
        const s32 stepped = current + step;
        if (range[1] < stepped) {
            return wrap != 0 ? range[0] : range[1];
        }
        return stepped;
    }
    return current;
}


void Menu_InitMenuMessageList(void *object) {
    MessageList *msgList = (MessageList *)object;
    List_InitializeIntrusive(&msgList->list, (s32)offsetof(MenuBuildState, prev), (s32)offsetof(MenuBuildState, next));
    msgList->rotation = 0;
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from a zero and three arguments, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. Adapted from Menu_AllocateMenu with the list and three values passed as arguments and a zero as the first value changed. */

extern char g_menuText[];
extern void **Cache_AllocateResource(s32, s32, s32, char *);

/* What a dialog is opened with, besides its owner and its definition. */
typedef struct MenuOpen {
    intptr_t value;
    intptr_t player;
    struct ControllerProfile *input;
    intptr_t extra;
} MenuOpen;

/* Allocates a block sized for the entries of a list, builds the dialog in it, registers it with its owner and advances the
   owner's rotating counter below four. Returns the dialog or zero. */
static void *build_menu(MessageList *owner, MenuBuildDefinition *list, MenuOpen open) {
    s32 size = (s32)(sizeof(MenuBuildState) + (size_t)list->count * sizeof(MenuBuildEntry));

    for (s32 i = 0; i < list->count; i++) {
        if (list->items[i].type == 3) {
            size += 1152;
        }
    }
    void **block = Cache_AllocateResource(0, size, 59, g_menuText);
    if (block == 0) {
        return 0;
    }
    MenuBuildState *first = (MenuBuildState *)(*(void **)block);
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, open.value, open.player, open.input, open.extra, owner);
    List_PrependIntrusive(&owner->list, first);
    if (++owner->rotation >= 4) {
        owner->rotation = 0;
    }
    return first;
}

/* Opens a dialog for a player, with no value of its opener. */
void *Menu_OpenDialog(void *parent, MenuBuildDefinition *list, intptr_t player, intptr_t controller, intptr_t d) {
    const MenuOpen open = {0, player, (struct ControllerProfile *)(uintptr_t)controller, d};
    return build_menu((MessageList *)parent, list, open);
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from four parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. */

/* Opens a dialog from the values of the dialog before it, with its opening value. */
void *Menu_CreateMenuFromTemplate(MessageList *owner, MenuBuildState *params, MenuBuildDefinition *list) {
    const MenuOpen open = {params->value18, (intptr_t)params->selectionPlayer, params->input, params->value24};
    return build_menu(owner, list, open);
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from four parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. */

/* Opens a dialog from the dialog before it, with that dialog's definition as its value. */
void *Menu_AllocateMenu(MessageList *owner, MenuBuildState *params, MenuBuildDefinition *list) {
    const MenuOpen open = {(intptr_t)params->definition, (intptr_t)params->selectionPlayer, params->input,
                           params->value24};
    return build_menu(owner, list, open);
}

void Menu_UpdateDialogList(MessageList *list) {
    MenuBuildState *node;
    MenuBuildState *next;
    struct ControllerProfile *state;

    node = (MenuBuildState *)(list->list.head);
    while (node != 0) {
        next = (MenuBuildState *)(node->next);
        if (!((node->state == 2) && (list != &g_gameSession.match.messages) && (g_gameSession.match.messages.list.count != 0))) {
            if (Menu_UpdateMenuEntries(node, list) != 0) {
                MenuBuildDefinition *def = node->definition;
                if (def != NULL && def->close != NULL) {
                    def->close(node, list);
                }
                state = node->input;
                state->buttons = 0;
                state->pressedButtons = 0;
                state->history[1] = 0;
                List_RemoveIntrusive(&list->list, node);
                Cache_ReleaseResource(0, node->allocation);
            }
        }
        node = next;
    }
}

void Menu_DispatchMenuListCallback(MessageList *owner) {
    MenuBuildState *node = (MenuBuildState *)(owner->list.tail);

    while (node != 0) {
        MenuBuildDefinition *def = node->definition;
        if (def != NULL && def->draw != NULL) {
            def->draw(node, owner);
        }
        node = (MenuBuildState *)(node->prev);
    }
}

int Menu_CountLiveNodes(void *head) {
    MenuBuildState *node = *(MenuBuildState **)head;
    int count = 0;
    while (node != 0) {
        if (node->state != 4) {
            count++;
        }
        node = (MenuBuildState *)(node->next);
    }
    return count;
}

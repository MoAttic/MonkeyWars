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
#include "SYSTEM/LIST.H"
#include "MENU/PAK/MENU_INITIALIZEMENU.H"
#include "COMMON/GAME_SESSION.H"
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

/* Computes a glyph advance using character widths and special spacing before T. */
f32 Menu_GetGlyphAdvance(s32 ch, u8 next_ch, f32 scale, f32 special_advance) {
    f32 factor;
    s32 cur;
    s32 next_a;
    s32 next_b;

    cur = ch & 0xFF;
    factor = 1.0f;
    switch (cur) {
    case 36:
    case 38:
    case 126:
        return special_advance;
    case 73:
    case 105:
        factor = 0.5f;
    default:
        break;
    case 76:
    case 108:
        next_a = next_ch & 0xFF;
        if ((next_a == 116) || (next_a == 84)) {
            factor = 0.7f;
        }
        break;
    case 65:
    case 97:
        next_b = next_ch & 0xFF;
        if ((next_b == 116) || (next_b == 84)) {
            factor = 0.8f;
        }
        break;
    case 77:
    case 109:
        factor = 1.2f;
        break;
    case 33:
    case 46:
        factor = 0.4f;
        break;
    }
    return factor * scale;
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
    return Menu_CreateMenuFromParameters(third, second) != 0;
}

/* Returns zero. */
s32 Menu_ReturnZeroTemplateHook(void) {
    return 0;
}

/* Returns the word at offset 0x1C of the object that offset 0x14 of a record points to. */

s32 Menu_GetInnerMenuLock(MenuBuildState *outer) {
    return ((MenuBuildDefinition *)(outer->definition))->value;
}

/* Adjusts a value from controller input and clamps or wraps it between its limits. */

s32 Control_IsAButtonPressed(void *); /* extern */
 /* extern */
 /* extern */

s32 Menu_AdjustValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap) {
 if(Control_IsLeftPressed((struct ControllerProfile *)menu->input))value-=step;
 if(Control_IsRightPressed((struct ControllerProfile *)menu->input)||Control_IsAButtonPressed(menu->input))value+=step;
 if(value<minimum) {
  value=minimum;if(wrap)value=maximum;
 } else if(value>maximum) {
  value=maximum;if(wrap)value=minimum;
 }
 return value;
}

/* Steps a menu value left or right with optional range wrapping. */

 /* extern */
 /* extern */

s32 Menu_StepValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap) {
    s32 stepped;
    s32 current;
    s32 result;

    current = value;
    if (Control_IsLeftPressed((struct ControllerProfile *)menu->input) != 0) {
        current -= step;
        if (current < minimum) {
            current = minimum;
            if (wrap != 0) {
                current = maximum;
            }
        }
    }
    result = current;
    if (Control_IsRightPressed((struct ControllerProfile *)menu->input) != 0) {
        stepped = current + step;
        result = stepped;
        if (maximum < stepped) {
            current = maximum;
            if (wrap != 0) {
                current = minimum;
            }
            result = current;
        }
    }
    return result;
}


void Menu_InitMenuMessageList(void *object) {
    MessageList *msgList = (MessageList *)object;
    List_InitializeIntrusive(&msgList->list, (s32)offsetof(MenuBuildState, prev), (s32)offsetof(MenuBuildState, next));
    msgList->rotation = 0;
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from a zero and three arguments, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. Adapted from Menu_AllocateMenu with the list and three values passed as arguments and a zero as the first value changed. */

extern char g_menuText[];
extern void **Cache_AllocateResource(s32, s32, s32, char *);

void *Menu_OpenDialog(void *parent, MenuBuildDefinition *list, intptr_t player, intptr_t controller, intptr_t d) {
    MessageList *owner = (MessageList *)parent;
    s32 size = (s32)(sizeof(MenuBuildState) + (size_t)list->count * sizeof(MenuBuildEntry));
    s32 i;
    void **block;
    MenuBuildState *first;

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
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, 0, player, (PakMenuInputStateView *)(uintptr_t)controller, d, owner);
    List_PrependIntrusive(&owner->list, first);
    if (++owner->rotation >= 4) {
        owner->rotation = 0;
    }
    return first;
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from four parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. */

void *Menu_CreateMenuFromTemplate(MessageList *owner, MenuBuildState *params, MenuBuildDefinition *list) {
    intptr_t a = params->value18;
    intptr_t b = params->value1C;
    PakMenuInputStateView *c = (PakMenuInputStateView *)params->input;
    intptr_t d = params->value24;
    s32 size = (s32)(sizeof(MenuBuildState) + (size_t)list->count * sizeof(MenuBuildEntry));
    s32 i;
    void **block;
    MenuBuildState *first;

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
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, a, b, c, d, owner);
    List_PrependIntrusive(&owner->list, first);
    if (++owner->rotation >= 4) {
        owner->rotation = 0;
    }
    return first;
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from four parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. */

void *Menu_AllocateMenu(MessageList *owner, MenuBuildState *params, MenuBuildDefinition *list) {
    intptr_t a = (intptr_t)params->definition;
    intptr_t b = params->value1C;
    PakMenuInputStateView *c = (PakMenuInputStateView *)params->input;
    intptr_t d = params->value24;
    s32 size = (s32)(sizeof(MenuBuildState) + (size_t)list->count * sizeof(MenuBuildEntry));
    s32 i;
    void **block;
    MenuBuildState *first;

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
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, a, b, c, d, owner);
    List_PrependIntrusive(&owner->list, first);
    if (++owner->rotation >= 4) {
        owner->rotation = 0;
    }
    return first;
}

extern s32 Menu_UpdateMenuEntries(MenuBuildState *, MessageList *);

void Menu_UpdateDialogList(MessageList *list) {
    MenuBuildState *node;
    MenuBuildState *next;
    PakMenuInputStateView *state;

    node = (MenuBuildState *)(list->list.head);
    while (node != 0) {
        next = (MenuBuildState *)(node->next);
        if (!((node->state == 2) && (list != &g_gameSession.match.messages) && (g_gameSession.match.messages.list.count != 0))) {
            if (Menu_UpdateMenuEntries(node, list) != 0) {
                MenuBuildDefinition *def = (MenuBuildDefinition *)node->definition;
                if (def != NULL && def->callback1 != NULL) {
                    ((void (*)(MenuBuildState *, MessageList *))(def->callback1))(node, list);
                }
                state = (PakMenuInputStateView *)(node->input);
                state->buttons = 0;
                state->pressedButtons = 0;
                state->history1 = 0;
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
        MenuBuildDefinition *def = (MenuBuildDefinition *)node->definition;
        if (def != NULL && def->callback2 != NULL) {
            ((void (*)(MenuBuildState *, MessageList *))(def->callback2))(node, owner);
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

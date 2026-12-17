#include "PORT/STORAGE_VIEW.H"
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
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Returns the address sizeof(Profile) bytes into the block at offset 0x20 of an object, or null when the
   object has no block. */

char *Menu_GetObjectDetailData(struct GamePlayerListView *object) {
    char *result = 0;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(object->players)!= 0) {
#else
#line 20
    if (object->players != 0) {
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET(object->players, char *)+ sizeof(Profile);
#else
#line 21
        result = object->players + sizeof(Profile);
#endif
#line 22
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

s32 Menu_GetInnerMenuLock(struct Outer *outer) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(outer->inner, struct MenuRules *)->locked;
#else
#line 100
    return outer->inner->locked;
#endif
#line 101
}

/* Adjusts a value from controller input and clamps or wraps it between its limits. */

s32 Control_IsAButtonPressed(void *); /* extern */
 /* extern */
 /* extern */

s32 Menu_AdjustValue(MenuValueStepView *menu,s32 value,s32 step,s32 minimum,s32 maximum,s32 wrap) {
 if(Control_IsLeftPressed(GUEST_PTR(menu->flags, struct ControllerProfile *)))value-=step;
 if(Control_IsRightPressed(GUEST_PTR(menu->flags, struct ControllerProfile *))||Control_IsAButtonPressed(GUEST_PTR(menu->flags, void *)))value+=step;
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

s32 Menu_StepValue(MenuValueStepView *menu, s32 value, s32 step, s32 minimum, s32 maximum, s32 wrap) {
    s32 stepped;
    s32 current;
    s32 result;

    current = value;
    if (Control_IsLeftPressed(GUEST_PTR(menu->flags, struct ControllerProfile *)) != 0) {
        current -= step;
        if (current < minimum) {
            current = minimum;
            if (wrap != 0) {
                current = maximum;
            }
        }
    }
    result = current;
    if (Control_IsRightPressed(GUEST_PTR(menu->flags, struct ControllerProfile *)) != 0) {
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
    List_InitializeIntrusive(object, 464, 468);
    ((MessageList *)object)->rotation = 0;
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from a zero and three arguments, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. Adapted from Menu_AllocateMenu with the list and three values passed as arguments and a zero as the first value changed. */

extern char g_menuText[];
extern void **Cache_AllocateResource(s32, s32, s32, char *);

void *Menu_OpenDialog(void *parent, struct Dialog *list, s32 player, s32 controller, s32 d) {
    struct MenuCreationOwnerView *owner;
    s32 size = list->count * 40 + 472;
    s32 i;
    void **block;
    void *first;

    for (i = 0; i < list->count; i++) {
        s32 extra = 0;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(list->entries, struct EntryPakCreateMenuFromParameters *)[i].type == 3) {
#else
#line 175
        if (list->entries[i].type == 3) {
#endif
#line 176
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
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, 0, player, GUEST_PTR(controller, void *), d, parent);
    List_PrependIntrusive(parent, first);
    owner = parent;
    if (++owner->menuFlags >= 4) {
        owner->menuFlags = 0;
    }
    return first;
}

/* Allocates a block sized for the entries of a list (forty bytes each plus 0x480 for every entry of type three, over a 0x1D8 header) through Cache_AllocateResource, builds it with Menu_InitializeMenu from four parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. */

void *Menu_CreateMenuFromTemplate(struct MenuCreationOwnerView *owner, struct MenuTemplateParameters *params, struct Dialog *list) {
    s32 a = params->a;
    s32 b = params->b;
    s32 c = params->c;
    s32 d = params->d;
    s32 size = list->count * 40 + 472;
    s32 i;
    void **block;
    void *first;

    for (i = 0; i < list->count; i++) {
        s32 extra = 0;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(list->entries, struct EntryPakCreateMenuFromParameters *)[i].type == 3) {
#else
#line 211
        if (list->entries[i].type == 3) {
#endif
#line 212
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
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, a, b, GUEST_PTR(c, void *), d, owner);
    List_PrependIntrusive(owner, first);
    if (++owner->menuFlags >= 4) {
        owner->menuFlags = 0;
    }
    return first;
}

/* Allocates a block sized for the entries of a list through Cache_AllocateResource, builds it with Menu_InitializeMenu from four parameters, registers it with List_PrependIntrusive and advances the owner's rotating counter below four, returning the block or zero. Adapted from Menu_CreateMenuFromTemplate with the first parameter read from offset 0x14 instead of 0x18. */

void *Menu_AllocateMenu(struct MenuCreationOwnerView *owner, struct ParamsPakAllocateMenu *params, struct Dialog *list) {
    s32 a = params->a;
    s32 b = params->b;
    s32 c = params->c;
    s32 d = params->d;
    s32 size = list->count * 40 + 472;
    s32 i;
    void **block;
    void *first;

    for (i = 0; i < list->count; i++) {
        s32 extra = 0;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(list->entries, struct EntryPakCreateMenuFromParameters *)[i].type == 3) {
#else
#line 246
        if (list->entries[i].type == 3) {
#endif
#line 247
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
    if (first == 0) {
        return 0;
    }
    Menu_InitializeMenu(first, block, list, a, b, GUEST_PTR(c, void *), d, owner);
    List_PrependIntrusive(owner, first);
    if (++owner->menuFlags >= 4) {
        owner->menuFlags = 0;
    }
    return first;
}

/* Tears down every node of one list: walks it from the head, saving the successor at 0x1D4 first,
   skips nodes of kind 2 while the list is not the global one at g_matchEndingTeamWheelClose and that list's flag at
   0x10 is set, and for each remaining node asks Menu_UpdateMenuEntries whether it may go; when it may, calls
   the node's optional handler at 0xC of its table at 0x14, clears the three words at 0xB0, 0xB4 and
   0xBC of the state it owns at 0x20, unlinks it with List_RemoveIntrusive and releases its handle at 0x8
   through Cache_ReleaseResource. */
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, MessageList)
extern s32 Menu_UpdateMenuEntries(CMenu *, MessageList *);

void Menu_UpdateDialogList(MessageList *list) {
    CMenu *node;
    CMenu *next;
    PakMenuInputStateView *state;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(list->head, CMenu *);
#else
#line 281
    node = list->head;
#endif
#line 282
    while (node != 0) {
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(node->next, CMenu *);
#else
#line 283
        next = node->next;
#endif
#line 284
        if (!((node->kind == 2) && (list != &g_matchEndingTeamWheelClose) && (g_matchEndingTeamWheelClose.flag != 0))) {
            if (Menu_UpdateMenuEntries(node, list) != 0) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(GUEST_GET(node->table, struct TablePakUpdateDialogList *)->handler)!= 0) {
#else
#line 286
                if (node->table->handler != 0) {
#endif
#line 287
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET_CB(GUEST_GET(node->table, struct TablePakUpdateDialogList *)->handler, void (*)(CMenu *, MessageList *))(node, list);
#else
#line 287
                    node->table->handler(node, list);
#endif
#line 288
                }
#if __SIZEOF_POINTER__ > 4
                state = GUEST_GET(node->state, PakMenuInputStateView *);
#else
#line 289
                state = node->state;
#endif
#line 290
                state->buttons = 0;
                state->pressedButtons = 0;
                state->history1 = 0;
                List_RemoveIntrusive(list, node);
                Cache_ReleaseResource(0, GUEST_PTR(node->handle, void *));
#line 295
            }
        }
        node = next;
    }
}

void Menu_DispatchMenuListCallback(struct MenuCallbackListOwner *owner) {
#if __SIZEOF_POINTER__ > 4
    struct PakMenuVirtualNode *node = GUEST_GET(owner->head, struct PakMenuVirtualNode *);
#else
#line 302
    struct PakMenuVirtualNode *node = owner->head;
#endif
#line 303

    while (node != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET_CB(GUEST_GET(node->vtable, N64cGuestPtr *)[4], void (*)(struct PakMenuVirtualNode *, struct MenuCallbackListOwner *))(node, owner);
#else
#line 305
        ((void (*)(struct PakMenuVirtualNode *, struct MenuCallbackListOwner *))node->vtable[4])(node, owner);
#endif
#line 306
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, struct PakMenuVirtualNode *);
#else
#line 306
        node = node->next;
#endif
#line 307
    }
}

int Menu_CountLiveNodes(Node_Pak_CountLiveNodes **head) {
#if __SIZEOF_POINTER__ > 4
    Node_Pak_CountLiveNodes *node = GUEST_GET(*(N64cGuestPtr *)head, Node_Pak_CountLiveNodes *);
#else
#line 311
    Node_Pak_CountLiveNodes *node = *head;
#endif
#line 312
    int count = 0;
    while (node != 0) {
        if (node->kind != 4) {
            count++;
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, Node_Pak_CountLiveNodes *);
#else
#line 317
        node = node->next;
#endif
#line 318
    }
    return count;
}

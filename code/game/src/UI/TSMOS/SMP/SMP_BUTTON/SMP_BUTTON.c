#include "PORT/VALUE_BITS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "COMMON/FRUSTUM.H"
#include "include_asm.h"
#include "COMMON/ANIMATION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/INTEGERSTATE530.H"
#include "MENU/SCROLL.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "MATH/SMSMNGR_INITIALIZESCREENMANAGER.H"
#include "MATH/N64_ENG.H"
#include "FRONTEND/FRONTEND_OPENRESOURCEARCHIVE.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RESMGR/resmgr_string_memory.H"

/* Allocates and zeroes a 0x118-byte record, copies the header and five-word block of the record Node_FindWidgetByResourceId finds for the low half of the first argument, links the record Node_FindWidgetByResourceId finds for the second into it, clears the words at 0x110 and 0x114, and registers it through Node_WrapNodeInParent_SmpButton and Node_ReplaceNodeRefs_SmpButton. Adapted from SmpSlider_CreateSliderWidget with the record size 0x118, the tag 0xB64 and the tail fields changed. */










extern void Node_ReplaceNodeRefs(WidgetReferenceNodeView *node, void *from, void *to);
extern void *Cache_AllocateMemory(s32 size);

/* Appends to a menu: passes the next free 20-byte entry at offset 0x48, selected by the count at
   0x114, to XPlus_CopyString_ResultsFillprofileweaponrows and increments the count. SmpButton_SelectListEntry_PlayerInitplayersettingsscreen selects an entry. */




extern u8 *XPlus_CopyString(u8 *, u8 *);

/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_listButtonEventIds, an actor kind at g_listButtonEventActorKinds and a handler at g_listButtonEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */






/* Draws the child at 0x8 of window widget with the arguments passed by value once Widget_ComputeWidgetBounds resolves the window's rectangle, and when flag 0x200 of the halfword at 0x12 is set it saves the four values N64Eng_GetClipBounds reports, narrows them by the resolved basis through Node_ClampRectToClip_FrontendOpenresourcearchive and installs them through N64Eng_SetClipBounds around the draw, restoring the saved values after it. Adapted from N64Eng_DrawNumericWidgetChildren. */





extern s32 Widget_ComputeWidgetBounds(QuadN64EngDrawNumericWidgetChildren *, QuadN64EngDrawNumericWidgetChildren *, void *, Args *);

extern void N64Eng_GetClipBounds(u32 *, u32 *, u32 *, u32 *);

extern s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip);


#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleSiblings(void *, DrawArgsFrontendDrawVisibleWidgetClipped);

/* When the fourth argument is one, advances a menu's selection at offset 0x110 to the next of its
   0x114 entries, wrapping to the first, points word 0x38 of its owner at 0x44 to the selected
   20-byte entry at 0x48 and plays sound 0xE81. Returns zero. */








/* When the fourth argument is one, moves a menu's selection at offset 0x110 to the previous of its
   0x114 entries, wrapping to the last, points word 0x38 of its owner at 0x44 to the selected 20-byte
   entry at 0x48 and plays sound 0xE81. Returns zero. */








/* Calls Cache_FreeMemory with the arguments it was given and returns zero. */


/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_buttonWidgetEventIds, an actor kind at g_buttonWidgetEventActorKinds and a handler at g_buttonWidgetEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */






/* Calls SoundElement_PlayFlatSound with 0xE74 and sets the byte at 0x10 of every child in the list at 0x8 of list whose halfword at 0xE is not 8 to 100, returning zero. Adapted from N64Eng_SetLinkedCommand100WithSound with both stores to 0x5C and 0x48 removed. */



/* Releases the supplied object through Cache_FreeMemory and returns zero. */


MenuListWidget *SmpButton_CreateListWidget(s32 listWidgetId, s32 itemWidgetId) {
    MenuListWidget *source;
    void *context;
    MenuListWidget *result;
    void *child;

    source = Node_FindWidgetByResourceId(Node_GetScreenData(GetMenuScreenOwner()), listWidgetId & 0xFFFF);
    context = Node_GetScreenData(GetMenuScreenOwner());
    result = Cache_AllocateMemory(280);
    XPlus_FillBytes(result, 0, 280);
    *(Header44 *)result = *(Header44 *)source;
    result->widgetKind = 2916;
    *(InstanceHdr *)&result->fields_2C = *(InstanceHdr *)&source->fields_2C;
    child = Node_FindWidgetByResourceId(context, itemWidgetId & 0xFFFF);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(result->owner, child);
#else
#line 118
    result->owner = child;
#endif
#line 119
    result->index = 0;
    result->count = 0;
    Node_WrapNodeInParent(source, result);
    source->activeKind = -1;
    Node_ReplaceNodeRefs(context, source, result);
    return result;
}

/* Returns the word at offset 0x110 of a record. */
s32 SmpButton_GetListSelection(s32 *record) {
    return ((MenuListWidget *)record)->index;
}

/* Selects entry i of the 20-byte records at offset 0x48 of an object: records the index at 0x110
   and points word 0x38 of the object at 0x44 to that record. SmpButton_GetListSelection returns the index. */






void SmpButton_SelectListEntry(struct MenuListWidget *menu, s32 index) {
    menu->index = index;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(menu->owner, struct SmpButtonOwnerView *)->selected, &menu->entries[index]);
#else
#line 142
    menu->owner->selected = &menu->entries[index];
#endif
#line 143
}

void SmpButton_AppendListText(struct MenuListWidget *menu, u8 *text) {
    XPlus_CopyString(menu->entries[menu->count].text, text);
    menu->count++;
}

#include "PORT/NATIVE_OPTIONS.H"
extern void MarkMenuEventHandled(void);
extern s32 SmpButton_SelectNextListEntry(struct MenuKeyListView *, void *, void *, s32);

/* The observers of the lists a port page watches, one slot per list. */
enum { LIST_OBSERVER_SLOTS = 64 };
static struct {
    void *list;
    SmpButtonListMoved moved;
    void *context;
} s_listObservers[LIST_OBSERVER_SLOTS];

void SmpButton_ObserveList(void *list, SmpButtonListMoved moved, void *context) {
    s32 i;
    s32 spare = -1;
    for (i = 0; i < LIST_OBSERVER_SLOTS; i++) {
        if (s_listObservers[i].list == list) {
            spare = i;
            break;
        }
        if (s_listObservers[i].list == 0 && spare < 0) {
            spare = i;
        }
    }
    if (spare < 0) {
        NativeOptions_Stop("SmpButton keeps no slot for another watched list");
        return;
    }
    s_listObservers[spare].list = list;
    s_listObservers[spare].moved = moved;
    s_listObservers[spare].context = context;
}

static void SmpButton_ForgetList(void *list) {
    s32 i;
    for (i = 0; i < LIST_OBSERVER_SLOTS; i++) {
        if (s_listObservers[i].list == list) {
            s_listObservers[i].list = 0;
        }
    }
}

/* The player moved the list: its observer is told the entry it shows now. */
static void SmpButton_NoteListMoved(struct MenuKeyListView *menu) {
    s32 i;
    for (i = 0; i < LIST_OBSERVER_SLOTS; i++) {
        if (s_listObservers[i].list == (void *)menu) {
            s_listObservers[i].moved(menu, menu->index, s_listObservers[i].context);
        }
    }
}
s32 SmpButton_DispatchListEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_listButtonEventTable;

    if (eventId == 1) {
        MarkMenuEventHandled();
        if ((((Shared_Item *)widget)->flags & 0x100) == 0) {
            SmpButton_SelectNextListEntry((struct MenuKeyListView *)widget, 0, 0, 1);
        }
        return 0;
    }

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 154
    if (row->handler != 0) {
#endif
#line 155
        do {
            if (row->event == eventId) {
                actor_kind = ((struct MenuActorInputView *) ((char *) widget))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, MenuElementHandler)(widget, eventId, eventData0, eventData1, eventData2);
#else
#line 159
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
#endif
#line 160
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 163
        } while (row->handler != 0);
#endif
#line 164
    }
    return 0;
}

void SmpButton_DrawListWidget(Shared_Item *widget, Args args) {
    QuadN64EngDrawNumericWidgetChildren first;
    QuadN64EngDrawNumericWidgetChildren basis;
    QuadN64EngDrawNumericWidgetChildren value;
    QuadN64EngDrawNumericWidgetChildren transformed;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&first, &basis, widget, &args) != 0) {
        if ((widget->flags & 0x200) != 0) {
            N64Eng_GetClipBounds(&value.x, &value.z, &value.y, &value.w);
            transformed = value;
            Node_ClampRectToClip(&transformed, &basis);
            N64Eng_SetClipBounds(transformed.x, transformed.z,
                          transformed.y, transformed.w);
            changed = 1;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_DrawVisibleSiblings(GUEST_GET(widget->label, void *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 185
        Widget_DrawVisibleSiblings(widget->label, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 186
        if (changed != 0) {
            N64Eng_SetClipBounds(value.x, value.z, value.y, value.w);
        }
    }
}

/* Walks the item list at offset 8 of a menu and sets the byte at offset 0x10 of every item
   whose kind at 0xE is not 8 to 100. Returns zero. */




s32 SmpButton_DimListItems(struct SmpControlItemListView *menu) {
    struct SmpControlItemView *item;

#if __SIZEOF_POINTER__ > 4
    for (item = GUEST_GET(menu->items, struct SmpControlItemView *); item != 0; item = GUEST_GET(item->next, struct SmpControlItemView *)) {
#else
#line 201
    for (item = menu->items; item != 0; item = item->next) {
#endif
#line 202
        if (item->kind != 8) {
            item->alpha = 100;
        }
    }
    return 0;
}

/* Walks the item list at offset 8 of a menu and sets the byte at offset 0x10 of every item
   whose kind at 0xE is not 8 to 200. Returns zero. */




s32 SmpButton_HighlightListItems(struct SmpControlItemListView *menu) {
    struct SmpControlItemView *item;

#if __SIZEOF_POINTER__ > 4
    for (item = GUEST_GET(menu->items, struct SmpControlItemView *); item != 0; item = GUEST_GET(item->next, struct SmpControlItemView *)) {
#else
#line 218
    for (item = menu->items; item != 0; item = item->next) {
#endif
#line 219
        if (item->kind != 8) {
            item->alpha = 200;
        }
    }
    return 0;
}

extern int n64c_menu_focus_tick_audible(void); /* no tick while a screen leaves the stack: the focus did not move */
s32 SmpButton_DimListItemsWithSound(struct SmpControlItemListView *list) {
    struct SmpControlItemView *p;

    if (n64c_menu_focus_tick_audible()) SoundElement_PlayFlatSound(3700);
#if __SIZEOF_POINTER__ > 4
    p = GUEST_GET(list->items, struct SmpControlItemView *);
#else
#line 230
    p = list->items;
#endif
#line 231
    if (p != 0) {
        do {
            if (p->kind != 8) {
                p->alpha = 100;
            }
#if __SIZEOF_POINTER__ > 4
            p = GUEST_GET(p->next, struct SmpControlItemView *);
#else
#line 236
            p = p->next;
#endif
#line 237
        } while (p != 0);
    }
    return 0;
}

s32 SmpButton_SelectNextListEntry(struct MenuKeyListView *menu, void *second, void *third, s32 active) {
    struct SmpButtonOwnerView *owner;

    if (active == 1) {
#if __SIZEOF_POINTER__ > 4
        owner = GUEST_GET(menu->owner, struct SmpButtonOwnerView *);
#else
#line 246
        owner = menu->owner;
#endif
#line 247
        if (++menu->index >= menu->count) {
            menu->index = 0;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(owner->selected, &menu->entries[menu->index]);
#else
#line 250
        owner->selected = &menu->entries[menu->index];
#endif
#line 251
        SoundElement_PlayFlatSound(3713);
        SmpButton_NoteListMoved(menu);
        return 0;
    }
    return 0;
}

s32 SmpButton_SelectPreviousListEntry(struct MenuKeyListView *menu, void *second, void *third, s32 active) {
    struct SmpButtonOwnerView *owner;

    if (active == 1) {
#if __SIZEOF_POINTER__ > 4
        owner = GUEST_GET(menu->owner, struct SmpButtonOwnerView *);
#else
#line 261
        owner = menu->owner;
#endif
#line 262
        if (--menu->index < 0) {
            menu->index = menu->count - 1;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(owner->selected, &menu->entries[menu->index]);
#else
#line 265
        owner->selected = &menu->entries[menu->index];
#endif
#line 266
        SoundElement_PlayFlatSound(3713);
        SmpButton_NoteListMoved(menu);
        return 0;
    }
    return 0;
}

s32 SmpButton_DestroyListController(void *allocation) {
    SmpButton_ForgetList(allocation);
    Cache_FreeMemory(allocation);
    return 0;
}

void SmpButton_RegisterButtonClass(void) {
    SmSmngr_RegisterElementHandlers(2913, g_SmpButton_DispatchButtonEventAddress, g_SmpButton_DrawButtonWidgetAddress, 3);
}

void SmpButton_WrapButtonWidget(s32 widgetResourceId) {
    RecordSmpButtonWrapButtonWidget *source;
    void *context;
    RecordSmpButtonWrapButtonWidget *result;

    source = Node_FindWidgetByResourceId(Node_GetScreenData(GetMenuScreenOwner()), widgetResourceId & 0xFFFF);
    context = Node_GetScreenData(GetMenuScreenOwner());
    result = Cache_AllocateMemory(68);
    XPlus_FillBytes(result, 0, 68);
    *(Header44 *)result = *(Header44 *)source;
    result->kind = 2913;
    *(InstanceHdr *)&result->fields_2C = *(InstanceHdr *)&source->fields_2C;
    Node_WrapNodeInParent(source, result);
    source->resource = -1;
    Node_ReplaceNodeRefs(context, source, result);
}

void SmpButton_EnsureButtonWrapper(RecordSmpButtonEnsureButtonWrapper *source) {
    void *context;
    RecordSmpButtonEnsureButtonWrapper *result;

    if (source->kind == 2913) {
        return;
    }
    context = Node_GetScreenData(GetMenuScreenOwner());
    result = Cache_AllocateMemory(68);
    XPlus_FillBytes(result, 0, 68);
    *(Header44 *)result = *(Header44 *)source;
    result->kind = 2913;
    *(InstanceHdr *)&result->fields_2C = *(InstanceHdr *)&source->fields_2C;
    Node_WrapNodeInParent(source, result);
    source->resource = -1;
    Node_ReplaceNodeRefs(context, source, result);
}

s32 SmpButton_DispatchButtonEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_buttonWidgetEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 320
    if (row->handler != 0) {
#endif
#line 321
        do {
            if (row->event == eventId) {
                actor_kind = ((struct MenuActorInputView *) ((char *) widget))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, MenuElementHandler)(widget, eventId, eventData0, eventData1, eventData2);
#else
#line 325
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
#endif
#line 326
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 329
        } while (row->handler != 0);
#endif
#line 330
    }
    return 0;
}

void SmpButton_DrawButtonWidget(Shared_Item *widget, Args args) {
    QuadN64EngDrawNumericWidgetChildren first;
    QuadN64EngDrawNumericWidgetChildren basis;
    QuadN64EngDrawNumericWidgetChildren value;
    QuadN64EngDrawNumericWidgetChildren transformed;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&first, &basis, widget, &args) != 0) {
        if ((widget->flags & 0x200) != 0) {
            N64Eng_GetClipBounds(&value.x, &value.z, &value.y, &value.w);
            transformed = value;
            Node_ClampRectToClip(&transformed, &basis);
            N64Eng_SetClipBounds(transformed.x, transformed.z,
                          transformed.y, transformed.w);
            changed = 1;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_DrawVisibleSiblings(GUEST_GET(widget->label, void *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 351
        Widget_DrawVisibleSiblings(widget->label, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 352
        if (changed != 0) {
            N64Eng_SetClipBounds(value.x, value.z, value.y, value.w);
        }
    }
}

/* Walks the item list at offset 8 of a menu and sets the byte at offset 0x10 of every item
   whose kind at 0xE is not 8 to 100. Returns zero. */




s32 SmpButton_DimButtonItems(struct SmpControlItemListView *menu) {
    struct SmpControlItemView *item;

#if __SIZEOF_POINTER__ > 4
    for (item = GUEST_GET(menu->items, struct SmpControlItemView *); item != 0; item = GUEST_GET(item->next, struct SmpControlItemView *)) {
#else
#line 367
    for (item = menu->items; item != 0; item = item->next) {
#endif
#line 368
        if (item->kind != 8) {
            item->alpha = 100;
        }
    }
    return 0;
}

/* Walks the item list at offset 8 of a menu and sets the byte at offset 0x10 of every item
   whose kind at 0xE is not 8 to 200. Returns zero. */




s32 SmpButton_HighlightButtonItems(struct SmpControlItemListView *menu) {
    struct SmpControlItemView *item;

#if __SIZEOF_POINTER__ > 4
    for (item = GUEST_GET(menu->items, struct SmpControlItemView *); item != 0; item = GUEST_GET(item->next, struct SmpControlItemView *)) {
#else
#line 384
    for (item = menu->items; item != 0; item = item->next) {
#endif
#line 385
        if (item->kind != 8) {
            item->alpha = 200;
        }
    }
    return 0;
}

s32 SmpButton_DimButtonItemsWithSound(MenuOverlayOwnerView *button) {
    void *p;

    if (n64c_menu_focus_tick_audible()) SoundElement_PlayFlatSound(3700);
#if __SIZEOF_POINTER__ > 4
    p = GUEST_GET(button->root, void *);
#else
#line 396
    p = button->root;
#endif
#line 397
    if (p != 0) {
        do {
            if ((u16)((NodeMenuCreateOverlayNode *)p)->kind != 8) {
                ((NodeMenuCreateOverlayNode *)p)->alpha = 100;
            }
#if __SIZEOF_POINTER__ > 4
            p = GUEST_PTR(((NodeMenuCreateOverlayNode *)p)->words_00[1], NodeMenuCreateOverlayNode *);
#else
#line 402
            p = (NodeMenuCreateOverlayNode *)((NodeMenuCreateOverlayNode *)p)->words_00[1];
#endif
#line 403
        } while (p != 0);
    }
    return 0;
}

int SmpButton_DestroyButtonController(void *object)
{
    Cache_FreeMemory(object);
    return 0;
}

#if defined(VERSION_US)
unsigned int k_SmpButtonEncodedWords[1] = {
    0x4D4F5645,
};
#endif

#if defined(VERSION_DE)
unsigned int func_8041B5BC_de_padding_1815DC[1] = {
    0x00000000,
};
#endif

#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/INTEGERSTATE530.H"
#include "TYPES.H"
#include "MATH/SM_SMNGR.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CALLBACK.H"
#include "PORT/MENU_WIDGET_KINDS.H"

/* 800CA60C_5.CPP */
/* ROM-grounded us-rev1 data; explicit withholding in other holders. */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_primaryScreenEventTickScale = 408F400000000000 = 1000.0 */
const double k_SmSmngrEncodedWords[1] = {
    1000.0,
};

/* 80297CD0.CPP */
/* Moves the focus of the current screen's selected widget in a direction (5 to 8 following its first, second, third or fourth link) past linked widgets flagged 0x100, and selects the first unflagged one through Menu_SetFocusedElement. */

extern void Menu_SetFocusedElement(s32 id);

void MoveMenuFocus(s32 direction) {
    Widget *widget;
    Widget **links;
    s32 id;

#if __SIZEOF_POINTER__ > 4
    widget = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].focus, Widget *);
#else
#line 29
    widget = (Widget *)g_screenManager->screens[g_screenManager->current].focus;
#endif
#line 30
    id = -1;
    if (widget == 0 || !(widget->flags & 0x10)) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    {
        N64cGuestPtr *glinks = widget->links;
        switch (direction) {
        case 5:
            while (GUEST_GET_WORD(glinks[0]) != 0) {
                widget = GUEST_GET(glinks[0], Widget *);
                if (!(widget->flags & 0x100)) {
                    goto found;
                }
                glinks = widget->links;
            }
            break;
        case 6:
            while (GUEST_GET_WORD(glinks[1]) != 0) {
                widget = GUEST_GET(glinks[1], Widget *);
                glinks = widget->links;
                if (!(widget->flags & 0x100)) {
                    goto found;
                }
            }
            break;
        case 7:
            while (GUEST_GET_WORD(glinks[2]) != 0) {
                widget = GUEST_GET(glinks[2], Widget *);
                glinks = widget->links;
                if (!(widget->flags & 0x100)) {
                    goto found;
                }
            }
            break;
        found:
            id = widget->id;
            break;
        case 8:
            while (GUEST_GET_WORD(glinks[3]) != 0) {
                widget = GUEST_GET(glinks[3], Widget *);
                glinks = widget->links;
                if (!(widget->flags & 0x100)) {
                    goto found;
                }
            }
            break;
        }
    }
#else
#line 34
    links = widget->links; /* read once the screen has a focused widget: with none, the original's load is unused */
    switch (direction) {
    case 5:
        while (links[0] != 0) {
            widget = links[0];
            if (!(widget->flags & 0x100)) {
                goto found;
            }
            links = widget->links;
        }
        break;
    case 6:
        while (links[1] != 0) {
            widget = links[1];
            links = widget->links;
            if (!(widget->flags & 0x100)) {
                goto found;
            }
        }
        break;
    case 7:
        while (links[2] != 0) {
            widget = links[2];
            links = widget->links;
            if (!(widget->flags & 0x100)) {
                goto found;
            }
        }
        break;
    found:
        id = widget->id;
        break;
    case 8:
        while (links[3] != 0) {
            widget = links[3];
            links = widget->links;
            if (!(widget->flags & 0x100)) {
                goto found;
            }
        }
        break;
    }
#endif
#line 76
    if (id >= 0) {
        Menu_SetFocusedElement(id);
    }
}

extern Element *FindMenuElement(s32);
extern void MarkMenuEventHandled(void);
extern void SmXlate_SwitchScreen(s32);

static inline s32 eventCategory(u32 event) {
    if (event < 3584) return 0;
    if (event - 4096 < 4096) return 1;
    if (event - 3584 < 512) return 2;
    if (event - 16384 < 16384) return 3;
    return 0;
}

/* Unhandled default events return zero, regardless of earlier callback results. */
static inline s32 defaultElementEvent(Element *element, s32 event, s32 argument) {
    s32 result;
    s32 fallbackCategory;
    result = 0;
    fallbackCategory = eventCategory(event);
    switch (fallbackCategory) {
    case 0:
        switch (event) {
        case 5: case 6: case 7: case 8:
            if (argument == 1) MoveMenuFocus(event);
            break;
        case 1:
            if ((element->flags & 0x10) && element->linked_id) {
                MarkMenuEventHandled();
                SmXlate_SwitchScreen(element->linked_id);
            }
            break;
        case 2:
            if (g_screenManager->current > 0) Menu_ReturnToPreviousScreen();
            break;
        case 15:
            result = 0;
            Widget_SetWidgetFlag40(element, 1);
            break;
        case 16:
            result = 0;
            Widget_SetWidgetFlag40(element, 0);
            break;
        default:
            result = 0;
            break;
        }
        break;
    case 1: result = 0; break;
    case 2: result = 0; break;
    case 3: result = 0; break;
    }    return result;
}

/* Sends an event to element id (-1: the screen owner itself) through the owner, the element and its kind handler;
 * the first that sets the handled flag wins, otherwise the default actions run. */
s32 DispatchElementEvent(s32 id, s32 event, s32 value, s32 argument, s32 context)
{
    Element *element, *owner, *current;
    MenuElementHandler kindHandler, handler;
    s32 result, category, previous;
    s32 direct;
    s32 *handled;

    result = 0;
    element = 0;
    kindHandler = 0;
    direct = 0;
    if (event != 3593) g_menuEventCount++;
    handled = &g_screenManager->handled;
    category = eventCategory(event);
    owner = Node_GetScreenData(GetMenuScreenOwner());
    if (id == -1) {
        direct = 1;
        element = owner;
    }
    if (!direct) {
        element = FindMenuElement(id);
        if (!element) return 0;
        kindHandler = FindKindHandler(element->kind);
        if (!kindHandler) {
            switch (eventCategory(event)) {
            case 0:
                switch (event) {
                case 5: case 6: case 7: case 8:
                    if (argument == 1) MoveMenuFocus(event);
                    break;
                case 1:
                    if ((element->flags & 0x10) && element->linked_id) {
                        MarkMenuEventHandled();
                        SmXlate_SwitchScreen(element->linked_id);
                    }
                    break;
                case 2:
                    if (g_screenManager->current > 0) Menu_ReturnToPreviousScreen();
                    break;
                case 15:
                    Widget_SetWidgetFlag40(element, 1);
                    break;
                case 16:
                    Widget_SetWidgetFlag40(element, 0);
                    break;
                default:
                    return 0;
                }
                break;
            case 1:
                return 0;
            case 2:
                return 0;
            case 3:
                return 0;
            }
            return 0;
        }
    }

    previous = *handled;
    *handled = 0;
    if (!direct && event == 1 && kindHandler && (element->flags & 0x100) == 0 &&
        (element->kind == MENU_KIND_SLIDER || element->kind == MENU_KIND_LIST || element->kind == MENU_KIND_NUMERIC)) {
        result = kindHandler(element, event, value, argument, context);
        if (*handled == 1) {
            *handled = previous;
            return result;
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(owner->handler)) result = GUEST_GET_CB(owner->handler, MenuElementHandler)(element, event, value, argument, context);
#else
#line 198
    if (owner->handler) result = owner->handler(element, event, value, argument, context);
#endif
#line 199
    if (*handled == 1) { *handled = previous; return result; }
    if (!direct) {
        if (category != 2) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(owner->handler)) result = GUEST_GET_CB(owner->handler, MenuElementHandler)(owner, event, value, argument, context);
#else
#line 202
            if (owner->handler) result = owner->handler(owner, event, value, argument, context);
#endif
#line 203
            if (*handled == 1) { *handled = previous; return result; }
        }
        current = FindMenuElement(id);
        handler = 0;
#if __SIZEOF_POINTER__ > 4
        if (current) handler = GUEST_GET_CB(current->handler, MenuElementHandler);
#else
#line 207
        if (current) handler = current->handler;
#endif
#line 208
        if (handler) result = handler(element, event, value, argument, context);
        if (*handled == 1) { *handled = previous; return result; }
        if (kindHandler) result = kindHandler(element, event, value, argument, context);
        if (*handled == 1) { *handled = previous; return result; }
    }
    result = defaultElementEvent(element, event, argument);

    *handled = previous;
    return result;
}

extern void Smos_DispatchDescendantScreenEvent(ScreenEventTreeNode *, s32, s32, s32, s32, s32);
static inline s32 Menu_GetDispatchCategory(u32 code) {
    if (code < 3584) return 0;
    if (code - 4096 < 4096) return 1;
    if (code - 3584 < 512) return 2;
    if (code - 16384 < 16384) return 3;
    return 0;
}
static inline s32 Menu_DispatchDefaultEvent(Element *element, s32 event, s32 argument) {
    s32 result = 0;
    switch (Menu_GetDispatchCategory(event)) {
    case 0:
        switch (event) {
        case 5: case 6: case 7: case 8:
            if (argument == 1) MoveMenuFocus(event);
            break;

        case 1:
            if ((element->flags & 0x10) && element->linked_id != 0) {
                MarkMenuEventHandled();
                SmXlate_SwitchScreen(element->linked_id);
            }
            break;
        case 2:
            if (g_screenManager->current > 0) Menu_ReturnToPreviousScreen();
            break;
        case 15: result = 0; Widget_SetWidgetFlag40(element, 1); break;
        case 16: result = 0; Widget_SetWidgetFlag40(element, 0); break;
        default: result = 0; break;
        }
        break;
    case 1:
        result = 0;
        break;
    case 2:
        result = 0;
        break;
    case 3:
        result = 0;
        break;
    }
    return result;
}
static inline void Menu_DispatchChildEvents(Element *element, s32 event, s32 value, s32 argument, s32 context) {
    ScreenManager *tree;
    s32 treeSaved;
    s32 *treeHandled;
    if (element != 0) {
        tree = g_screenManager;
        treeHandled = &tree->handled;
        treeSaved = tree->handled;
        tree->handled = 0;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(element->left)!= 0) Smos_DispatchDescendantScreenEvent(GUEST_GET(element->left, ScreenEventTreeNode *), event, value, argument, context, 1);
#else
#line 271
        if (element->left != 0) Smos_DispatchDescendantScreenEvent(element->left, event, value, argument, context, 1);
#endif
#line 272
#if __SIZEOF_POINTER__ > 4
        if (tree->handled == 0 && GUEST_GET_WORD(element->right)!= 0) Smos_DispatchDescendantScreenEvent(GUEST_GET(element->right, ScreenEventTreeNode *), event, value, argument, context, 1);
#else
#line 272
        if (tree->handled == 0 && element->right != 0) Smos_DispatchDescendantScreenEvent(element->right, event, value, argument, context, 1);
#endif
#line 273
        *treeHandled = treeSaved;
    }
}
/* Sends an event through the menu callback, the current screen's primary element and (recurse) its child
 * trees, restoring each dispatcher's handled flag; unhandled events get the default actions. */
s32 DispatchCurrentScreenEvent(s32 recurse, s32 event, s32 value, s32 argument, s32 context)
{
    ScreenManager *table = g_screenManager;
    s32 *handledFlag = &table->handled;
#if __SIZEOF_POINTER__ > 4
    Element *element = GUEST_GET(GUEST_GET(table->screens, ScreenEntry *)[table->current].primary, Element *);
#else
#line 282
    Element *element = table->screens[table->current].primary;
#endif
#line 283
    MenuElementHandler handler;
    s32 result = 0;
    s32 saved, handled;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(table->callback)!= 0) {
#else
#line 286
    if (table->callback != 0) {
#endif
#line 287
        saved = table->handled;
        table->handled = 0;
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET_CB(table->callback, s32 (*)(s32, s32, s32, s32))(event, value, argument, context);
#else
#line 289
        result = table->callback(event, value, argument, context);
#endif
#line 290
        handled = table->handled;
        table->handled = saved;
        if (handled == 1) return result;
    }
#if __SIZEOF_POINTER__ > 4
    handler = GUEST_GET_CB(GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, struct Element *)->handler, MenuElementHandler);
#else
#line 294
    handler = g_screenManager->screens[g_screenManager->current].primary->handler;
#endif
#line 295
    if (handler != 0) {
        saved = *handledFlag;
        *handledFlag = 0;
        result = handler(element, event, value, argument, context);
        if (*handledFlag == 1) {
            *handledFlag = saved;
            return result;
        }
        *handledFlag = saved;
    }
    if (recurse != 0) {
        saved = *handledFlag;
        *handledFlag = 0;
        Menu_DispatchChildEvents(element, event, value, argument, context);
        if (*handledFlag == 1) {
            *handledFlag = saved;
            return result;
        }
        *handledFlag = saved;
    }
    result = Menu_DispatchDefaultEvent(element, event, argument);
    return result;
}

/* The screen a range event is being handed to, -1 outside one. A host static, never guest memory, so the 32 bit and 64 bit
 * builds keep the same RDRAM. */
static s32 s_rangeDispatchScreen = -1;

/* Whether the screen whose handler the range event is reaching is the top of the stack. A screen under an overlay (an
 * Options page opened over the Trials catalogue) still gets every range event, and its 3D previews draw after every
 * widget of the stack, so they would show through the page above. Such a draw asks first. */
s32 Menu_IsDispatchingTopScreen(void) {
    return s_rangeDispatchScreen < 0 || s_rangeDispatchScreen >= g_screenManager->current;
}

/* Sends an event to every screen from lowIndex to the current one: the menu callback first, then each screen's
 * primary element handler, its child trees (recurse) and the default actions, restoring the handled flags. */
s32 DispatchScreenRangeEvent(s32 recurse, s32 event, s32 value, void *argument, s32 context) {
    ScreenManager *table = g_screenManager;
    s32 *handledFlag = &table->handled;
    Element *element;
    MenuElementHandler handler;
    s32 result = 0;
    s32 saved;
    s32 first, last;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(table->callback)!= 0) {
#else
#line 329
    if (table->callback != 0) {
#endif
#line 330
        saved = table->handled;
        table->handled = 0;
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET_CB(table->callback, s32 (*)(s32, s32, s32, s32))(event, value, GUEST_WORD(s32, argument), context);
#else
#line 332
        result = table->callback(event, value, (s32)argument, context);
#endif
#line 333
        if (table->handled == 1) {
            table->handled = saved;
            return result;
        }
        table->handled = saved;
    }
    first = g_screenManager->lowIndex;
    last = g_screenManager->current;
    for (; first <= last; first++) {
        switch (event) {
        case 3585:
        case 3586:
#if __SIZEOF_POINTER__ > 4
            value = GUEST_WORD(s32, &GUEST_GET(g_screenManager->screens, ScreenEntry *)[first].data);
#else
#line 345
            value = (s32)&g_screenManager->screens[first].data;
#endif
#line 346
            break;
        }
#if __SIZEOF_POINTER__ > 4
        element = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[first].primary, Element *);
#else
#line 348
        element = g_screenManager->screens[first].primary;
#endif
#line 349
#if __SIZEOF_POINTER__ > 4
        handler = GUEST_GET_CB(element->handler, MenuElementHandler);
#else
#line 349
        handler = element->handler;
#endif
#line 350
        if (handler != 0) {
            saved = *handledFlag;
            *handledFlag = 0;
            s_rangeDispatchScreen = first;
#if __SIZEOF_POINTER__ > 4
            result = handler(element, event, value, GUEST_WORD(s32, argument), context);
#else
#line 353
            result = handler(element, event, value, (s32)argument, context);
#endif
            s_rangeDispatchScreen = -1;
#line 354
            if (*handledFlag == 1) {
                *handledFlag = saved;
                return result;
            }
            *handledFlag = saved;
        }
        if (recurse != 0) {
#if __SIZEOF_POINTER__ > 4
            g_dispatchingScreenOwner = GUEST_GET(g_screenManager->screens, ScreenEntry *)[first].owner;
#else
#line 361
            g_dispatchingScreenOwner = g_screenManager->screens[first].owner;
#endif
#line 362
            saved = *handledFlag;
            *handledFlag = 0;
#if __SIZEOF_POINTER__ > 4
            Menu_DispatchChildEvents(element, event, value, GUEST_WORD(s32, argument), context);
#else
#line 364
            Menu_DispatchChildEvents(element, event, value, (s32)argument, context);
#endif
#line 365
            g_dispatchingScreenOwner = -1;
            if (*handledFlag == 1) {
                *handledFlag = saved;
                return result;
            }
            *handledFlag = saved;
        }
#if __SIZEOF_POINTER__ > 4
        result = Menu_DispatchDefaultEvent(element, event, GUEST_WORD(s32, argument));
#else
#line 372
        result = Menu_DispatchDefaultEvent(element, event, (s32)argument);
#endif
#line 373
    }
    return result;
}

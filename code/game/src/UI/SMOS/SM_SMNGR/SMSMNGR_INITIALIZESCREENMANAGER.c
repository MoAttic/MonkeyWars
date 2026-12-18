#include "MATH/N64_ENG.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/CALLBACK.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/WIDGETRECAT34.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_OPENRESOURCEARCHIVE.H"
#include "MATH/SMSMNGR_INITIALIZESCREENMANAGER.H"
#include "RESMGR/STREAM.H"
#include "MATH/math_controller_events.H"
#include "MATH/SM_SMNGR.H"
#include "RESMGR/resmgr_string_memory.H"
#include "MATH/MENU.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"

/* Refreshes the selected entry and updates its interface state. */


 /* extern */
                               /* extern */


/* Dispatches a pending menu event and clears its pending state. */


 /* extern */

 /* extern */
void Stream_DrainResourceWork(void);

 /* extern */


/* Initialises the interface system for a number of screens: resets the input state and display, allocates and clears the 0x544-byte interface state in g_screenManager with its 64 widget slots, its 900-byte object cache and its screen table, records the screen count, a 4000 limit and the frame duration from N64Eng_GetTimeSeconds, resets the focus and paging fields, and registers fonts 9 and 11. */









extern void *Cache_AllocateMemory(s32 size);


/* Returns the object loaded for an identifier in the current context: reuses a cached entry whose context and identifier match and whose object still carries that identifier, and otherwise loads it through Node_FindWidgetByResourceId, counts the load in g_menuElementLoadCount with its high-water mark in g_menuElementLoadPeak, and records it while the cache holds fewer than 75 entries. */







void SmSmngr_InitializeCurrentScreen(void) {
#if __SIZEOF_POINTER__ > 4
    void *(*callback2Value)(s32);
    s32 current;
    s32 param;
    void *handler;
    current = g_screenManager->current;
    callback2Value = GUEST_GET_CB(g_screenManager->callback2, void *(*)(s32));
    param = GUEST_GET(g_screenManager->screens, ScreenEntry *)[current].owner;
    if (callback2Value != NULL) {
        handler = callback2Value(param);
        GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[current].primary, struct ObjRecAt40V1 *)->value =
            (s32)n64c_callback_register((void (*)(void))handler);
    }
#else
#line 62
    s32 (*callback2Value)(s32);
    s32 current;
    s32 value, param;
    current = g_screenManager->current;
    callback2Value = g_screenManager->callback2;
    param = g_screenManager->screens[current].owner;
    if (callback2Value != NULL) {
        value = callback2Value(param);
        ((struct ObjRecAt40V1 *)g_screenManager->screens[current].primary)->value = value;
    }
#endif
#line 72
    DispatchCurrentScreenEvent(1, 3590, 0, 0, 0);
    DispatchCurrentScreenEvent(1, 3591, 0, 0, 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_screenManager->screens, ScreenEntry *)[current].data.readPosition = 0;
#else
#line 74
    g_screenManager->screens[current].data.readPosition = 0;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    DispatchCurrentScreenEvent(1, 3586, GUEST_WORD(s32, &GUEST_GET(g_screenManager->screens, ScreenEntry *)[current].data), 0, 0);
#else
#line 75
    DispatchCurrentScreenEvent(1, 3586, GUEST_WORD(int, &g_screenManager->screens[current].data), 0, 0);
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
    StreamBufferFree(&GUEST_GET(g_screenManager->screens, ScreenEntry *)[current].data);
#else
#line 76
    StreamBufferFree(&g_screenManager->screens[current].data);
#endif
#line 77
}

extern void n64c_menu_screen_leave(int leaving); /* the focus leave of a screen on its way out ticks nothing */
int SmSmngr_DeactivateCurrentScreen(int screenOwner) {
 int index,event,result; MenuActorInputView *item; int (*callback)(int,int,int,int);
 index=g_screenManager->current;
 if(index>=0 && g_screenManager->screenChangePending) {
#if __SIZEOF_POINTER__ > 4
 item=GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[index].focus, MenuActorInputView *);
#else
#line 83
 item=(MenuActorInputView *)g_screenManager->screens[index].focus;
#endif
#line 84
 if(item) { n64c_menu_screen_leave(1); Menu_RouteElementEvent(item->input,16,0,0,0); n64c_menu_screen_leave(0); }
 event=screenOwner;
 Stream_DrainResourceWork();
 if(g_screenManager->current != -1) {
#if __SIZEOF_POINTER__ > 4
 callback=GUEST_GET_CB(g_screenManager->callback, int (*)(int,  int,  int,  int));
#else
#line 88
 callback=g_screenManager->callback;
#endif
#line 89
 if(callback) {
 screenOwner=g_screenManager->handled;
 g_screenManager->handled=0;
 callback(3587,event,0,0);
 result=g_screenManager->handled;
 if(result==1) { g_screenManager->handled=screenOwner; goto done; }
 g_screenManager->handled=screenOwner;
 }
 DispatchCurrentScreenEvent(1,3587,event,0,0);
 }
 done:
 g_screenManager->screenChangePending=0;
 }
 return 1;
}

void SmSmngr_InitializeScreenManager(s32 screenCount, s32 value) {
    s32 i;
    f64 frames;

    g_dispatchingScreenOwner = -1;
    N64Eng_GetScreenSize(&g_screenDrawWidth, &g_screenDrawHeight);
    Node_InitializeResourceState();
    Node_SetDisplayClipBounds(g_screenDrawWidth, g_screenDrawHeight);
    Controller_AllocateControllerContext();
    g_menuEventCount = 0;
#if __SIZEOF_POINTER__ > 4
/* manual-region: screen-manager-set */
    g_screenManagerWord = GUEST_WORD(u32, Cache_AllocateMemory(1348));
#else
#line 115
    g_screenManager = Cache_AllocateMemory(1348);
#endif
#line 116
    XPlus_FillBytes(g_screenManager, 0, 1348);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(g_screenManager->callback2, GUEST_CALLBACK(value, s32 (*)(s32)));
#else
#line 117
    g_screenManager->callback2 = (s32 (*)(s32))value;
#endif
#line 118
    g_screenManager->limit = 4000;
    {
        struct MenuHandlerEntry *slot = g_screenManager->handlers;
        s32 *ids = &g_screenManager->handlers[0].id;
        for (i = 0; i < 64; slot++, i++, ids += 5) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(slot->override_handler, 0);
#else
#line 123
            slot->override_handler = 0;
#endif
#line 124
            *ids = -1;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(slot->default_handler, 0);
#else
#line 125
            slot->default_handler = 0;
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(slot->draw_handler, 0);
#else
#line 126
            slot->draw_handler = 0;
#endif
#line 127
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_screenManager->cache, Cache_AllocateMemory(900));
#else
#line 129
    g_screenManager->cache = Cache_AllocateMemory(900);
#endif
#line 130
#if __SIZEOF_POINTER__ > 4
    XPlus_FillBytes(GUEST_GET(g_screenManager->cache, void *), 0, 900);
#else
#line 130
    XPlus_FillBytes(g_screenManager->cache, 0, 900);
#endif
#line 131
    g_screenManager->cacheCount = 0;
    frames = N64Eng_GetTimeSeconds() * g_screenManagerFrameScale;
    g_screenManager->screenCount = screenCount;
    g_screenManager->frames = frames;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_screenManager->screens, Cache_AllocateMemory(screenCount * 28));
#else
#line 135
    g_screenManager->screens = Cache_AllocateMemory(screenCount * 28);
#endif
#line 136
#if __SIZEOF_POINTER__ > 4
    XPlus_FillBytes(GUEST_GET(g_screenManager->screens, void *), 0, screenCount * 28);
#else
#line 136
    XPlus_FillBytes(g_screenManager->screens, 0, screenCount * 28);
#endif
#line 137
    g_menuScreenOwnerOverride = 0;
    g_screenManager->current = -1;
    g_screenManager->focus = -1;
    g_screenManager->eventArgument0 = 0;
    g_screenManager->eventArgument1 = 0;
    g_screenManager->paging = 1;
    SmSmngr_RegisterElementHandlers(9, Menu_KindNineDrawHandlerAddress, Menu_KindNineEventHandlerAddress, 1);
    SmSmngr_RegisterElementHandlers(11, Menu_KindElevenDrawHandlerAddress, Menu_KindElevenEventHandlerAddress, 1);
}

Element *FindMenuElement(s32 id) {
    Element *object;
    s32 context;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    context = GUEST_WORD(s32, Node_GetScreenData(GetMenuScreenOwner()));
#else
#line 152
    context = (s32)Node_GetScreenData(GetMenuScreenOwner());
#endif
#line 153
    for (i = 0; i < g_screenManager->cacheCount; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[i].context == context && GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[i].id == id
#else
#line 154
        if (g_screenManager->cache[i].context == context && g_screenManager->cache[i].id == id
#endif
#line 155
#if __SIZEOF_POINTER__ > 4
            && GUEST_GET_WORD(GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[i].object)!= 0 && GUEST_GET(GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[i].object, struct Element *)->id == id) {
#else
#line 155
            && g_screenManager->cache[i].object != 0 && g_screenManager->cache[i].object->id == id) {
#endif
#line 156
#if __SIZEOF_POINTER__ > 4
            return GUEST_GET(GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[i].object, Element *);
#else
#line 156
            return g_screenManager->cache[i].object;
#endif
#line 157
        }
    }
#if __SIZEOF_POINTER__ > 4
    object = (Element *)Node_FindWidgetByResourceId(GUEST_PTR(context, struct Tree *), id & 0xFFFF);
#else
#line 159
    object = (Element *)Node_FindWidgetByResourceId((struct Tree *)context, id & 0xFFFF);
#endif
#line 160
    g_menuElementLoadCount++;
    if (g_menuElementLoadPeak < g_menuElementLoadCount) {
        g_menuElementLoadPeak = g_menuElementLoadCount;
    }
    if (g_screenManager->cacheCount < 75) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[g_screenManager->cacheCount].id = id;
#else
#line 165
        g_screenManager->cache[g_screenManager->cacheCount].id = id;
#endif
#line 166
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[g_screenManager->cacheCount].object, object);
#else
#line 166
        g_screenManager->cache[g_screenManager->cacheCount].object = object;
#endif
#line 167
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_screenManager->cache, struct MenuObjectContextEntry *)[g_screenManager->cacheCount].context = context;
#else
#line 167
        g_screenManager->cache[g_screenManager->cacheCount].context = context;
#endif
#line 168
        g_screenManager->cacheCount++;
    }
    return object;
}

/* Registers a widget handler under an identifier, reusing its slot or the first free one, or clears that slot when no handler is given. */
void SmSmngr_RegisterElementHandlers(s32 id, MenuElementHandler eventHandler, MenuDrawHandler draw_handler, s32 flags) {
    s32 slot = -1;
    s32 i;

    for (i = 0; i < 64; i++) {
        if (g_screenManager->handlers[i].id == id) {
            slot = i;
            break;
        }
        if (g_screenManager->handlers[i].id == -1 && slot == -1) {
            slot = i;
        }
    }
    if (eventHandler != 0) {
        g_screenManager->handlers[slot].id = id;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_CB(g_screenManager->handlers[slot].default_handler, eventHandler);
#else
#line 189
        g_screenManager->handlers[slot].default_handler = eventHandler;
#endif
#line 190
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_CB(g_screenManager->handlers[slot].draw_handler, draw_handler);
#else
#line 190
        g_screenManager->handlers[slot].draw_handler = draw_handler;
#endif
#line 191
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(g_screenManager->handlers[slot].override_handler, 0);
#else
#line 191
        g_screenManager->handlers[slot].override_handler = 0;
#endif
#line 192
        g_screenManager->handlers[slot].flags = flags;
    } else {
        g_screenManager->handlers[slot].id = -1;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(g_screenManager->handlers[slot].default_handler, 0);
#else
#line 195
        g_screenManager->handlers[slot].default_handler = 0;
#endif
#line 196
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(g_screenManager->handlers[slot].draw_handler, 0);
#else
#line 196
        g_screenManager->handlers[slot].draw_handler = 0;
#endif
#line 197
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(g_screenManager->handlers[slot].override_handler, 0);
#else
#line 197
        g_screenManager->handlers[slot].override_handler = 0;
#endif
#line 198
    }
}

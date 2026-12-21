#include "MATH/CORE_ENG.H"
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


/* Initialises the interface system for a number of screens: resets the input state and display, allocates and clears the 0x544-byte interface state in g_screenManager with its 64 widget slots, its 900-byte object cache and its screen table, records the screen count, a 4000 limit and the frame duration from Frontend_GetTimeSeconds, resets the focus and paging fields, and registers fonts 9 and 11. */









extern void *Cache_AllocateMemory(s32 size);


/* Returns the object loaded for an identifier in the current context: reuses a cached entry whose context and identifier match and whose object still carries that identifier, and otherwise loads it through Node_FindWidgetByResourceId, counts the load in g_menuElementLoadCount with its high-water mark in g_menuElementLoadPeak, and records it while the cache holds fewer than 75 entries. */







void SmSmngr_InitializeCurrentScreen(void) {
    void *(*callback2Value)(s32);
    s32 current;
    s32 param;
    void *handler;
    current = g_screenManager->current;
    callback2Value = ((void *(*)(s32))(g_screenManager->callback2));
    param = ((ScreenEntry *)(g_screenManager->screens))[current].owner;
    if (callback2Value != NULL) {
        handler = callback2Value(param);
        ((Element *)(((ScreenEntry *)(g_screenManager->screens))[current].primary))->handler =
            handler;
    }
#line 72
    DispatchCurrentScreenEvent(1, 3590, 0, 0, 0);
    DispatchCurrentScreenEvent(1, 3591, 0, 0, 0);
    ((ScreenEntry *)(g_screenManager->screens))[current].data.readPosition = 0;
#line 75
    DispatchCurrentScreenEvent(1, 3586, ((s32)(&((ScreenEntry *)(g_screenManager->screens))[current].data)), 0, 0);
#line 76
    StreamBufferFree(&((ScreenEntry *)(g_screenManager->screens))[current].data);
#line 77
}

extern void UI_MenuScreenLeave(int leaving); /* the focus leave of a screen on its way out ticks nothing */
int SmSmngr_DeactivateCurrentScreen(int screenOwner) {
 int index,event,result; MenuActorInputView *item; int (*callback)(int,int,int,int);
 index=g_screenManager->current;
 if(index>=0 && g_screenManager->screenChangePending) {
 item=((MenuActorInputView *)(((ScreenEntry *)(g_screenManager->screens))[index].focus));
#line 84
 if(item) { UI_MenuScreenLeave(1); Menu_RouteElementEvent(item->input,16,0,0,0); UI_MenuScreenLeave(0); }
 event=screenOwner;
 Stream_DrainResourceWork();
 if(g_screenManager->current != -1) {
 callback=((int (*)(int,  int,  int,  int))(g_screenManager->callback));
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

void SmSmngr_InitializeScreenManager(s32 screenCount, void *(*lookup)(s32)) {
    s32 i;
    f64 frames;

    g_dispatchingScreenOwner = -1;
    ENG_GetScreenSize(&g_screenDrawWidth, &g_screenDrawHeight);
    Node_InitializeResourceState();
    Node_SetDisplayClipBounds(g_screenDrawWidth, g_screenDrawHeight);
    Controller_AllocateControllerContext();
    g_menuEventCount = 0;
/* manual-region: screen-manager-set */
    g_screenManager = Cache_AllocateMemory(sizeof *g_screenManager);
#line 116
    XPlus_FillBytes(g_screenManager, 0, sizeof *g_screenManager);
    g_screenManager->callback2 = lookup;
#line 118
    g_screenManager->limit = 4000;
    {
        struct MenuHandlerEntry *slot = g_screenManager->handlers;
        for (i = 0; i < 64; slot++, i++) {
            ((slot->override_handler) = (void *)(0));
#line 124
            slot->id = -1;
            ((slot->default_handler) = (void *)(0));
#line 126
            ((slot->draw_handler) = (void *)(0));
#line 127
        }
    }
    ((g_screenManager->cache) = (Cache_AllocateMemory(75 * sizeof(struct MenuObjectContextEntry))));
#line 130
    XPlus_FillBytes(((void *)(g_screenManager->cache)), 0, 75 * sizeof(struct MenuObjectContextEntry));
#line 131
    g_screenManager->cacheCount = 0;
    frames = Frontend_GetTimeSeconds() * g_screenManagerFrameScale;
    g_screenManager->screenCount = screenCount;
    g_screenManager->frames = frames;
    ((g_screenManager->screens) = (Cache_AllocateMemory(screenCount * sizeof(ScreenEntry))));
#line 136
    XPlus_FillBytes(((void *)(g_screenManager->screens)), 0, screenCount * sizeof(ScreenEntry));
#line 137
    g_menuScreenOwnerOverride = 0;
    g_screenManager->current = -1;
    g_screenManager->focus = -1;
    g_screenManager->eventArgument0 = 0;
    g_screenManager->eventArgument1 = 0;
    g_screenManager->paging = 1;
    SmSmngr_RegisterElementHandlers(9, Frontend_ReturnZeroCallback, Frontend_DrawChildListWithClip, 1);
    SmSmngr_RegisterElementHandlers(11, Node_DispatchTypedWidgetEvent, Node_DrawGridListCells, 1);
}

Element *FindMenuElement(s32 id) {
    Element *object;
    void *context;
    s32 i;

    context = Node_GetScreenData(GetMenuScreenOwner());
#line 153
    for (i = 0; i < g_screenManager->cacheCount; i++) {
        if (((struct MenuObjectContextEntry *)(g_screenManager->cache))[i].context == context && ((struct MenuObjectContextEntry *)(g_screenManager->cache))[i].id == id
#line 155
            && ((uintptr_t)(((struct MenuObjectContextEntry *)(g_screenManager->cache))[i].object))!= 0 && ((struct Element *)(((struct MenuObjectContextEntry *)(g_screenManager->cache))[i].object))->id == id) {
#line 156
            return ((Element *)(((struct MenuObjectContextEntry *)(g_screenManager->cache))[i].object));
#line 157
        }
    }
    object = (Element *)Node_FindWidgetByResourceId(((struct Tree *)(context)), id & 0xFFFF);
#line 160
    g_menuElementLoadCount++;
    if (g_menuElementLoadPeak < g_menuElementLoadCount) {
        g_menuElementLoadPeak = g_menuElementLoadCount;
    }
    if (g_screenManager->cacheCount < 75) {
        ((struct MenuObjectContextEntry *)(g_screenManager->cache))[g_screenManager->cacheCount].id = id;
#line 166
        ((((struct MenuObjectContextEntry *)(g_screenManager->cache))[g_screenManager->cacheCount].object) = (object));
#line 167
        ((struct MenuObjectContextEntry *)(g_screenManager->cache))[g_screenManager->cacheCount].context = context;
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
        ((g_screenManager->handlers[slot].default_handler) = (eventHandler));
#line 190
        ((g_screenManager->handlers[slot].draw_handler) = (draw_handler));
#line 191
        ((g_screenManager->handlers[slot].override_handler) = (void *)(0));
#line 192
        g_screenManager->handlers[slot].flags = flags;
    } else {
        g_screenManager->handlers[slot].id = -1;
        ((g_screenManager->handlers[slot].default_handler) = (void *)(0));
#line 196
        ((g_screenManager->handlers[slot].draw_handler) = (void *)(0));
#line 197
        ((g_screenManager->handlers[slot].override_handler) = (void *)(0));
#line 198
    }
}

#include "include_asm.h"

#if defined(VERSION_EU_X)
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
typedef struct EuxDrawScreen { N64cGuestPtr window; s32 overlayNodeId; N64cGuestPtr roots[3]; s32 selection; s32 reservedWord; s32 count; } EuxDrawScreen;
#else
#line 5
typedef struct EuxDrawScreen { void *window; s32 overlayNodeId; void *roots[3]; s32 selection; s32 reservedWord; s32 count; } EuxDrawScreen;
#endif
typedef struct { u8 pad0[0x10]; u8 alpha; } EuxDrawItem;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 7
extern EuxDrawScreen *g_courseOptionsScreen;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern s32 SmpOverlay_CreateOverlayNode(void *, s32);
extern void SmpOverlay_ShowSlotById(void *, s32, s32);
extern void *Node_FindWidgetByResourceId(void *, s32);
extern void Widget_SetWidgetFlag08(void *, s32);
extern s32 Menu_GetPreviousScreenOwner(s32);
extern s32 Join_CountUsedSlots(void);
extern void Join_UpdateJoinRequestDisplay(s32);
extern void Tsmos_ActivateControllerState(void);
/* Builds the pak-draw selection screen: allocates its 0x20-byte state, creates the four rows, hides the pointer item
   when the pad answer is 0x16, collects the three root items and hides their cursors, then shows the cursor of the
   current root. Returns 0. */
s32 Menu_CreateEuxJoinOptions(void *window) {
    EuxDrawScreen *screen;
    EuxDrawItem *item;
    s32 i;

    screen = Cache_AllocateMemory(32);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_courseOptionsScreen, screen);
#else
#line 26
    g_courseOptionsScreen = screen;
#endif
    screen->window = window;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->overlayNodeId = SmpOverlay_CreateOverlayNode(window, 4);
#else
#line 28
    g_courseOptionsScreen->overlayNodeId = SmpOverlay_CreateOverlayNode(window, 4);
#endif
    SmpOverlay_ShowSlotById(window, 0, 909);
    SmpOverlay_ShowSlotById(window, 1, 909);
    SmpOverlay_ShowSlotById(window, 2, 909);
    SmpOverlay_ShowSlotById(window, 3, 909);
    item = Node_FindWidgetByResourceId(window, 911);
    item->alpha = 140;
    if (Menu_GetPreviousScreenOwner(0) == 22) {
        Widget_SetWidgetFlag08(item, 0);
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->reservedWord = 0;
#else
#line 38
    g_courseOptionsScreen->reservedWord = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->selection = 0;
#else
#line 39
    g_courseOptionsScreen->selection = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->roots[0] = Node_FindWidgetByResourceId(window, 912);
#else
#line 40
    g_courseOptionsScreen->roots[0] = Node_FindWidgetByResourceId(window, 912);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->roots[1] = Node_FindWidgetByResourceId(window, 921);
#else
#line 41
    g_courseOptionsScreen->roots[1] = Node_FindWidgetByResourceId(window, 921);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->roots[2] = Node_FindWidgetByResourceId(window, 922);
#else
#line 42
    g_courseOptionsScreen->roots[2] = Node_FindWidgetByResourceId(window, 922);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->count = Join_CountUsedSlots();
#else
#line 43
    g_courseOptionsScreen->count = Join_CountUsedSlots();
#endif
    for (i = 0; i < 3; i++) {
        Join_UpdateJoinRequestDisplay(i);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->roots[i], 918), 0);
#else
#line 46
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_courseOptionsScreen->roots[i], 918), 0);
#endif
    }
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->roots[GUEST_GET(g_courseOptionsScreen, EuxDrawScreen *)->selection], 918), 1);
#else
#line 49
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_courseOptionsScreen->roots[g_courseOptionsScreen->selection], 918), 1);
#endif
    return 0;
}
#endif

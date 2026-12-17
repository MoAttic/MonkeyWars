#include "include_asm.h"

#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
typedef struct { s32 owner; N64cGuestPtr list; N64cGuestPtr w8[3]; N64cGuestPtr w14; s32 sel; s32 joinedSlotCount; } CourseSelectionState;
#else
#line 4
typedef struct { s32 owner; void *list; void *w8[3]; void *w14; s32 sel; s32 joinedSlotCount; } CourseSelectionState;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 5
extern CourseSelectionState *g_courseOptionsScreen;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void *SmpOverlay_CreateOverlayNode(s32, s32);
extern void SmpOverlay_ShowSlotById(s32, s32, s32);
extern u8 *Node_FindWidgetByResourceId(s32, s32);
extern s32 Menu_GetPreviousScreenOwner(s32);
extern void Widget_SetWidgetFlag08(void *, s32);
extern void *Join_CountUsedSlots(void);
extern void Tsmos_ActivateControllerState(void);
extern void Join_UpdateJoinRequestDisplay(s32);
/* Opens the 0x20-byte screen state g_courseOptionsScreen for owner owner: a four-row list, the widgets 0x385, 0x386, 0x38F, 0x390 and three 0x38C rows (shown one by one through Join_UpdateJoinRequestDisplay); returns zero. */
s32 Menu_CreateGermanCourseOptions(s32 owner) {
    u8 *widget;
    s32 i;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_courseOptionsScreen, (CourseSelectionState *)Cache_AllocateMemory(32));
#else
#line 19
    g_courseOptionsScreen = (CourseSelectionState *)Cache_AllocateMemory(32);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->owner = owner;
#else
#line 20
    g_courseOptionsScreen->owner = owner;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->list = SmpOverlay_CreateOverlayNode(owner, 4);
#else
#line 21
    g_courseOptionsScreen->list = SmpOverlay_CreateOverlayNode(owner, 4);
#endif
    SmpOverlay_ShowSlotById(owner, 0, 899);
    SmpOverlay_ShowSlotById(owner, 1, 899);
    SmpOverlay_ShowSlotById(owner, 2, 899);
    SmpOverlay_ShowSlotById(owner, 3, 899);
    widget = Node_FindWidgetByResourceId(owner, 901);
    widget[16] = 140;
    if (Menu_GetPreviousScreenOwner(0) == 22) {
        Widget_SetWidgetFlag08(widget, 0);
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->sel = 0;
#else
#line 31
    g_courseOptionsScreen->sel = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w14 = 0;
#else
#line 32
    g_courseOptionsScreen->w14 = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w8[0] = Node_FindWidgetByResourceId(owner, 902);
#else
#line 33
    g_courseOptionsScreen->w8[0] = Node_FindWidgetByResourceId(owner, 902);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w8[1] = Node_FindWidgetByResourceId(owner, 911);
#else
#line 34
    g_courseOptionsScreen->w8[1] = Node_FindWidgetByResourceId(owner, 911);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w8[2] = Node_FindWidgetByResourceId(owner, 912);
#else
#line 35
    g_courseOptionsScreen->w8[2] = Node_FindWidgetByResourceId(owner, 912);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->joinedSlotCount = (s32)Join_CountUsedSlots();
#else
#line 36
    g_courseOptionsScreen->joinedSlotCount = (s32)Join_CountUsedSlots();
#endif
    for (i = 0; i < 3; ) {
        Join_UpdateJoinRequestDisplay(i);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((s32)GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w8[i], 908), 0);
#else
#line 39
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((s32)g_courseOptionsScreen->w8[i], 908), 0);
#endif
        i++;
    }
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((s32)GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w8[(s32)GUEST_GET(g_courseOptionsScreen, CourseSelectionState *)->w14], 908), 1);
#else
#line 43
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId((s32)g_courseOptionsScreen->w8[(s32)g_courseOptionsScreen->w14], 908), 1);
#endif
    return 0;
}
#endif

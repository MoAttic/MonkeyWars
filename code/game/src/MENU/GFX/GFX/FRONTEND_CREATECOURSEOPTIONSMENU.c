#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"

/* 8040B45C_24.CPP */
#if defined(VERSION_DE)
unsigned char g_FrontendCreatecourseoptionsmenuTrailingBytes[8] = { 0x3C, 0x06, 0xE3, 0x00, 0x46, 0x00, 0x10, 0x01 };
#endif

/* 8041DF04_4.CPP */
#if defined(VERSION_US_REV1)
/* Creates the three-row request screen and shows its selected row. */
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "COMMON/SHARED_MENUREPLY.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 16
extern GUEST_PTR_FIELD(void *) g_courseOptionsScreen;
#define g_courseOptionsScreen STORAGE_VIEW(g_courseOptionsScreen, struct CourseOptionsScreen *)
#endif

s32 Frontend_CreateCourseOptionsMenu(void *root) {
    SlotSelectionWidget *item;
    s32 row;

#if __SIZEOF_POINTER__ > 4
    { void *memory = Cache_AllocateMemory(32); ((struct CourseOptionsScreen *)n64c_guest_set_ret(&g_courseOptionsScreen, (void *)(memory))); }
#else
#line 22
    { void *memory = Cache_AllocateMemory(32); g_courseOptionsScreen = memory; }
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->handle, root);
#else
#line 23
    g_courseOptionsScreen->handle = root;
#endif
#line 24
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->mode = GUEST_WORD(s32, SmpOverlay_CreateOverlayNode(GUEST_PTR(GUEST_WORD(s32, root), MenuOverlayOwnerView *), 4));
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, root), MenuMultiUserOwnerView *), 0, 905);
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, root), MenuMultiUserOwnerView *), 1, 905);
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, root), MenuMultiUserOwnerView *), 2, 905);
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, root), MenuMultiUserOwnerView *), 3, 905);
#else
#line 24
    g_courseOptionsScreen->mode = GUEST_WORD(int, SmpOverlay_CreateOverlayNode(GUEST_PTR(root, void *), 4));
    SmpOverlay_ShowSlotById(GUEST_PTR(root, void *), 0, 905);
    SmpOverlay_ShowSlotById(GUEST_PTR(root, void *), 1, 905);
    SmpOverlay_ShowSlotById(GUEST_PTR(root, void *), 2, 905);
    SmpOverlay_ShowSlotById(GUEST_PTR(root, void *), 3, 905);
#endif
#line 29

    item = Node_FindWidgetByResourceId(root, 907);
    item->alpha = 140;
    if (Menu_GetPreviousScreenOwner(0) == 22) {
        Widget_SetWidgetFlag08(item, 0);
    }

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer = 0;
#else
#line 36
    g_courseOptionsScreen->timer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection = 0;
#else
#line 37
    g_courseOptionsScreen->selection = 0;
#endif
    item = Node_FindWidgetByResourceId(root, 908);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[0], item);
#else
#line 39
    g_courseOptionsScreen->rows[0] = item;
#endif
#line 40
    item = Node_FindWidgetByResourceId(root, 917);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[1], item);
#else
#line 41
    g_courseOptionsScreen->rows[1] = item;
#endif
#line 42
    item = Node_FindWidgetByResourceId(root, 918);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[2], item);
#else
#line 43
    g_courseOptionsScreen->rows[2] = item;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->step = Join_CountUsedSlots();
#else
#line 44
    g_courseOptionsScreen->step = Join_CountUsedSlots();
#endif

    for (row = 0; row < 3; row++) {
        Join_UpdateJoinRequestDisplay(row);
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[row], void *), 914);
#else
#line 48
        item = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[row], 914);
#endif
#line 49
        Widget_SetWidgetFlag08(item, 0);
    }

    Tsmos_ActivateControllerState();

#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], void *), 914);
#else
#line 54
    item = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], 914);
#endif
#line 55
    Widget_SetWidgetFlag08(item, 1);
    return 0;
}
#endif

/* 80406A88_14.CPP */
#if defined(VERSION_EU_X)
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
typedef struct { N64cGuestPtr list; s32 resourceWidget; N64cGuestPtr item; s32 scrollDelay; s32 reservedWord10; char text14[12]; s32 playerCount; } SliderPopupEu;
#else
#line 63
typedef struct { void *list; s32 resourceWidget; void *item; s32 scrollDelay; s32 reservedWord10; char text14[12]; s32 playerCount; } SliderPopupEu;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct { u8 pad0[0x10]; u8 alpha; u8 pad11[0x27]; N64cGuestPtr text; } SliderItemEu;
#else
#line 64
typedef struct { u8 pad0[0x10]; u8 alpha; u8 pad11[0x27]; void *text; } SliderItemEu;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerCountScreen;
#else
#line 111
extern SliderPopupEu *g_playerCountScreen;
#endif
extern char s_playerCountFormat[];
extern void *Cache_AllocateMemory(s32 size);
extern void Tsmos_ActivateControllerState(void);
extern void *SmpFade_CreateFadeWidget(s32, s32);
extern void SmpSlider_EnableTransition(void *);
extern void SmpButton_WrapButtonWidget(s32);
extern void *Node_FindWidgetByResourceId(void *, s32);
extern void *SmpFlicker_CreateFlickerWidget(s32, s32);
extern void XStdio_FormatBuffer(char *, char *, ...);
/* Builds a three-row slider popup in its 0x24-byte state g_playerCountScreen: title/list from the ids at 0x39C, the numeric
   readout item at 0x39D showing the text at +0x14 formatted with s_playerCountFormat. Returns 0. */
s32 Frontend_CreatePlayerCountScreenEux(void *window) {
    SliderItemEu *item;
    void *title;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerCountScreen, Cache_AllocateMemory(36));
#else
#line 127
    g_playerCountScreen = Cache_AllocateMemory(36);
#endif
    Tsmos_ActivateControllerState();
    title = SmpFade_CreateFadeWidget(924, 925);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->list = title;
#else
#line 130
    g_playerCountScreen->list = title;
#endif
    SmpSlider_EnableTransition(title);
    SmpButton_WrapButtonWidget(928);
    item = Node_FindWidgetByResourceId(window, 926);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->item = item;
#else
#line 134
    g_playerCountScreen->item = item;
#endif
    item->alpha = 15;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->resourceWidget = SmpFlicker_CreateFlickerWidget(927, 110);
#else
#line 136
    g_playerCountScreen->resourceWidget = SmpFlicker_CreateFlickerWidget(927, 110);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->scrollDelay = 3;
#else
#line 137
    g_playerCountScreen->scrollDelay = 3;
#endif
    item = Node_FindWidgetByResourceId(window, 929);
#if __SIZEOF_POINTER__ > 4
    item->text = GUEST_GET(g_playerCountScreen, SliderPopupEu *)->text14;
#else
#line 139
    item->text = g_playerCountScreen->text14;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->playerCount = 1;
#else
#line 140
    g_playerCountScreen->playerCount = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_playerCountScreen, SliderPopupEu *)->text14, s_playerCountFormat, 1);
#else
#line 141
    XStdio_FormatBuffer(g_playerCountScreen->text14, s_playerCountFormat, 1);
#endif
    return 0;
}
#endif

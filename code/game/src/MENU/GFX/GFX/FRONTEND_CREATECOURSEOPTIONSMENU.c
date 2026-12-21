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

extern void *g_courseOptionsScreen;

s32 Frontend_CreateCourseOptionsMenu(void *root) {
    SlotSelectionWidget *item;
    s32 row;

    { void *memory = Cache_AllocateMemory(sizeof(struct CourseOptionsScreen)); ((struct CourseOptionsScreen *)ptr_set_ret(&g_courseOptionsScreen, (void *)(memory))); }
    ((((struct CourseOptionsScreen *)(g_courseOptionsScreen))->handle) = (root));
#line 24
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->mode = SmpOverlay_CreateOverlayNode(root, 4);
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(root)))), 0, 905);
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(root)))), 1, 905);
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(root)))), 2, 905);
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(root)))), 3, 905);
#line 29

    item = Node_FindWidgetByResourceId(root, 907);
    item->alpha = 140;
    if (Menu_GetPreviousScreenOwner(0) == 22) {
        Widget_SetWidgetFlag08(item, 0);
    }

    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->timer = 0;
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->selection = 0;
    item = Node_FindWidgetByResourceId(root, 908);
    ((((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[0]) = (item));
#line 40
    item = Node_FindWidgetByResourceId(root, 917);
    ((((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[1]) = (item));
#line 42
    item = Node_FindWidgetByResourceId(root, 918);
    ((((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[2]) = (item));
#line 44
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->step = Join_CountUsedSlots();

    for (row = 0; row < 3; row++) {
        Join_UpdateJoinRequestDisplay(row);
        item = Node_FindWidgetByResourceId(((void *)(((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[row])), 914);
#line 49
        Widget_SetWidgetFlag08(item, 0);
    }

    Tsmos_ActivateControllerState();

    item = Node_FindWidgetByResourceId(((void *)(((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[((struct CourseOptionsScreen *)(g_courseOptionsScreen))->selection])), 914);
#line 55
    Widget_SetWidgetFlag08(item, 1);
    return 0;
}
#endif

/* 80406A88_14.CPP */
#if defined(VERSION_EU_X)
#include "TYPES.H"
typedef struct { void *list; s32 resourceWidget; void *item; s32 scrollDelay; s32 reservedWord10; char text14[12]; s32 playerCount; } SliderPopupEu;
typedef struct { u8 pad0[0x10]; u8 alpha; u8 pad11[0x27]; void *text; } SliderItemEu;
extern void *g_playerCountScreen;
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

    ((g_playerCountScreen) = (Cache_AllocateMemory(sizeof(SliderPopupEu))));
    Tsmos_ActivateControllerState();
    title = SmpFade_CreateFadeWidget(924, 925);
    ((SliderPopupEu *)(g_playerCountScreen))->list = title;
    SmpSlider_EnableTransition(title);
    SmpButton_WrapButtonWidget(928);
    item = Node_FindWidgetByResourceId(window, 926);
    ((SliderPopupEu *)(g_playerCountScreen))->item = item;
    item->alpha = 15;
    ((SliderPopupEu *)(g_playerCountScreen))->resourceWidget = SmpFlicker_CreateFlickerWidget(927, 110);
    ((SliderPopupEu *)(g_playerCountScreen))->scrollDelay = 3;
    item = Node_FindWidgetByResourceId(window, 929);
    item->text = ((SliderPopupEu *)(g_playerCountScreen))->text14;
    ((SliderPopupEu *)(g_playerCountScreen))->playerCount = 1;
    XStdio_FormatBuffer(((SliderPopupEu *)(g_playerCountScreen))->text14, s_playerCountFormat, 1);
    return 0;
}
#endif

#include "include_asm.h"

#if defined(VERSION_EU)
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
typedef struct { N64cGuestPtr list; s32 resourceWidget; N64cGuestPtr item; s32 playerCount; s32 reservedWord; char text14[12]; s32 selectionChanged; } SliderPopupEu;
#else
#line 5
typedef struct { void *list; s32 resourceWidget; void *item; s32 playerCount; s32 reservedWord; char text14[12]; s32 selectionChanged; } SliderPopupEu;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct { u8 pad0[0x10]; u8 alpha; u8 pad11[0x27]; N64cGuestPtr text; } SliderItemEu;
#else
#line 6
typedef struct { u8 pad0[0x10]; u8 alpha; u8 pad11[0x27]; void *text; } SliderItemEu;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerCountScreen;
#else
#line 7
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
/* Builds a three-row slider popup in its 0x24-byte state g_playerCountScreen: title/list from the ids at 0x398, the numeric
   readout item at 0x39D showing the text at +0x14 formatted with s_playerCountFormat. Returns 0. */
s32 Frontend_CreatePlayerCountScreenEu(void *window) {
    SliderItemEu *item;
    void *title;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerCountScreen, Cache_AllocateMemory(36));
#else
#line 23
    g_playerCountScreen = Cache_AllocateMemory(36);
#endif
    Tsmos_ActivateControllerState();
    title = SmpFade_CreateFadeWidget(920, 921);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->list = title;
#else
#line 26
    g_playerCountScreen->list = title;
#endif
    SmpSlider_EnableTransition(title);
    SmpButton_WrapButtonWidget(924);
    item = Node_FindWidgetByResourceId(window, 922);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->item = item;
#else
#line 30
    g_playerCountScreen->item = item;
#endif
    item->alpha = 15;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->resourceWidget = SmpFlicker_CreateFlickerWidget(923, 110);
#else
#line 32
    g_playerCountScreen->resourceWidget = SmpFlicker_CreateFlickerWidget(923, 110);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->playerCount = 3;
#else
#line 33
    g_playerCountScreen->playerCount = 3;
#endif
    item = Node_FindWidgetByResourceId(window, 925);
#if __SIZEOF_POINTER__ > 4
    item->text = GUEST_GET(g_playerCountScreen, SliderPopupEu *)->text14;
#else
#line 35
    item->text = g_playerCountScreen->text14;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SliderPopupEu *)->selectionChanged = 1;
#else
#line 36
    g_playerCountScreen->selectionChanged = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_playerCountScreen, SliderPopupEu *)->text14, s_playerCountFormat, 1);
#else
#line 37
    XStdio_FormatBuffer(g_playerCountScreen->text14, s_playerCountFormat, 1);
#endif
    return 0;
}
#endif

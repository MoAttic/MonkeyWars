#include "include_asm.h"

#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
typedef struct PlayerCountScreenStateDe {
    N64cGuestPtr list;
    N64cGuestPtr resourceWidget;
    N64cGuestPtr item;
    s32 playerCount;
    char pad10[4];
    char text14[12];
    s32 selectionChanged;
} PlayerCountScreenStateDe;
#else
#line 4
typedef struct PlayerCountScreenStateDe {
    void *list;
    void *resourceWidget;
    void *item;
    s32 playerCount;
    char pad10[4];
    char text14[12];
    s32 selectionChanged;
} PlayerCountScreenStateDe;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct { char pad0[0x10]; u8 flags; char pad11[0x27]; N64cGuestPtr text; } PlayerCountScreenPartView;
#else
#line 13
typedef struct { char pad0[0x10]; u8 flags; char pad11[0x27]; void *text; } PlayerCountScreenPartView;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerCountScreen;
#else
#line 14
extern PlayerCountScreenStateDe *g_playerCountScreen;
#endif
extern char s_playerCountFormat[];
extern void *Cache_AllocateMemory(s32 size);
extern void Tsmos_ActivateControllerState(void);
extern void *SmpFade_CreateFadeWidget(s32 a, s32 b);
extern void SmpSlider_EnableTransition(void *p);
extern void SmpButton_WrapButtonWidget(s32 a);
extern void *Node_FindWidgetByResourceId(s32 owner, s32 id);
extern void *SmpFlicker_CreateFlickerWidget(s32 a, s32 b);
extern void XStdio_FormatBuffer(void *a, void *b, s32 c);
/* Builds the 0x24-byte state g_playerCountScreen from the resources 0x392 to 0x397, hooks its list at 0x14 into the part Node_FindWidgetByResourceId returns for 0x397 and registers it with XStdio_FormatBuffer; returns zero. */
s32 Frontend_CreatePlayerCountScreenDe(s32 root) {
    PlayerCountScreenPartView *part;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerCountScreen, (PlayerCountScreenStateDe *)Cache_AllocateMemory(36));
#else
#line 27
    g_playerCountScreen = (PlayerCountScreenStateDe *)Cache_AllocateMemory(36);
#endif
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->list = SmpFade_CreateFadeWidget(914, 915);
#else
#line 29
    g_playerCountScreen->list = SmpFade_CreateFadeWidget(914, 915);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpSlider_EnableTransition(GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->list);
#else
#line 30
    SmpSlider_EnableTransition(g_playerCountScreen->list);
#endif
    SmpButton_WrapButtonWidget(918);
    part = (PlayerCountScreenPartView *)Node_FindWidgetByResourceId(root, 916);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->item = part;
#else
#line 33
    g_playerCountScreen->item = part;
#endif
    part->flags = 0xF;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->resourceWidget = SmpFlicker_CreateFlickerWidget(917, 110);
#else
#line 35
    g_playerCountScreen->resourceWidget = SmpFlicker_CreateFlickerWidget(917, 110);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->playerCount = 3;
#else
#line 36
    g_playerCountScreen->playerCount = 3;
#endif
    part = (PlayerCountScreenPartView *)Node_FindWidgetByResourceId(root, 919);
#if __SIZEOF_POINTER__ > 4
    part->text = GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->text14;
#else
#line 38
    part->text = g_playerCountScreen->text14;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->selectionChanged = 1;
#else
#line 39
    g_playerCountScreen->selectionChanged = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_playerCountScreen, PlayerCountScreenStateDe *)->text14, s_playerCountFormat, 1);
#else
#line 40
    XStdio_FormatBuffer(g_playerCountScreen->text14, s_playerCountFormat, 1);
#endif
    return 0;
}
#endif

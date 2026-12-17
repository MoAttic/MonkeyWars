#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"

/* 804366D0_11.CPP */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_titleButtonScreen;
#else
#line 8
extern struct MenuMenuCreateTitleButtonScreen *g_titleButtonScreen;
#endif

/* Builds a three-item menu: allocates 0x14 bytes into g_titleButtonScreen through Cache_AllocateMemory, creates the
   title 0x3CC/0x3CD through SmpFade_CreateFadeWidget and the button 0x3CF through SmpFlicker_CreateFlickerWidget with 0x6E,
   finds entry 0x3CE of the list through Node_FindWidgetByResourceId and sets its byte at 0x10 to 0xF, and stores
   the three with 3 and -1 in the block. Returns zero. */

extern void *Cache_AllocateMemory(s32 size);

extern void *SmpFade_CreateFadeWidget(s32, s32);

extern void *SmpFlicker_CreateFlickerWidget(s32, s32);

extern struct ResourceSmpFlickerCreateFlickerWidget *Node_FindWidgetByResourceId(void *, s32);

/* Releases the object g_titleButtonScreen holds through Cache_FreeMemory, clears g_titleButtonScreen and returns zero. */

s32 Menu_CreateTitleButtonScreen(void *list) {
    struct ResourceSmpFlickerCreateFlickerWidget *item;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_titleButtonScreen, Cache_AllocateMemory(20));
#else
#line 27
    g_titleButtonScreen = Cache_AllocateMemory(20);
#endif
#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_DE)
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->title, SmpFade_CreateFadeWidget(966, 966 + 1));
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->button, SmpFlicker_CreateFlickerWidget(966 + 3, 110));
    item = Node_FindWidgetByResourceId(list, 966 + 2);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->title, SmpFade_CreateFadeWidget(972, 972 + 1));
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->button, SmpFlicker_CreateFlickerWidget(972 + 3, 110));
    item = Node_FindWidgetByResourceId(list, 972 + 2);
#elif defined(VERSION_EU_X)
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->title, SmpFade_CreateFadeWidget(976, 976 + 1));
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->button, SmpFlicker_CreateFlickerWidget(976 + 3, 110));
    item = Node_FindWidgetByResourceId(list, 976 + 2);
#endif
#else
#line 28
#if defined(VERSION_DE)
    g_titleButtonScreen->title = SmpFade_CreateFadeWidget(966, 966 + 1);
    g_titleButtonScreen->button = SmpFlicker_CreateFlickerWidget(966 + 3, 110);
    item = Node_FindWidgetByResourceId(list, 966 + 2);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    g_titleButtonScreen->title = SmpFade_CreateFadeWidget(972, 972 + 1);
    g_titleButtonScreen->button = SmpFlicker_CreateFlickerWidget(972 + 3, 110);
    item = Node_FindWidgetByResourceId(list, 972 + 2);
#elif defined(VERSION_EU_X)
    g_titleButtonScreen->title = SmpFade_CreateFadeWidget(976, 976 + 1);
    g_titleButtonScreen->button = SmpFlicker_CreateFlickerWidget(976 + 3, 110);
    item = Node_FindWidgetByResourceId(list, 976 + 2);
#endif
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->item, item);
#else
#line 41
    g_titleButtonScreen->item = item;
#endif
#line 42
    item->value = 15;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->count = 3;
#else
#line 43
    g_titleButtonScreen->count = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *)->selection = -1;
#else
#line 44
    g_titleButtonScreen->selection = -1;
#endif
    return 0;
}

s32 Menu_FreeTitleButtonScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_titleButtonScreen, struct MenuMenuCreateTitleButtonScreen *));
#else
#line 49
    Cache_FreeMemory(g_titleButtonScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_titleButtonScreen, 0);
#else
#line 50
    g_titleButtonScreen = 0;
#endif
    return 0;
}

/* 804379C8.CPP */
#if !(defined(VERSION_DE) || defined(VERSION_EU_X))
/* Calls SmpButton_WrapButtonWidget with 0x3D0 and then 0x3D1, and returns zero. */
extern void SmpButton_WrapButtonWidget(s32);

s32 Menu_WrapTitleButtonScreenNodes(void) {
    SmpButton_WrapButtonWidget(976);
    SmpButton_WrapButtonWidget(977);
    return 0;
}
#endif

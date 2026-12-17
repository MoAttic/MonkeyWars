#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"


#if defined(VERSION_US) || defined(VERSION_US_REV1) || defined(VERSION_EU_X) || defined(VERSION_EU) || defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
typedef struct Shared_MenuWidgetState { s32 list; s32 resourceWidget; N64cGuestPtr item; s32 scrollDelay; s32 nextScreen; s32 seen; } Shared_MenuWidgetState;
#else
#line 8
typedef struct Shared_MenuWidgetState { s32 list; s32 resourceWidget; void *item; s32 scrollDelay; s32 nextScreen; s32 seen; } Shared_MenuWidgetState;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_unlockGatedListScreen;
#else
#line 9
extern Shared_MenuWidgetState *g_unlockGatedListScreen;
#endif
extern char g_profileModeOnePlayedLevels[];

extern void *SmpFade_CreateFadeWidget(s32, s32);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);
extern void *SmpFlicker_CreateFlickerWidget(s32, s32);

/* Resource ids of this screen are numbered per version (relative to us): eu-x 4, de -2. */
static inline s32 unlockRes(s32 id) {
#if defined(VERSION_EU_X)
    return id + 4;
#elif defined(VERSION_DE)
    return id - 2;
#else
    return id;
#endif
}

s32 Menu_CreateUnlockGatedListScreen(void *window) {
    void *obj;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_unlockGatedListScreen, (Shared_MenuWidgetState *)Cache_AllocateMemory(24));
#else
#line 31
    g_unlockGatedListScreen = (Shared_MenuWidgetState *)Cache_AllocateMemory(24);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_unlockGatedListScreen, Shared_MenuWidgetState *)->list = GUEST_WORD(int, SmpFade_CreateFadeWidget(unlockRes(310), unlockRes(311)));
#else
#line 32
    g_unlockGatedListScreen->list = GUEST_WORD(int, SmpFade_CreateFadeWidget(unlockRes(310), unlockRes(311)));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_unlockGatedListScreen, Shared_MenuWidgetState *)->seen = 0;
#else
#line 33
    g_unlockGatedListScreen->seen = 0;
#endif

    if (Defs_TestBit(g_profileModeOnePlayedLevels, 0) == 0) {
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(window, unlockRes(314)), 1);
    }

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_unlockGatedListScreen, Shared_MenuWidgetState *)->resourceWidget = GUEST_WORD(int, SmpFlicker_CreateFlickerWidget(unlockRes(313), 110));
#else
#line 39
    g_unlockGatedListScreen->resourceWidget = GUEST_WORD(int, SmpFlicker_CreateFlickerWidget(unlockRes(313), 110));
#endif

    obj = Node_FindWidgetByResourceId(window, unlockRes(312));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_unlockGatedListScreen, Shared_MenuWidgetState *)->item, obj);
#else
#line 42
    g_unlockGatedListScreen->item = obj;
#endif
    ((ListScreenItem *)obj)->alpha = 15;

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_unlockGatedListScreen, Shared_MenuWidgetState *)->scrollDelay = 3;
#else
#line 45
    g_unlockGatedListScreen->scrollDelay = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_unlockGatedListScreen, Shared_MenuWidgetState *)->nextScreen = -1;
#else
#line 46
    g_unlockGatedListScreen->nextScreen = -1;
#endif
    return 0;
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_MENU_UNLOCKLIST_MENU_CREATEUNLOCKGATEDLISTSCREEN_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_MENU_UNLOCKLIST_MENU_CREATEUNLOCKGATEDLISTSCREEN_C.H"
#endif
#endif
/* end of guest layout checks */

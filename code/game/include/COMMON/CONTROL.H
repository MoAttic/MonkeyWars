#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_CONTROL_H
#define COMMON_CONTROL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"



struct MenuMarker;
struct ScreenScenarioSetupSelectPreviousCatalogueCategory;
struct ScreenScenarioSetupSelectPreviousCatalogueCategory {
    char pad0[0x308];
    char view[0x434 - 0x308];
    s32 category;
    s32 selection;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 15
    struct MenuMarker *item;
#endif
#line 16
    char pad440[0x448 - 0x440];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr marker;
#else
#line 17
    struct MenuMarker *marker;
#endif
#line 18
    char pad44C[0x45C - 0x44C];
    s32 word45C;
    char pad460[0x464 - 0x460];
    s32 word464;
};

extern void ScenarioSetup_ClearFlagBits(void);

struct Label;


struct G;
struct G {
    char pad0[0x3DC];
    s32 reservedWord3DC;
    char pad3E0[0x3EC - 0x3E0];
    s32 reservedWord;
    s32 reservedWord1;
    char pad3F4[0x440 - 0x3F4];
    s32 reservedWord2;
    s32 reservedWord3;
    s32 reservedWord4;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr reservedPointer;
#else
#line 40
    ResourceSmpFlickerCreateFlickerWidget *reservedPointer;
#endif
#line 41
};

struct ResourceSmpFlickerCreateFlickerWidget;
struct VersusResultsScreen;
struct VersusResultsScreen {
    char pad0[0x8];
    char panels[4][0xC0];
    char tie[0x3DC - 0x308];
    s32 state;
    char pad3E0[0x434 - 0x3E0];
    s32 winnerSlot;
    s32 winner;
    char pad43C[0x450 - 0x43C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bannerShadow;
#else
#line 54
    struct ResourceSmpFlickerCreateFlickerWidget *bannerShadow;
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr banner;
#else
#line 55
    struct ResourceSmpFlickerCreateFlickerWidget *banner;
#endif
#line 56
    char pad458[0x464 - 0x458];
    s32 frames;
    s32 blinkDelay;
    s32 blinking;
};

struct ResourceSmpFlickerCreateFlickerWidget;

struct MenuMarker;
struct ScreenScenarioSetupSelectPreviousCatalogueItem;
struct ScreenScenarioSetupSelectPreviousCatalogueItem {
    char pad0[0x308];
    char view[0x434 - 0x308];
    s32 category;
    s32 selection;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 71
    struct MenuMarker *item;
#endif
#line 72
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 72
    struct MenuMarker *left;
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 73
    struct MenuMarker *right;
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr marker;
#else
#line 74
    struct MenuMarker *marker;
#endif
#line 75
    char pad44C[0x45C - 0x44C];
    s32 word45C;
    char pad460[0x464 - 0x460];
    s32 word464;
};

struct Cup;
struct Cup {
    s32 index;
    s32 stages;
    u8 played[4];
};

/* The cup being played. */
extern struct Cup g_scenarioCupProgress;



struct G;
typedef struct G G;

struct ResourceSmpFlickerCreateFlickerWidget;



struct Label;
struct ScreenScenarioSetupRefreshSelectedArenaLabel;
struct ScreenScenarioSetupRefreshSelectedArenaLabel {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 103
    void *window;
#endif
#line 104
    char pad4[0x3EC - 0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr label;
#else
#line 105
    struct Label *label;
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widgetB;
#else
#line 106
    void *widgetB;
#endif
#line 107
    char text[0x434 - 0x3F4];
    s32 category;
    s32 selection;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 110
    void *item;
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widgetC;
#else
#line 111
    void *widgetC;
#endif
#line 112
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widgetD;
#else
#line 112
    void *widgetD;
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widgetE;
#else
#line 113
    void *widgetE;
#endif
#line 114
};

extern void ScenarioSetup_ResetSelectionIndicators(void);

struct MenuRenderFill;
struct MenuRenderFill {
    s32 mode;
    f32 color[4];
};


extern s32 ScenarioSetup_DispatchCatalogueEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra);
extern s32 g_cupCategoryZeroArenaControls[];
extern s32 g_cupCategoryOneArenaControls[];
extern s32 g_cupCategoryThreeArenaControls[];
extern s32 g_cupCategoryTwoArenaControls[];




/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_CONTROL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_CONTROL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

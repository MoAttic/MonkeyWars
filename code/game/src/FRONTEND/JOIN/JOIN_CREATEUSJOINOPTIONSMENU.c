#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#define FromTabBotOptions(owner) NativeOptions_IsTabBotParent(owner)
#else
#define FromTabBotOptions(owner) owner == 22
#endif
#include "COMMON/SCREEN.H"
#include "include_asm.h"

#if defined(VERSION_US)
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 20
extern struct CourseOptionsScreen *g_courseOptionsScreen;
#endif

s32 Join_CreateUsJoinOptionsMenu(void *root) {
    MenuWidget *item;
    s32 row;

#if __SIZEOF_POINTER__ > 4
    { void *memory = Cache_AllocateMemory(32); ((struct CourseOptionsScreen *)n64c_guest_set_ret(&g_courseOptionsScreen, (void *)(memory))); }
#else
#line 26
    { void *memory = Cache_AllocateMemory(32); g_courseOptionsScreen = memory; }
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->handle = root;
#else
#line 27
    g_courseOptionsScreen->handle = root;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->mode = SmpOverlay_CreateOverlayNode((s32) root, 4);
#else
#line 28
    g_courseOptionsScreen->mode = SmpOverlay_CreateOverlayNode((s32) root, 4);
#endif
    SmpOverlay_ShowSlotById((s32) root, 0, 905);
    SmpOverlay_ShowSlotById((s32) root, 1, 905);
    SmpOverlay_ShowSlotById((s32) root, 2, 905);
    SmpOverlay_ShowSlotById((s32) root, 3, 905);

    item = Node_FindWidgetByResourceId(root, 907);
    item->alpha = 140;
    if (FromTabBotOptions(Menu_GetPreviousScreenOwner(0))) {
        Widget_SetWidgetFlag08(item, 0);
    }

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer = 0;
#else
#line 40
    g_courseOptionsScreen->timer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection = 0;
#else
#line 41
    g_courseOptionsScreen->selection = 0;
#endif
    item = Node_FindWidgetByResourceId(root, 908);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[0] = item;
#else
#line 43
    g_courseOptionsScreen->rows[0] = item;
#endif
    item = Node_FindWidgetByResourceId(root, 917);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[1] = item;
#else
#line 45
    g_courseOptionsScreen->rows[1] = item;
#endif
    item = Node_FindWidgetByResourceId(root, 918);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[2] = item;
#else
#line 47
    g_courseOptionsScreen->rows[2] = item;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->step = Join_CountUsedSlots();
#else
#line 48
    g_courseOptionsScreen->step = Join_CountUsedSlots();
#endif

    for (row = 0; row < 3; row++) {
        Join_UpdateJoinRequestDisplay(row);
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[row], 914);
#else
#line 52
        item = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[row], 914);
#endif
        Widget_SetWidgetFlag08(item, 0);
    }

    Tsmos_ActivateControllerState();

#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], 914);
#else
#line 58
    item = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], 914);
#endif
    Widget_SetWidgetFlag08(item, 1);
    return 0;
}
#endif

#if defined(VERSION_US)
#include "COMMON/ITEMRECAT20V1.H"
extern struct TextEntry g_rewardItemTiers[][17];
extern void XPlus_CopyString(char *, char *);

s32 Join_SelectPreviousUsJoinModel(void *sender, void *context, void *argument, s32 event) {
    s32 variant;
    s32 model;
    s32 id;

    if (event != 1) return 0;
    MarkMenuEventHandled();
    if (FromTabBotOptions(Menu_GetPreviousScreenOwner(0))) return 0;
#if __SIZEOF_POINTER__ > 4
    variant = g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].variant;
#else
#line 77
    variant = g_joinRequestEntries[g_courseOptionsScreen->selection].variant;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].id);
#else
#line 78
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[g_courseOptionsScreen->selection].id);
#endif
    do {
        variant--;
        if (variant < 0) {
            variant = 2;
            model--;
            if (model < 0) model = 16;
        }
        id = g_rewardItemTiers[variant][model].id;
    } while (id == -1);
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].variant = variant;
#else
#line 88
    g_joinRequestEntries[g_courseOptionsScreen->selection].variant = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].id = id;
#else
#line 89
    g_joinRequestEntries[g_courseOptionsScreen->selection].id = id;
#endif
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyString(g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].name,
                    *g_rewardItemTiers[variant][id].text);
#else
#line 90
    XPlus_CopyString(g_joinRequestEntries[g_courseOptionsScreen->selection].name,
                    *g_rewardItemTiers[variant][id].text);
#endif
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].variantC = variant;
#else
#line 92
    g_joinRequestEntries[g_courseOptionsScreen->selection].variantC = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    Join_UpdateJoinRequestDisplay(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection);
#else
#line 93
    Join_UpdateJoinRequestDisplay(g_courseOptionsScreen->selection);
#endif
    SoundElement_PlayFlatSound(3713);
    return 0;
}
#endif

#if defined(VERSION_US)
extern struct TextEntry g_rewardItemTiers[][17];
extern void MarkMenuEventHandled(void);
extern void XPlus_CopyString(char *, char *);

s32 CJoinCharacter_CycleModelSelection(void *unused0, void *unused1, void *unused2, s32 event) {
    s32 variant;
    s32 model;
    s32 id;

    if (event != 1) {
        return 0;
    }
    MarkMenuEventHandled();
    if (FromTabBotOptions(Menu_GetPreviousScreenOwner(0))) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    variant = g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].variant;
#else
#line 116
    variant = g_joinRequestEntries[g_courseOptionsScreen->selection].variant;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].id);
#else
#line 117
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[g_courseOptionsScreen->selection].id);
#endif
    do {
        variant++;
        if (variant >= 3) {
            variant = 0;
            model++;
            if (model >= 17) {
                model = 0;
            }
        }
        id = g_rewardItemTiers[variant][model].id;
    } while (id == -1);
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].variant = variant;
#else
#line 129
    g_joinRequestEntries[g_courseOptionsScreen->selection].variant = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].id = id;
#else
#line 130
    g_joinRequestEntries[g_courseOptionsScreen->selection].id = id;
#endif
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyString(g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].name, *g_rewardItemTiers[variant][id].text);
#else
#line 131
    XPlus_CopyString(g_joinRequestEntries[g_courseOptionsScreen->selection].name, *g_rewardItemTiers[variant][id].text);
#endif
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection].variantC = variant;
#else
#line 132
    g_joinRequestEntries[g_courseOptionsScreen->selection].variantC = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    id = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection;
#else
#line 133
    id = g_courseOptionsScreen->selection;
#endif
    Join_UpdateJoinRequestDisplay(id);
    SoundElement_PlayFlatSound(3713);
    return 0;
}
#endif

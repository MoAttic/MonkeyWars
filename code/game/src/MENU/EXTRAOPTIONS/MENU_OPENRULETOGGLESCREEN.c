#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "TYPES.H"
#include "MENU/MENU_REFRESHEXTRAOPTIONLOCKS.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

/* Opens the options screen: allocates its 0x3C-byte state into g_extraOptionsScreen for window window, builds
   its title, heading and the four toggle buttons 0x3B4, 0x3B1, 0x3AD and 0x3AF set from bits of
   g_gameSettings, creates the item list and refreshes the limit markers through Menu_RefreshExtraOptionLocks. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_extraOptionsScreen;
#else
#line 11
extern GUEST_PTR_FIELD(void *) g_extraOptionsScreen;
#define g_extraOptionsScreen STORAGE_VIEW(g_extraOptionsScreen, struct OptionsOpenScreen *)
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_GAMESLOT.H"
/* Per-language label pointer tables, indexed by the settings language byte (0x581). */
extern u8 *g_optionsFirstChoiceLabels[];
extern u8 *g_alternateSettingsControlLabels[];
#define SETTINGS_DECL Shared_Game *settings;
#define SETTINGS_INIT settings = &g_gameSettings;
#define SETTINGS_FLAGS (*(s32 *) settings)
#define LABEL0 g_optionsFirstChoiceLabels[settings->language]
#define LABEL1 g_alternateSettingsControlLabels[settings->language]
#else
extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)
#define SETTINGS_DECL
#define SETTINGS_INIT
#define SETTINGS_FLAGS g_gameSettings
#define LABEL0 g_toggleListClearLabel[0]
#define LABEL1 g_toggleListSetLabel[0]
#endif

/* The hub spells the allocator, the window item lookup and the list builder; these helpers stay. */
extern void *SmpFade_CreateFadeWidget(s32, s32);
struct MenuResourceWidget;
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);
extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, void *);
extern void SmpButton_SelectListEntry(void *, s32);

#if defined(VERSION_DE)
#define ID(n) ((n) - 6)
#define COLOR 134
#elif defined(VERSION_EU_X)
/* EU-X numbers the same widgets in a different order. */
#define ID(n) ((n) == 936 ? 940 : (n) == 937 ? 941 : (n) == 938 ? 942 : (n) == 940 ? 954 : \
               (n) == 941 ? 950 : (n) == 942 ? 951 : (n) == 943 ? 952 : (n) == 944 ? 953 : \
               (n) == 945 ? 947 : (n) == 946 ? 948 : (n) == 948 ? 944 : (n) == 949 ? 945 : \
               (n) == 950 ? 946 : 955)
#define COLOR 134
#else
#define ID(n) (n)
#define COLOR 136
#endif
s32 Menu_OpenRuleToggleScreen(void *window) {
    struct OptionsOpenScreen *screen;
    void *button;
    SETTINGS_DECL

    screen = (struct OptionsOpenScreen *) Cache_AllocateMemory(60);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_extraOptionsScreen, screen);
#else
#line 57
    g_extraOptionsScreen = screen;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(screen->window, window);
#else
#line 58
    screen->window = window;
#endif
#line 59
    screen->full = 0;
    /* the hub's item type carries no color; this unit's options view names the byte at +0x1A */
    ((OptionsOpenItem *) Node_FindWidgetByResourceId(window, ID(936)))->color = COLOR;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->title, SmpFade_CreateFadeWidget(ID(936), ID(937)));
#else
#line 62
    g_extraOptionsScreen->title = SmpFade_CreateFadeWidget(ID(936), ID(937));
#endif
#line 63
    SmpButton_WrapButtonWidget(ID(950));

    SETTINGS_INIT
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(n64c_guest_set_ret(&GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[0], SmpButton_CreateListWidget(ID(948), ID(949))), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[0], void *), GUEST_PTR(LABEL1, void *));
#else
#line 66
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[0] = SmpButton_CreateListWidget(ID(948), ID(949)), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[0], GUEST_PTR(LABEL1, void *));
#endif
#line 68
    if (SETTINGS_FLAGS & 0x8000000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[0], void *), 1);
#else
#line 69
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[0], 1);
#endif
#line 70
    } else {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[0], void *), 0);
#else
#line 71
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[0], 0);
#endif
#line 72
    }

    SETTINGS_INIT
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(n64c_guest_set_ret(&GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[1], SmpButton_CreateListWidget(ID(945), ID(946))), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[1], void *), GUEST_PTR(LABEL1, void *));
#else
#line 75
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[1] = SmpButton_CreateListWidget(ID(945), ID(946)), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[1], GUEST_PTR(LABEL1, void *));
#endif
#line 77
    if (SETTINGS_FLAGS & 0x10000000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[1], void *), 1);
#else
#line 78
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[1], 1);
#endif
#line 79
    } else {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[1], void *), 0);
#else
#line 80
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[1], 0);
#endif
#line 81
    }

    SETTINGS_INIT
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(n64c_guest_set_ret(&GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[2], SmpButton_CreateListWidget(ID(941), ID(942))), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[2], void *), GUEST_PTR(LABEL1, void *));
#else
#line 84
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[2] = SmpButton_CreateListWidget(ID(941), ID(942)), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[2], GUEST_PTR(LABEL1, void *));
#endif
#line 86
    if (SETTINGS_FLAGS & 0x8) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[2], void *), 1);
#else
#line 87
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[2], 1);
#endif
#line 88
    } else {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[2], void *), 0);
#else
#line 89
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[2], 0);
#endif
#line 90
    }

    SETTINGS_INIT
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(n64c_guest_set_ret(&GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[3], SmpButton_CreateListWidget(ID(943), ID(944))), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[3], void *), GUEST_PTR(LABEL1, void *));
#else
#line 93
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[3] = SmpButton_CreateListWidget(ID(943), ID(944)), GUEST_PTR(LABEL0, void *));
    SmpButton_AppendListText(g_extraOptionsScreen->buttons[3], GUEST_PTR(LABEL1, void *));
#endif
#line 95
    if (SETTINGS_FLAGS & 0x20000000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[3], void *), 1);
#else
#line 96
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[3], 1);
#endif
#line 97
    } else {
#if __SIZEOF_POINTER__ > 4
        SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->buttons[3], void *), 0);
#else
#line 98
        SmpButton_SelectListEntry(g_extraOptionsScreen->buttons[3], 0);
#endif
#line 99
    }

    SmpButton_WrapButtonWidget(ID(940));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->cursor, (OptionsOpenItem *) Node_FindWidgetByResourceId(window, ID(951)));
#else
#line 102
    g_extraOptionsScreen->cursor = (OptionsOpenItem *) Node_FindWidgetByResourceId(window, ID(951));
#endif
#line 103
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->length = 0;
#else
#line 103
    g_extraOptionsScreen->length = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->mode = 0;
#else
#line 104
    g_extraOptionsScreen->mode = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->open = 1;
#else
#line 105
    g_extraOptionsScreen->open = 1;
#endif
    /* the hub publishes the list builder as returning the word naming the list; the member stores it */
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_extraOptionsScreen, struct OptionsOpenScreen *)->list, SmpFlicker_CreateFlickerWidget(ID(938), 110));
#else
#line 107
    g_extraOptionsScreen->list = SmpFlicker_CreateFlickerWidget(ID(938), 110);
#endif
#line 108
    Menu_RefreshExtraOptionLocks();
#if RAGE_NATIVE_SETTINGS
    NativeOptions_AttachCheatsRows(window);
#endif
    return 0;
}

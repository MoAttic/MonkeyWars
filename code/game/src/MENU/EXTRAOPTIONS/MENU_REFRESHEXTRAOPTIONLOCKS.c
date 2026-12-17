#include "PORT/STORAGE_VIEW.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "MENU/MENU_REFRESHEXTRAOPTIONLOCKS.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_extraOptionsScreen;
#else
#line 7
extern GUEST_PTR_FIELD(void *) g_extraOptionsScreen;
#define g_extraOptionsScreen STORAGE_VIEW(g_extraOptionsScreen, NumberPadScreen *)
#endif

/* Copies the four checkboxes at 0xC to 0x18 of the screen g_extraOptionsScreen into the game flags word
   g_gameSettings, setting or clearing bits 0x08000000, 0x10000000, 0x8 and 0x20000000 as
   SmpButton_GetListSelection reports each box checked. */





extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, struct MemoryUsageStats)

extern s32 SmpButton_GetListSelection(void *);

/* Updates the limit markers of the screen g_extraOptionsScreen: totals Achieve_CountEarnedAchievements over the four 400-byte
   records of g_localPlayerProfiles whose owner byte 0xD is not negative (or takes 40 when the word at 0x38 is
   1), enables items 0x3B4, 0x3B1, 0x3AD and 0x3AF of the window at 0x8 through Widget_SetWidgetFlag100_MenuRefreshextraoptionlocks, then
   disables 0x3B1 from a total of 10, 0x3B4 from 6, 0x3AD from 12 and 0x3AF from 14. Written from
   the assembly. */



extern s8 g_profileSlotIndices[];

extern s32 Achieve_CountEarnedAchievements(s32);

#if RAGE_NATIVE_SETTINGS
extern int n64c_enable_all_cheats(void);
#endif

extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);

#if defined(VERSION_DE)
enum { k_extraOptionLockAtTotal12 = 935, k_extraOptionLockAtTotal14 = 937, k_extraOptionLockAtTotal10 = 939, k_extraOptionLockAtTotal6 = 942 };
#elif defined(VERSION_EU_X)
enum { k_extraOptionLockAtTotal12 = 950, k_extraOptionLockAtTotal14 = 952, k_extraOptionLockAtTotal10 = 947, k_extraOptionLockAtTotal6 = 944 };
#else
enum { k_extraOptionLockAtTotal12 = 941, k_extraOptionLockAtTotal14 = 943, k_extraOptionLockAtTotal10 = 945, k_extraOptionLockAtTotal6 = 948 };
#endif

/* Resets the number pad of the screen g_extraOptionsScreen: shows the item at 0x20, hides item 0x3AB of the
   window at 0x8, sets the words at 0x2C, 0x28, 0x30 and 0x34 to 1, 8, 0 and 0, then for keys 0 to
   9 takes item 0x3B8 plus the key, sets its alpha to 0x96 and clears its word at 0x38, and
   finishes through Menu_AdvanceTextRows. */



extern void Widget_SetWidgetFlag08(void *, s32);

extern void Menu_AdvanceTextRows(void);

#if defined(VERSION_DE)
enum { k_keypadHiddenWidget = 933, k_keypadKeyWidgetDigit0 = 946, k_keypadKeyWidgetDigit1 = 947, k_keypadKeyWidgetDigit2 = 948, k_keypadKeyWidgetDigit3 = 949, k_keypadKeyWidgetDigit4 = 950, k_keypadKeyWidgetDigit5 = 951, k_keypadKeyWidgetDigit6 = 952, k_keypadKeyWidgetDigit7 = 953, k_keypadKeyWidgetDigit8 = 954, k_keypadKeyWidgetDigit9 = 955 };
#elif defined(VERSION_EU_X)
enum { k_keypadHiddenWidget = 943, k_keypadKeyWidgetDigit0 = 956, k_keypadKeyWidgetDigit1 = 957, k_keypadKeyWidgetDigit2 = 958, k_keypadKeyWidgetDigit3 = 959, k_keypadKeyWidgetDigit4 = 960, k_keypadKeyWidgetDigit5 = 961, k_keypadKeyWidgetDigit6 = 962, k_keypadKeyWidgetDigit7 = 963, k_keypadKeyWidgetDigit8 = 964, k_keypadKeyWidgetDigit9 = 965 };
#else
enum { k_keypadHiddenWidget = 939, k_keypadKeyWidgetDigit0 = 952, k_keypadKeyWidgetDigit1 = 953, k_keypadKeyWidgetDigit2 = 954, k_keypadKeyWidgetDigit3 = 955, k_keypadKeyWidgetDigit4 = 956, k_keypadKeyWidgetDigit5 = 957, k_keypadKeyWidgetDigit6 = 958, k_keypadKeyWidgetDigit7 = 959, k_keypadKeyWidgetDigit8 = 960, k_keypadKeyWidgetDigit9 = 961 };
#endif

void Menu_ApplyExtraOptionFlags(void) {
#if __SIZEOF_POINTER__ > 4
    if (SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->buttons[0], void *)) == 0) {
#else
#line 63
    if (SmpButton_GetListSelection(g_extraOptionsScreen->buttons[0]) == 0) {
#endif
#line 64
        g_gameSettings.value &= ~0x08000000;
    } else {
        g_gameSettings.value |= 0x08000000;
    }
#if __SIZEOF_POINTER__ > 4
    if (SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->buttons[1], void *)) == 0) {
#else
#line 68
    if (SmpButton_GetListSelection(g_extraOptionsScreen->buttons[1]) == 0) {
#endif
#line 69
        g_gameSettings.value &= ~0x10000000;
    } else {
        g_gameSettings.value |= 0x10000000;
    }
#if __SIZEOF_POINTER__ > 4
    if (SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->buttons[2], void *)) == 0) {
#else
#line 73
    if (SmpButton_GetListSelection(g_extraOptionsScreen->buttons[2]) == 0) {
#endif
#line 74
        g_gameSettings.value &= ~0x8;
    } else {
        g_gameSettings.value |= 0x8;
    }
#if __SIZEOF_POINTER__ > 4
    if (SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->buttons[3], void *)) == 0) {
#else
#line 78
    if (SmpButton_GetListSelection(g_extraOptionsScreen->buttons[3]) == 0) {
#endif
#line 79
        g_gameSettings.value &= ~0x20000000;
    } else {
        g_gameSettings.value |= 0x20000000;
    }
}

void Menu_RefreshExtraOptionLocks(void) {
    s32 total;
    s32 i;

    total = 0;
    for (i = 0; i < 4; i++) {
        if (g_profileSlotIndices[i * 400] >= 0) {
            total += Achieve_CountEarnedAchievements(i);
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->full == 1) {
#else
#line 95
    if (g_extraOptionsScreen->full == 1) {
#endif
        total = 40;
    }
#if RAGE_NATIVE_SETTINGS
    if (n64c_enable_all_cheats()) {
        total = 40;
    }
#endif
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal6), 1);
#else
#line 98
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal6), 1);
#endif
#line 99
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal10), 1);
#else
#line 99
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal10), 1);
#endif
#line 100
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal12), 1);
#else
#line 100
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal12), 1);
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal14), 1);
#else
#line 101
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal14), 1);
#endif
#line 102
    if (total >= 10) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal10), 0);
#else
#line 103
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal10), 0);
#endif
#line 104
    }
    if (total >= 6) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal6), 0);
#else
#line 106
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal6), 0);
#endif
#line 107
    }
    if (total >= 12) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal12), 0);
#else
#line 109
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal12), 0);
#endif
#line 110
    }
    if (total >= 14) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_extraOptionLockAtTotal14), 0);
#else
#line 112
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_extraOptionLockAtTotal14), 0);
#endif
#line 113
    }
}

void Menu_OpenOptionsKeypad(void) {
    MenuWidget *item;
    s32 key;

#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->pad, void *), 1);
#else
#line 120
    Widget_SetWidgetFlag08(g_extraOptionsScreen->pad, 1);
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadHiddenWidget), 0);
#else
#line 121
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadHiddenWidget), 0);
#endif
#line 122
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->mode = 1;
#else
#line 122
    g_extraOptionsScreen->mode = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->length = 8;
#else
#line 123
    g_extraOptionsScreen->length = 8;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->value = 0;
#else
#line 124
    g_extraOptionsScreen->value = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->cursor = 0;
#else
#line 125
    g_extraOptionsScreen->cursor = 0;
#endif
    for (key = 0; key < 10; key++) {
        switch (key) {
        case 1:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit1);
#else
#line 129
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit1);
#endif
#line 130
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit2);
#else
#line 132
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit2);
#endif
#line 133
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit3);
#else
#line 135
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit3);
#endif
#line 136
            break;
        case 4:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit4);
#else
#line 138
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit4);
#endif
#line 139
            break;
        case 5:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit5);
#else
#line 141
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit5);
#endif
#line 142
            break;
        case 6:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit6);
#else
#line 144
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit6);
#endif
#line 145
            break;
        case 7:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit7);
#else
#line 147
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit7);
#endif
#line 148
            break;
        case 8:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit8);
#else
#line 150
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit8);
#endif
#line 151
            break;
        case 9:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit9);
#else
#line 153
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit9);
#endif
#line 154
            break;
        case 0:
        default:
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, NumberPadScreen *)->window, void *), k_keypadKeyWidgetDigit0);
#else
#line 157
            item = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, k_keypadKeyWidgetDigit0);
#endif
#line 158
            break;
        }
        item->alpha = 150;
        item->word38 = 0;
    }
    Menu_AdvanceTextRows();
}

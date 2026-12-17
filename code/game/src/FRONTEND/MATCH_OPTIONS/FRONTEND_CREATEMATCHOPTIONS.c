#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "TYPES.H"
#include "FRONTEND/OPTIONS.H"
#include "FRONTEND/FRONTEND_ACTIVATEMATCHOPTIONACTION.H"
#include "COMMON/SHARED_GAMESLOT.H"

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern char *g_matchOptionsSelectLabelFirstByLanguage[];
extern char *g_matchOptionsSelectLabelSecondByLanguage[];
extern char *g_matchOptionsCursorLabelFirstByLanguage[];
extern char *g_matchOptionsCursorLabelSecondByLanguage[];
extern char *g_matchOptionsCursorLabelThirdByLanguage[];
extern char *g_matchOptionsCursorLabelFourthByLanguage[];
extern char *g_matchOptionsCursorLabelFifthByLanguage[];
#define MO_TEXT(i, fixed, eu) ((eu)[settings->language])
#else
#define MO_TEXT(i, fixed, eu) (fixed)
#endif

#if defined(VERSION_DE)
enum { OPTIONS_TEXT = 859 };
#else
#if defined(VERSION_EU_X)
enum { OPTIONS_TEXT = 867 };
#else
enum { OPTIONS_TEXT = 863 };
#endif
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchOptionsScreen;
#else
#line 31
extern struct MatchOptionsScreen *g_matchOptionsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchOptionsSelectLabelFirst, g_matchOptionsSelectLabelSecond, g_matchOptionsCursorLabelFirst, g_matchOptionsCursorLabelSecond, g_matchOptionsCursorLabelThird, g_matchOptionsCursorLabelFourth, g_matchOptionsCursorLabelFifth;
#else
#line 32
extern char *g_matchOptionsSelectLabelFirst;
extern char *g_matchOptionsSelectLabelSecond;
extern char *g_matchOptionsCursorLabelFirst;
extern char *g_matchOptionsCursorLabelSecond;
extern GUEST_PTR_FIELD(void *) g_matchOptionsCursorLabelThird;
#define g_matchOptionsCursorLabelThird STORAGE_VIEW(g_matchOptionsCursorLabelThird, char *)
extern char *g_matchOptionsCursorLabelFourth;
extern char *g_matchOptionsCursorLabelFifth;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void Frontend_InitMenuImage(void *, s32, s32, s32, s32);
extern s32 Join_CountOpenPlayerSlots(void);
extern void *Node_FindWidgetByResourceId(void *root, s32 identifier);
extern void Widget_SetWidgetFlag100(void *record, s32 enable);
extern void *N64Eng_CreateNumericWidget(s32, s32, s32, s32, s32);
extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, char *);
extern void SmpButton_WrapButtonWidget(s32);

s32 Frontend_CreateMatchOptions(void *root) {
    struct MatchOptionsScreen *screen;
    Shared_Game *settings;
    void *selectList;
    void *cursorList;

    screen = Cache_AllocateMemory(64);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_matchOptionsScreen, screen);
#else
#line 50
    g_matchOptionsScreen = screen;
#endif
    Frontend_InitMenuImage(screen->transition, 103, 0, 0, 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->countCap = Join_CountOpenPlayerSlots();
#else
#line 52
    g_matchOptionsScreen->countCap = Join_CountOpenPlayerSlots();
#endif
    switch (g_currentResultMode.kind) {
    case 1:
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, OPTIONS_TEXT + 0), 1);
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, OPTIONS_TEXT + 4), 1);
        break;
    case 0:
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, OPTIONS_TEXT + 6), 1);
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, OPTIONS_TEXT + 4), 1);
        break;
    case 2:
    case 3:
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, OPTIONS_TEXT + 0), 1);
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, OPTIONS_TEXT + 6), 1);
        break;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->widget24, N64Eng_CreateNumericWidget(OPTIONS_TEXT + 4, OPTIONS_TEXT + 5, 0, 100, 1));
#else
#line 68
    g_matchOptionsScreen->widget24 = N64Eng_CreateNumericWidget(OPTIONS_TEXT + 4, OPTIONS_TEXT + 5, 0, 100, 1);
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->widget28, N64Eng_CreateNumericWidget(OPTIONS_TEXT + 2, OPTIONS_TEXT + 3, 0, 100, 1));
#else
#line 69
    g_matchOptionsScreen->widget28 = N64Eng_CreateNumericWidget(OPTIONS_TEXT + 2, OPTIONS_TEXT + 3, 0, 100, 1);
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->widget2C, N64Eng_CreateNumericWidget(OPTIONS_TEXT + 0, OPTIONS_TEXT + 1, 0, 100, 1));
#else
#line 70
    g_matchOptionsScreen->widget2C = N64Eng_CreateNumericWidget(OPTIONS_TEXT + 0, OPTIONS_TEXT + 1, 0, 100, 1);
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->widget30, N64Eng_CreateNumericWidget(OPTIONS_TEXT + 6, OPTIONS_TEXT + 7, 0, 100, 1));
#else
#line 71
    g_matchOptionsScreen->widget30 = N64Eng_CreateNumericWidget(OPTIONS_TEXT + 6, OPTIONS_TEXT + 7, 0, 100, 1);
#endif
#line 72
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->countDefault = 0;
#else
#line 72
    g_matchOptionsScreen->countDefault = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->countCap == 3) {
#else
#line 73
    if (g_matchOptionsScreen->countCap == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->countDefault = 1;
#else
#line 74
        g_matchOptionsScreen->countDefault = 1;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->widget34, N64Eng_CreateNumericWidget(OPTIONS_TEXT + 13, OPTIONS_TEXT + 14, GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->countDefault,
                                            GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->countCap, 1));
#else
#line 76
    g_matchOptionsScreen->widget34 = N64Eng_CreateNumericWidget(OPTIONS_TEXT + 13, OPTIONS_TEXT + 14, g_matchOptionsScreen->countDefault,
                                            g_matchOptionsScreen->countCap, 1);
#endif
#line 78
    selectList = SmpButton_CreateListWidget(OPTIONS_TEXT + 8, OPTIONS_TEXT + 9);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->selectWidget, selectList);
#else
#line 79
    {void **slot = &g_matchOptionsScreen->selectWidget; *slot = selectList;}
#endif
#line 80
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(selectList, MO_TEXT(0, GUEST_GET(g_matchOptionsSelectLabelFirst, char *), g_matchOptionsSelectLabelFirstByLanguage));
#else
#line 81
    SmpButton_AppendListText(selectList, MO_TEXT(0, g_matchOptionsSelectLabelFirst, g_matchOptionsSelectLabelFirstByLanguage));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->selectWidget, void *), MO_TEXT(1, GUEST_GET(g_matchOptionsSelectLabelSecond, char *), g_matchOptionsSelectLabelSecondByLanguage));
#else
#line 82
    SmpButton_AppendListText(g_matchOptionsScreen->selectWidget, MO_TEXT(1, g_matchOptionsSelectLabelSecond, g_matchOptionsSelectLabelSecondByLanguage));
#endif
#line 83
    cursorList = SmpButton_CreateListWidget(OPTIONS_TEXT + 15, OPTIONS_TEXT + 16);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->cursorWidget, cursorList);
#else
#line 84
    {void **slot = &g_matchOptionsScreen->cursorWidget; *slot = cursorList;}
#endif
#line 85
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(cursorList, MO_TEXT(2, GUEST_GET(g_matchOptionsCursorLabelFirst, char *), g_matchOptionsCursorLabelFirstByLanguage));
#else
#line 85
    SmpButton_AppendListText(cursorList, MO_TEXT(2, g_matchOptionsCursorLabelFirst, g_matchOptionsCursorLabelFirstByLanguage));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->cursorWidget, void *), MO_TEXT(3, GUEST_GET(g_matchOptionsCursorLabelSecond, char *), g_matchOptionsCursorLabelSecondByLanguage));
#else
#line 86
    SmpButton_AppendListText(g_matchOptionsScreen->cursorWidget, MO_TEXT(3, g_matchOptionsCursorLabelSecond, g_matchOptionsCursorLabelSecondByLanguage));
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->cursorWidget, void *), MO_TEXT(4, GUEST_GET(g_matchOptionsCursorLabelThird, char *), g_matchOptionsCursorLabelThirdByLanguage));
#else
#line 87
    SmpButton_AppendListText(g_matchOptionsScreen->cursorWidget, MO_TEXT(4, g_matchOptionsCursorLabelThird, g_matchOptionsCursorLabelThirdByLanguage));
#endif
#line 88
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->cursorWidget, void *), MO_TEXT(5, GUEST_GET(g_matchOptionsCursorLabelFourth, char *), g_matchOptionsCursorLabelFourthByLanguage));
#else
#line 88
    SmpButton_AppendListText(g_matchOptionsScreen->cursorWidget, MO_TEXT(5, g_matchOptionsCursorLabelFourth, g_matchOptionsCursorLabelFourthByLanguage));
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_matchOptionsScreen, struct MatchOptionsScreen *)->cursorWidget, void *), MO_TEXT(6, GUEST_GET(g_matchOptionsCursorLabelFifth, char *), g_matchOptionsCursorLabelFifthByLanguage));
#else
#line 89
    SmpButton_AppendListText(g_matchOptionsScreen->cursorWidget, MO_TEXT(6, g_matchOptionsCursorLabelFifth, g_matchOptionsCursorLabelFifthByLanguage));
#endif
#line 90
    SmpButton_WrapButtonWidget(OPTIONS_TEXT + 10);
    SmpButton_WrapButtonWidget(OPTIONS_TEXT + 11);
    SmpButton_WrapButtonWidget(OPTIONS_TEXT + 12);
    Frontend_LoadMatchOptionWidgets();
    Frontend_SyncMatchJoinSlots(0);
    Frontend_LoadMatchOptionWidgets();
    return 0;
}

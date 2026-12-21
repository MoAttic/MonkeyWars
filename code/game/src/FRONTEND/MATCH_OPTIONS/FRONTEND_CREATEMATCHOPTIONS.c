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

extern void *g_matchOptionsScreen;
extern void *g_matchOptionsSelectLabelFirst, *g_matchOptionsSelectLabelSecond, *g_matchOptionsCursorLabelFirst, *g_matchOptionsCursorLabelSecond, *g_matchOptionsCursorLabelThird, *g_matchOptionsCursorLabelFourth, *g_matchOptionsCursorLabelFifth;
extern void *Cache_AllocateMemory(s32 size);
extern void Frontend_InitMenuImage(void *, s32, s32, s32, s32);
extern s32 Join_CountOpenPlayerSlots(void);
extern void *Node_FindWidgetByResourceId(void *root, s32 identifier);
extern void Widget_SetWidgetFlag100(void *record, s32 enable);
extern void *ENG_CreateNumericWidget(s32, s32, s32, s32, s32);
extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, char *);
extern void SmpButton_WrapButtonWidget(s32);

s32 Frontend_CreateMatchOptions(void *root) {
    struct MatchOptionsScreen *screen;
    Shared_Game *settings;
    void *selectList;
    void *cursorList;

    screen = Cache_AllocateMemory(sizeof(*screen));
    ((g_matchOptionsScreen) = (screen));
    Frontend_InitMenuImage(screen->transition, 103, 0, 0, 0);
    ((struct MatchOptionsScreen *)(g_matchOptionsScreen))->countCap = Join_CountOpenPlayerSlots();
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
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->widget24) = (ENG_CreateNumericWidget(OPTIONS_TEXT + 4, OPTIONS_TEXT + 5, 0, 100, 1)));
#line 69
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->widget28) = (ENG_CreateNumericWidget(OPTIONS_TEXT + 2, OPTIONS_TEXT + 3, 0, 100, 1)));
#line 70
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->widget2C) = (ENG_CreateNumericWidget(OPTIONS_TEXT + 0, OPTIONS_TEXT + 1, 0, 100, 1)));
#line 71
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->widget30) = (ENG_CreateNumericWidget(OPTIONS_TEXT + 6, OPTIONS_TEXT + 7, 0, 100, 1)));
#line 72
    ((struct MatchOptionsScreen *)(g_matchOptionsScreen))->countDefault = 0;
    if (((struct MatchOptionsScreen *)(g_matchOptionsScreen))->countCap == 3) {
        ((struct MatchOptionsScreen *)(g_matchOptionsScreen))->countDefault = 1;
    }
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->widget34) = (ENG_CreateNumericWidget(OPTIONS_TEXT + 13, OPTIONS_TEXT + 14, ((struct MatchOptionsScreen *)(g_matchOptionsScreen))->countDefault,
                                            ((struct MatchOptionsScreen *)(g_matchOptionsScreen))->countCap, 1)));
#line 78
    selectList = SmpButton_CreateListWidget(OPTIONS_TEXT + 8, OPTIONS_TEXT + 9);
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->selectWidget) = (selectList));
#line 80
    settings = &g_gameSettings;
    SmpButton_AppendListText(selectList, MO_TEXT(0, ((char *)(g_matchOptionsSelectLabelFirst)), g_matchOptionsSelectLabelFirstByLanguage));
    SmpButton_AppendListText(((void *)(((struct MatchOptionsScreen *)(g_matchOptionsScreen))->selectWidget)), MO_TEXT(1, ((char *)(g_matchOptionsSelectLabelSecond)), g_matchOptionsSelectLabelSecondByLanguage));
#line 83
    cursorList = SmpButton_CreateListWidget(OPTIONS_TEXT + 15, OPTIONS_TEXT + 16);
    ((((struct MatchOptionsScreen *)(g_matchOptionsScreen))->cursorWidget) = (cursorList));
#line 85
    SmpButton_AppendListText(cursorList, MO_TEXT(2, ((char *)(g_matchOptionsCursorLabelFirst)), g_matchOptionsCursorLabelFirstByLanguage));
    SmpButton_AppendListText(((void *)(((struct MatchOptionsScreen *)(g_matchOptionsScreen))->cursorWidget)), MO_TEXT(3, ((char *)(g_matchOptionsCursorLabelSecond)), g_matchOptionsCursorLabelSecondByLanguage));
#line 87
    SmpButton_AppendListText(((void *)(((struct MatchOptionsScreen *)(g_matchOptionsScreen))->cursorWidget)), MO_TEXT(4, ((char *)(g_matchOptionsCursorLabelThird)), g_matchOptionsCursorLabelThirdByLanguage));
#line 88
    SmpButton_AppendListText(((void *)(((struct MatchOptionsScreen *)(g_matchOptionsScreen))->cursorWidget)), MO_TEXT(5, ((char *)(g_matchOptionsCursorLabelFourth)), g_matchOptionsCursorLabelFourthByLanguage));
#line 89
    SmpButton_AppendListText(((void *)(((struct MatchOptionsScreen *)(g_matchOptionsScreen))->cursorWidget)), MO_TEXT(6, ((char *)(g_matchOptionsCursorLabelFifth)), g_matchOptionsCursorLabelFifthByLanguage));
#line 90
    SmpButton_WrapButtonWidget(OPTIONS_TEXT + 10);
    SmpButton_WrapButtonWidget(OPTIONS_TEXT + 11);
    SmpButton_WrapButtonWidget(OPTIONS_TEXT + 12);
    Frontend_LoadMatchOptionWidgets();
    Frontend_SyncMatchJoinSlots(0);
    Frontend_LoadMatchOptionWidgets();
    return 0;
}

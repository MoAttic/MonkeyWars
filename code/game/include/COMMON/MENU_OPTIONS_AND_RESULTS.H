#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MENU_OPTIONS_AND_RESULTS_H
#define COMMON_MENU_OPTIONS_AND_RESULTS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
struct PlayerStatisticsCountView;
typedef struct PlayerStatisticsCountView PlayerStatisticsCountView;


struct PlayerStatisticsCountView;
struct PlayerStatisticsCountView {
    char pad0[2];
    s16 totalDeaths;
    s16 totalKills;
    char pad6[0x96 - 6];
};

struct CompactOptionsCommitContext;
typedef struct CompactOptionsCommitContext CompactOptionsCommitContext;

struct StateFrontendHandlePlayModeShortcut;
struct StateFrontendHandlePlayModeShortcut {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 23
    void *first;
#endif
#line 24
    char pad4[0x18 - 4];
    s32 value;
};



struct OptionsCommitContext;
struct OptionsCommitContext {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr menu;
#else
#line 32
    void *menu;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr title;
#else
#line 33
    void *title;
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gammaSlider;
#else
#line 34
    void * gammaSlider;
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bloodModeList;
#else
#line 35
    void * bloodModeList;
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr twoPlayerScreenList;
#else
#line 36
    void * twoPlayerScreenList;
#endif
#line 37
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resolutionList;
#else
#line 37
    void * resolutionList;
#endif
#line 38
    s32 reserved18[2];
    s32 value;
    s32 state;
};







struct ChoiceMenuCellView;
struct MenuFrontendUpdatePlayModeMenu;
struct StateFrontendUpdatePlayModeMenu;
struct StateFrontendUpdatePlayModeMenu {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr menu;
#else
#line 53
    struct MenuFrontendUpdatePlayModeMenu *menu;
#endif
#line 54
    char pad4[0x8 - 0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr list;
#else
#line 55
    struct ChoiceMenuCellView *list;
#endif
#line 56
    s32 opening;
    char pad10[0x14 - 0x10];
    s32 delay;
    s32 target;
};


struct TabOptionsCommitContext;
struct TabOptionsCommitContext {
    char pad0[0x50];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gammaSlider;
#else
#line 66
    void * gammaSlider;
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bloodModeList;
#else
#line 67
    void * bloodModeList;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resolutionList;
#else
#line 68
    void * resolutionList;
#endif
#line 69
};

struct TabOptionsCommitContext;
typedef struct TabOptionsCommitContext TabOptionsCommitContext;

struct MessageScreen;
struct MessageScreen {
    char pad0[0x1C];
    s32 shown;
    char pad20[0x30 - 0x20];
    s32 mode;
    s32 next_mode;
    char pad38[0x44 - 0x38];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 82
    void *window;
#endif
#line 83
    char pad48[0x4C - 0x48];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr second_window;
#else
#line 84
    void *second_window;
#endif
#line 85
    char pad50[0x60 - 0x50];
    s32 timer;
};


struct CompactOptionsCommitContext;
struct CompactOptionsCommitContext {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gammaSlider;
#else
#line 92
    void * gammaSlider;
#endif
#line 93
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bloodModeList;
#else
#line 93
    void * bloodModeList;
#endif
#line 94
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resolutionList;
#else
#line 94
    void * resolutionList;
#endif
#line 95
};


struct OptionsCommitContext;
typedef struct OptionsCommitContext OptionsCommitContext;


extern int g_loadoutWeaponIds[];
extern int g_trialBonusWeaponIds[];
extern int g_trialSpecialWeaponIds[];




extern void Menu_ReleaseOptionsScene_Optiontransition();

extern s32 ScenarioSetup_IsCupSelected(void);
enum MatchEnd {
    MATCH_END_TIME_UP,
    MATCH_END_SCORE_LIMIT,
    MATCH_END_TAG_LIMIT,
    MATCH_END_POINT_TARGET
};
extern f32 g_resultBadgeDrawParameters[];
extern f32 g_resultBadgeDefaultAlpha;
extern void Frontend_DrawResultSelectionPreview(void);

extern void Menu_SetOptionsSceneSelection(s32);

extern char g_characterAndTimeFormatText[];
extern char g_resultsBestTimeFormat[];
extern char g_resultsBestTimePlaceholder[];
extern void Random_ReplaceTextOccurrences(char *, char *, char *);


extern s32 Control_IsControllerConnected(s32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_OPTIONS_AND_RESULTS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_OPTIONS_AND_RESULTS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

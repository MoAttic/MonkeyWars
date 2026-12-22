#include "PORT/PTR_OPS.H"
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
    void *first;
#line 24
    void *prompt, *title;
    s32 mode, reserved, state;
    s32 value;
};
















struct CompactOptionsCommitContext;
struct CompactOptionsCommitContext {
    void *gammaSlider;
#line 93
    void *bloodModeList;
#line 94
    void *resolutionList;
#line 95
};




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
#if defined(__has_include)
#endif
#endif

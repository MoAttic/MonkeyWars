/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test for 64 bit guest pointer reads in Scene_ShowResultsGoal, Results_UpdateResultsHeading,
   and Achieve_CreateResultsScreen across both US and EU builds. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Scene_ShowResultsGoal(void);
extern void Results_UpdateResultsHeading(void);
extern s32 Achieve_CreateResultsScreen(MenuWidget *menu);

typedef struct ResultsText {
    N64cGuestPtr text;
    s32 length;
} ResultsText;

typedef struct ResultsCourse {
    u8 reservedBytes[0x21];
    u8 laps;
    u8 targetCount;
    u8 rounds;
    u8 timeLimit;
    u8 reservedBytes1[3];
    u8 lives;
} ResultsCourse;

typedef struct LevelChallenge {
    u8 reservedBytes2[4];
    u8 character;
    u8 reservedWord;
    u16 weapons[8];
} LevelChallenge;

#define GUEST_BASE 0x800D0000u
#define GUEST_PROFILES_BASE 0x800F0000u

static struct {
    char strings[0x1000];
    ResultsText level_name_rec;
    ResultsCourse stage_preset;
    LevelChallenge challenge;
    N64cGuestPtr challenge_ptr_slot;
    struct ResultsHeadingName heading_names[4];
    struct ResultsHeadingScreen heading_screen;
    ModelPreviewScreen preview_screen;
    MenuWidget widgets[16];
    char scratch_heap[0x1000];
} arena;

#undef g_localPlayerProfiles
_Alignas(Profile) unsigned char g_localPlayerProfiles[4 * sizeof(Profile)];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, Profile[4])
static unsigned int str_used;
static N64cGuestPtr rank_title_guest;

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    if (word >= GUEST_PROFILES_BASE && word - GUEST_PROFILES_BASE < sizeof g_localPlayerProfiles) {
        return (char *)&g_localPlayerProfiles + (word - GUEST_PROFILES_BASE);
    }
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&g_localPlayerProfiles &&
        (const char *)host < (const char *)&g_localPlayerProfiles + sizeof g_localPlayerProfiles) {
        return (unsigned int)((const char *)host - (const char *)&g_localPlayerProfiles) + GUEST_PROFILES_BASE;
    }
    assert((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

static N64cGuestPtr put_guest_str(const char *s) {
    N64cGuestPtr p;
    size_t len = strlen(s) + 1;
    assert(str_used + len <= sizeof arena.strings);
    memcpy(arena.strings + str_used, s, len);
    p.gword = n64c_guest_word(arena.strings + str_used);
    str_used += (unsigned int)((len + 3u) & ~3u);
    return p;
}

/* Captured Cinema_AddMessage lines. */
static char captured_msgs[8][64];
static int captured_count;

void Cinema_ClearMessageCount(void) {
    captured_count = 0;
    memset(captured_msgs, 0, sizeof captured_msgs);
}

void Cinema_AddMessage(char *msg) {
    assert(msg != 0);
    assert(captured_count < 8);
    strncpy(captured_msgs[captured_count], msg, 63);
    captured_msgs[captured_count][63] = '\0';
    captured_count++;
}

s32 XStdio_FormatBuffer(char *out, const char *fmt, ...) {
    va_list ap;
    int n;
    assert(out != 0 && fmt != 0);
    va_start(ap, fmt);
    n = vsnprintf(out, 64, fmt, ap);
    va_end(ap);
    return (s32)n;
}

void Libc_CopyBytes(void *dst, const void *src, s32 len) {
    memcpy(dst, src, (size_t)len);
}

void XPlus_CopyString(char *dst, char *src) {
    assert(dst != 0 && src != 0);
    strcpy(dst, src);
}

void XPlus_FillMemory(void *dst, s32 val, s32 len) {
    memset(dst, val, (size_t)len);
}

char *XPlus_UppercaseString(char *s) {
    return s;
}

void Random_ReplaceTextOccurrences(char *dst, char *needle, char *replacement) {
    char buf[64];
    char *pos = strstr(dst, needle);
    if (!pos) return;
    size_t head = (size_t)(pos - dst);
    snprintf(buf, sizeof buf, "%.*s%s%s", (int)head, dst, replacement, pos + strlen(needle));
    strcpy(dst, buf);
}

/* Shared globals expected by the game units. */
Shared_World g_world;
Shared_Game g_gameSettings;
s32 g_selectedLevelId = 35;
LevelGoal g_currentResultMode;
N64cGuestPtr g_currentStagePreset;
N64cGuestPtr g_trialCatalogueScreen;
N64cGuestPtr g_resultsModelPreviewScreen;
#undef g_playerSettings
_Alignas(SlotSelectionPlayerConfig) unsigned char g_playerSettings[4 * sizeof(SlotSelectionPlayerConfig)];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, SlotSelectionPlayerConfig[4])
MenuMatchGlobals g_frontendScreenStatus;
u8 g_languageIndex = 0;
f32 g_resultTimeToSeconds = 0.05f;
f32 g_resultPreviewDefaultAlpha = 1.0f;
f32 g_menuModelFillColor[4];

char g_levelIndexText[16] = "lvlidx";
char g_levelNameText[16] = "lvlname";
char g_resultsNameFormat_de[32] = "VS %s";
char g_resultsHeadingText[32] = "EU VS %s";
char g_cResource_UnpackRequestEntry[16] = "unpack";
char g_sceneResourceRequestSpareDe[16] = "res";
char g_sceneUnpackRequestSpare[16] = "spare";
char g_characterAndTimeFormatText[8] = "%s";
char g_resultsBestTimeFormat[16] = "%d:%02d";
char g_resultsBestTimeFormatEuro[16] = "%d:%02d";
char g_resultsBestTimePlaceholder[8] = "%s";
char g_resultsBestTimePlaceholderEuro[8] = "%s";

int g_resultsThreePlayerHeadingText;
int g_resultsFourPlayerHeadingText;
int g_resultsThreePlayerHeadingTranslations[4];
int g_resultsFourPlayerHeadingTranslations[4];

struct ResultsHeadingCharacter g_resultCharacterHeadings[4];
struct ResultsHeadingCharacter g_resultCharacterHeadingTranslations[4];

/* US/non-EU 4-byte guest pointer globals. */
N64cGuestPtr g_characterPreviewTextReferenceShared1;
N64cGuestPtr g_characterPreviewTextReferenceShared2;
N64cGuestPtr g_characterPreviewTextReferenceShared3;
N64cGuestPtr g_characterPreviewTextReferenceShared4;
N64cGuestPtr g_characterPreviewTextReferenceShared5;
N64cGuestPtr g_resultsRoundsOneFormat;
N64cGuestPtr g_resultsRoundsTwoFormat;
N64cGuestPtr g_resultsRoundsThreeFormat;
N64cGuestPtr g_resultsLapsOneFormat;
N64cGuestPtr g_resultsLapsTwoFormat;
N64cGuestPtr g_resultsLapsThreeFormat;
N64cGuestPtr g_resultsLapsFourFormat;
N64cGuestPtr g_resultsLapsFiveFormat;
N64cGuestPtr g_resultsGoalOneFormat;
N64cGuestPtr g_resultsGoalTwoFormat;
N64cGuestPtr g_resultsTimeLimitFormat;
N64cGuestPtr g_resultsMinutesSecondsOneFormat;
N64cGuestPtr g_resultsMinutesSecondsTwoFormat;
N64cGuestPtr g_resultsMinutesOneFormat;
N64cGuestPtr g_resultsMinutesTwoFormat;
N64cGuestPtr g_resultsPlayerOrLivesOneFormat;
N64cGuestPtr g_pakDialogTextReferenceShared1;
N64cGuestPtr g_resultsGoalLabelFormat;
N64cGuestPtr g_resultsGoalValueFormat;
N64cGuestPtr g_slotSelectionTextReferenceShared4;

N64cGuestPtr g_resultCharacterUnlockFormat;
N64cGuestPtr g_resultUnavailableText;
N64cGuestPtr g_resultPreviouslyCompletedText;
N64cGuestPtr g_resultModeHeadingText;
N64cGuestPtr g_resultTrialModeText;
N64cGuestPtr g_resultChallengeModeText;
N64cGuestPtr g_resultCampaignCompleteText;
N64cGuestPtr g_resultTrialsCompleteText;

/* EU localized 4-byte guest pointer tables. */
N64cGuestPtr g_characterPreviewTextReferenceEu1[4];
N64cGuestPtr g_characterPreviewTextReferenceShared6[4];
N64cGuestPtr g_characterPreviewTextReferenceEu3[4];
N64cGuestPtr g_characterPreviewTextReferenceShared7[4];
N64cGuestPtr g_characterPreviewTextReferenceShared8[4];
N64cGuestPtr g_resultsRoundsOneFormatLocalized[4];
N64cGuestPtr g_resultsRoundsTwoFormatLocalized[4];
N64cGuestPtr g_resultsRoundsThreeFormatLocalized[4];
N64cGuestPtr g_resultsLapsOneFormatLocalized[4];
N64cGuestPtr g_resultsLapsTwoFormatLocalized[4];
N64cGuestPtr g_resultsLapsThreeFormatLocalized[4];
N64cGuestPtr g_resultsLapsFourFormatLocalized[4];
N64cGuestPtr g_resultsLapsFiveFormatLocalized[4];
N64cGuestPtr g_resultsGoalOneFormatLocalized[4];
N64cGuestPtr g_resultsGoalTwoFormatLocalized[4];
N64cGuestPtr g_resultsTimeLimitFormatLocalized[4];
N64cGuestPtr g_resultsMinutesSecondsOneFormatLocalized[4];
N64cGuestPtr g_resultsMinutesSecondsTwoFormatLocalized[4];
N64cGuestPtr g_resultsMinutesOneFormatLocalized[4];
N64cGuestPtr g_resultsMinutesTwoFormatLocalized[4];
N64cGuestPtr g_resultsPlayerOrLivesOneFormatLocalized[4];
N64cGuestPtr g_resultsPlayerOrLivesTwoFormatLocalized[4];
N64cGuestPtr g_resultsGoalLabelFormatLocalized[4];
N64cGuestPtr g_resultsGoalValueFormatLocalized[4];
N64cGuestPtr g_slotSelectionTextReferenceEu7[4];

N64cGuestPtr g_resultCharacterUnlockTranslations[4];
N64cGuestPtr g_resultPreviouslyCompletedTranslations[4];
N64cGuestPtr g_resultCampaignCompleteTranslations[4];
N64cGuestPtr g_resultTrialsCompleteTranslations[4];
N64cGuestPtr g_resultUnavailableTranslations[4];
N64cGuestPtr g_resultFirstHeadingTranslations[4];
N64cGuestPtr g_resultModeHeadingTranslations[4];
N64cGuestPtr g_resultTrialModeTranslations[4];
N64cGuestPtr g_resultChallengeModeTranslations[4];

/* Stubs for helpers called by the tested functions. */
s32 SetN64_GetDirectoryEntry(s32 *dir, s32 bank, s32 level) { (void)dir; (void)bank; return level; }
s32 Cache_RequestWordCountedResourcePinned(s32 a, void **handle, s32 entry, void *name) {
    (void)a; (void)entry; (void)name;
    *handle = &arena.level_name_rec;
    return 0;
}
ResultsText *Cache_RequestPackSection(s32 a, void *h, s32 b, s32 c, void *w, s32 d, void *n) {
    (void)a; (void)h; (void)b; (void)c; (void)w; (void)d; (void)n;
    return &arena.level_name_rec;
}
void Cache_ReleaseResource(s32 a, void *p) { (void)a; (void)p; }
u8 Player_GetLevelProgress(Profile *p, s32 slot) { (void)p; (void)slot; return 0; }
void Scene_ReleaseCachedLevelData(Shared_World *w) { (void)w; }
void *Cache_RequestResource(s32 a, u32 b, u32 c, u32 d, u32 e, s32 f, void *g, const char *h, u32 i) {
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i;
    return &arena.challenge_ptr_slot;
}
s32 SetN64_LocatePackSection(s32 a, s32 b, s32 c, s32 *size) { (void)a; (void)b; (void)c; *size = 32; return 1; }
s32 Key_FindKeyIndex(s32 key) { return key; }

void *Cache_AllocateMemory(s32 size) {
    assert((size_t)size <= sizeof arena.preview_screen);
    memset(&arena.preview_screen, 0, sizeof arena.preview_screen);
    return &arena.preview_screen;
}
void Frontend_InitMenuImage(void *s, s32 a, s32 b, s32 c, s32 d) { (void)s; (void)a; (void)b; (void)c; (void)d; }
void Frontend_StartMenuImageTransition(void *s) { (void)s; }
void CPlayerPreview_ResetSelectionMessageState(void) {}
void Achieve_MarkLevelPlayed(s32 p) { (void)p; }
s32 Defs_TestBit(void *bitArray, s32 index) { (void)bitArray; (void)index; return 0; }
void Defs_SetBitValue(u8 *a, s32 b, s32 c) { (void)a; (void)b; (void)c; }
s32 Match_ApplyLevelCompletionReward(s32 p) { (void)p; return -1; }
char *Match_GetResultText(s32 m) { (void)m; return 0; }
char *Match_UpdateRankText(s32 p) { (void)p; return (char *)n64c_guest_pointer(rank_title_guest.gword); }
void Achieve_UpdateUnlockTiers(s32 p) { (void)p; }
s32 Achieve_AwardCharacterCompletionUnlock(s32 p) { (void)p; return 0; }
int NativeQuickMatch_FormatIntroOverlay(char *mode_line, char *desc_line, char *limit_line, int capacity) {
    (void)mode_line;
    (void)desc_line;
    (void)limit_line;
    (void)capacity;
    return 0;
}
void Widget_SetWidgetFlag08(MenuWidget *w, s32 v) { (void)w; (void)v; }
void Widget_SetWidgetFlag100(MenuWidget *w, s32 v) { (void)w; (void)v; }
void Scene_CopyLevelName(Shared_World *w, s32 l, char *out, s32 lim) { (void)w; (void)l; (void)lim; strcpy(out, "ARENA"); }
void SmpButton_WrapButtonWidget(s32 id) { (void)id; }
void Tsmos_DeactivateControllerState(void) {}
s32 Frontend_InitModelPreviewTransform(void *s, s32 a, CVector3 b, CVector3 c) {
    (void)s; (void)a; (void)b; (void)c; return 0;
}
void Frontend_SetPreviewRotation(void *s, CVector3 a) { (void)s; (void)a; }
void Frontend_SetPreviewRotationSpeed(void *s, CVector3 a) { (void)s; (void)a; }
s32 Model_SetPreviewModel(void *s, s32 m) { (void)s; (void)m; return 0; }

char g_resultPercentFormat[8] = "%d%%";
char g_resultPreviewNumberFormatUs[8] = "%d";
char g_resultPreviewNumberFormatEu[8] = "%d";
char k_AchieveEncodedBytes[8] = "%d";
s32 g_playerCountedShots[4];
s32 g_playerHitCounts[4];
struct PlayerSettingsOptionRow g_characterPortraitRecords[4];
int g_resultAchievementBadgeImages[64];
f32 g_resultPreviewSmallScale = 0.009f;
f32 g_resultPreviewLargeScale = 0.3f;
f32 g_resultPreviewLowerCameraScale = 0.3f;
f32 g_resultPreviewCameraZ[2] = {-100.0f, -30.0f};
f32 g_resultPreviewRotationSpeedY[2] = {3.0f, -5.0f};
void *Achieve_CopyPreset(s32 stage, s32 mode, s32 unk) { (void)stage; (void)mode; (void)unk; return &arena.stage_preset; }
char *Node_GetStringByIndex(s32 idx) { (void)idx; return "CHAR %s"; }
MenuWidget *Node_FindWidgetByResourceId(void *win, s32 id) {
    (void)win;
    return &arena.widgets[id & 15];
}
/* Unused symbols in other functions of the linked TUs (stripped by --gc-sections). */
void Preview_DrawMenuModelItem(void *p) { (void)p; }

static void init_tables(void) {
    int lang;
    N64cGuestPtr p_lvl = put_guest_str("LAVA PIT");
    rank_title_guest = put_guest_str("CHAMPION");
    arena.level_name_rec.text = p_lvl;
    arena.level_name_rec.length = (s32)strlen("LAVA PIT") + 1;

    g_resultsRoundsOneFormat = put_guest_str("%d ROUND");
    g_resultsRoundsTwoFormat = put_guest_str("%d ROUNDS");
    g_resultsRoundsThreeFormat = put_guest_str("%d TEAM ROUNDS");
    g_resultsLapsOneFormat = put_guest_str("%d LAP");
    g_resultsLapsTwoFormat = put_guest_str("%d LAPS");
    g_resultsLapsThreeFormat = put_guest_str("%d TEAM LAPS");
    g_resultsLapsFourFormat = put_guest_str("%d SINGLE LAP");
    g_resultsLapsFiveFormat = put_guest_str("%d SINGLE LAPS");
    g_resultsGoalOneFormat = put_guest_str("%d FRAG");
    g_resultsGoalTwoFormat = put_guest_str("%d FRAGS");
    g_resultsTimeLimitFormat = put_guest_str("%d SEC");
    g_resultsMinutesSecondsOneFormat = put_guest_str("%dM %dS");
    g_resultsMinutesSecondsTwoFormat = put_guest_str("%dMS %dS");
    g_resultsMinutesOneFormat = put_guest_str("%d MIN");
    g_resultsMinutesTwoFormat = put_guest_str("%d MINS");
    g_resultsPlayerOrLivesOneFormat = put_guest_str("%d LIFE");
    g_pakDialogTextReferenceShared1 = put_guest_str("%d LIVES");
    g_resultsGoalLabelFormat = put_guest_str("GOAL %s");
    g_resultsGoalValueFormat = put_guest_str("%s VS %s");
    g_slotSelectionTextReferenceShared4 = put_guest_str("TEAM PLAY");
    g_characterPreviewTextReferenceShared1 = put_guest_str("C1");
    g_characterPreviewTextReferenceShared2 = put_guest_str("C2");
    g_characterPreviewTextReferenceShared3 = put_guest_str("C3");
    g_characterPreviewTextReferenceShared4 = put_guest_str("C4");
    g_characterPreviewTextReferenceShared5 = put_guest_str("C5");

    g_resultCharacterUnlockFormat = put_guest_str("UNLOCKED %s");
    g_resultUnavailableText = put_guest_str("UNAVAIL");
    g_resultPreviouslyCompletedText = put_guest_str("DONE");
    g_resultModeHeadingText = put_guest_str("MODE");
    g_resultTrialModeText = put_guest_str("TRIAL");
    g_resultChallengeModeText = put_guest_str("CHALLENGE");
    g_resultCampaignCompleteText = put_guest_str("CAMPAIGN DONE");
    g_resultTrialsCompleteText = put_guest_str("TRIALS DONE");

    g_resultsThreePlayerHeadingText = (int)put_guest_str("3P HEAD").gword;
    g_resultsFourPlayerHeadingText = (int)put_guest_str("4P HEAD").gword;

    for (lang = 0; lang < 4; lang++) {
        g_resultsRoundsOneFormatLocalized[lang] = g_resultsRoundsOneFormat;
        g_resultsRoundsTwoFormatLocalized[lang] = g_resultsRoundsTwoFormat;
        g_resultsRoundsThreeFormatLocalized[lang] = g_resultsRoundsThreeFormat;
        g_resultsLapsOneFormatLocalized[lang] = g_resultsLapsOneFormat;
        g_resultsLapsTwoFormatLocalized[lang] = g_resultsLapsTwoFormat;
        g_resultsLapsThreeFormatLocalized[lang] = g_resultsLapsThreeFormat;
        g_resultsLapsFourFormatLocalized[lang] = g_resultsLapsFourFormat;
        g_resultsLapsFiveFormatLocalized[lang] = g_resultsLapsFiveFormat;
        g_resultsGoalOneFormatLocalized[lang] = g_resultsGoalOneFormat;
        g_resultsGoalTwoFormatLocalized[lang] = g_resultsGoalTwoFormat;
        g_resultsTimeLimitFormatLocalized[lang] = g_resultsTimeLimitFormat;
        g_resultsMinutesSecondsOneFormatLocalized[lang] = g_resultsMinutesSecondsOneFormat;
        g_resultsMinutesSecondsTwoFormatLocalized[lang] = g_resultsMinutesSecondsTwoFormat;
        g_resultsMinutesOneFormatLocalized[lang] = g_resultsMinutesOneFormat;
        g_resultsMinutesTwoFormatLocalized[lang] = g_resultsMinutesTwoFormat;
        g_resultsPlayerOrLivesOneFormatLocalized[lang] = g_resultsPlayerOrLivesOneFormat;
        g_resultsPlayerOrLivesTwoFormatLocalized[lang] = g_pakDialogTextReferenceShared1;
        g_resultsGoalLabelFormatLocalized[lang] = g_resultsGoalLabelFormat;
        g_resultsGoalValueFormatLocalized[lang] = g_resultsGoalValueFormat;
        g_slotSelectionTextReferenceEu7[lang] = g_slotSelectionTextReferenceShared4;
        g_characterPreviewTextReferenceEu1[lang] = g_characterPreviewTextReferenceShared1;
        g_characterPreviewTextReferenceShared6[lang] = g_characterPreviewTextReferenceShared2;
        g_characterPreviewTextReferenceEu3[lang] = g_characterPreviewTextReferenceShared3;
        g_characterPreviewTextReferenceShared7[lang] = g_characterPreviewTextReferenceShared4;
        g_characterPreviewTextReferenceShared8[lang] = g_characterPreviewTextReferenceShared5;

        g_resultCharacterUnlockTranslations[lang] = g_resultCharacterUnlockFormat;
        g_resultPreviouslyCompletedTranslations[lang] = g_resultPreviouslyCompletedText;
        g_resultCampaignCompleteTranslations[lang] = g_resultCampaignCompleteText;
        g_resultTrialsCompleteTranslations[lang] = g_resultTrialsCompleteText;
        g_resultUnavailableTranslations[lang] = g_resultUnavailableText;
        g_resultFirstHeadingTranslations[lang] = g_resultModeHeadingText;
        g_resultModeHeadingTranslations[lang] = g_resultModeHeadingText;
        g_resultTrialModeTranslations[lang] = g_resultTrialModeText;
        g_resultChallengeModeTranslations[lang] = g_resultChallengeModeText;

        g_resultsThreePlayerHeadingTranslations[lang] = g_resultsThreePlayerHeadingText;
        g_resultsFourPlayerHeadingTranslations[lang] = g_resultsFourPlayerHeadingText;
    }

    arena.heading_names[0].text = put_guest_str("TUROK");
    arena.heading_names[1].text = put_guest_str("TUROK-FR");
    g_resultCharacterHeadings[0].name.gword = n64c_guest_word(&arena.heading_names[0]);
    g_resultCharacterHeadingTranslations[0].name.gword = n64c_guest_word(&arena.heading_names[0]);

    arena.challenge.character = 0;
    arena.challenge_ptr_slot.gword = n64c_guest_word(&arena.challenge);
    g_world.level = g_selectedLevelId;
    g_world.resourceHandle.gword = n64c_guest_word(&arena.challenge_ptr_slot);
    g_world.resourceKey = g_selectedLevelId;

    arena.stage_preset.rounds = 3;
    arena.stage_preset.laps = 2;
    arena.stage_preset.targetCount = 5;
    arena.stage_preset.timeLimit = 95;
    arena.stage_preset.lives = 4;
    g_currentStagePreset.gword = n64c_guest_word(&arena.stage_preset);
}

int main(void) {
    init_tables();

    /* 1. Scene_ShowResultsGoal: 1P Trials (mode=1, kind=3 default targets >= 2). */
    g_gameSettings.controllerMode = 1;
    g_gameSettings.language = 1;
    g_languageIndex = 1;
    g_currentResultMode.kind = 3;
    g_currentResultMode.goal = 0;
    Scene_ShowResultsGoal();
    assert(captured_count == 3);
    assert(strcmp(captured_msgs[0], "LAVA PIT") == 0);
    assert(strcmp(captured_msgs[1], "5 FRAGS") == 0);
    assert(strcmp(captured_msgs[2], "1 LIFE") == 0);

    /* 2. Scene_ShowResultsGoal: Challenge (mode=4, kind=0 rounds >= 2) exercises character->name[lang].text! */
    g_gameSettings.controllerMode = 4;
    g_currentResultMode.kind = 0;
    Scene_ShowResultsGoal();
    assert(captured_count == 4);
    assert(strcmp(captured_msgs[0], "LAVA PIT") == 0);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    assert(strcmp(captured_msgs[1], "EU VS TUROK-FR") == 0);
#else
    assert(strcmp(captured_msgs[1], "VS TUROK") == 0);
#endif
    assert(strcmp(captured_msgs[2], "3 ROUNDS") == 0);
    assert(strcmp(captured_msgs[3], "4 LIVES") == 0);

    /* 3. Scene_ShowResultsGoal: Time trial (mode=3, kind=1 laps, timeLimit=95 -> 1M 35S). */
    g_gameSettings.controllerMode = 3;
    g_currentResultMode.kind = 1;
    Scene_ShowResultsGoal();
    assert(captured_count == 3);
    assert(strcmp(captured_msgs[1], "2 LAPS") == 0);
    assert(strcmp(captured_msgs[2], "1M 35S") == 0);

    /* 4. Scene_ShowResultsGoal: 2P Trials (mode=2, kind=3 goal=9). */
    g_gameSettings.controllerMode = 2;
    g_currentResultMode.kind = 3;
    g_currentResultMode.goal = 9;
    Scene_ShowResultsGoal();
    assert(captured_count == 2);
    assert(strcmp(captured_msgs[1], "C3 VS C1") == 0);

    /* 5. Results_UpdateResultsHeading: mode 1 (character name) and mode 4 (RES_HEAD4). */
    memset(&arena.heading_screen, 0, sizeof arena.heading_screen);
    arena.heading_screen.window.gword = n64c_guest_word(&arena.widgets[0]);
    g_trialCatalogueScreen.gword = n64c_guest_word(&arena.heading_screen);
    g_gameSettings.controllerMode = 1;
    g_gameSettings.playerSettings[0].character = 0;
    Results_UpdateResultsHeading();
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    assert(strcmp(arena.heading_screen.heading, "CHAR TUROK-FR") == 0);
#else
    assert(strcmp(arena.heading_screen.heading, "CHAR TUROK") == 0);
#endif
    g_gameSettings.controllerMode = 4;
    Results_UpdateResultsHeading();
    assert(strcmp(arena.heading_screen.heading, "4P HEAD") == 0);

    /* 6. Achieve_CreateResultsScreen: character unlock path (mode=1, humanWon=1, level=35). */
    g_gameSettings.controllerMode = 1;
    g_gameSettings.humanWon = 1;
    g_playerSettings[0].active = 1;
    g_selectedLevelId = 35;
    Achieve_CreateResultsScreen(&arena.widgets[0]);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    assert(strcmp(arena.preview_screen.resultText, "UNLOCKED TUROK-FR") == 0);
#else
    assert(strcmp(arena.preview_screen.resultText, "UNLOCKED TUROK") == 0);
#endif

    puts("results_goal_guest64: ok");
    return 0;
}

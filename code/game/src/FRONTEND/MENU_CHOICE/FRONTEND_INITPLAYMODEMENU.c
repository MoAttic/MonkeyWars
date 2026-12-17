#include "PORT/STORAGE_VIEW.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYERPROFILES.H"
#include "RESMGR/X_PLUS.H"


#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ALAUXBUS_S.H"
#include "FRONTEND/SCREEN.H"
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
extern void SmXlate_SwitchScreen(s32);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern void Join_SeatJoinRequests(void);
extern void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern void Player_InitializeProfileSlot(s32);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);
extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);
extern void Stage_StartConfiguredMatch(void);
extern s32 SmpSlider_GetTransitionMode(void *);
#endif

#if !RAGE_NATIVE_SETTINGS
#line 15
#endif
extern GUEST_PTR_FIELD(void *) g_currentStagePreset;
#define g_currentStagePreset STORAGE_VIEW(g_currentStagePreset, GUEST_FIELD(unsigned char *))

/* g_playerSettings_Achieve is the hub's SlotSelectionPlayerConfig array: eight 0x96-byte records at Game+0xD0.
   This unit reaches them only as settings->playerSettings and declares nothing here. */

extern void MarkMenuEventHandled(void);

extern short Menu_GetFocusedElementId(void);

extern void Player_InitializeProfile(char *);

extern void PAKInterface_SetScreenPhase(s32);

extern void Player_SetAchievementFlag7(char *, s32);

extern void SmpSlider_SetTransitionMode(void *, s32);

/* Applies the play mode picked on the front-end menu: sets the next screen, the controller mode and which players
 * join, then hands the screen record on. */
/* The options screen record g_playModeMenuState (Frontend_InitPlayModeMenu allocates its 0x1C bytes): the menu music handle, the
 * prompt and title widgets, the controller mode, the screen state and the screen Frontend_ApplyModeChoice goes to. */
#if __SIZEOF_POINTER__ > 4
typedef struct OptionsScreen {
    N64cGuestPtr music;
    N64cGuestPtr prompt;
    N64cGuestPtr title;
    s32 mode;
    s32 pad10;
    s32 state;
    s32 nextScreen;
} OptionsScreen;
#else
#line 37
typedef struct OptionsScreen {
    void *music;
    void *prompt;
    MenuWidget *title;
    s32 mode;
    s32 pad10;
    s32 state;
    s32 nextScreen;
} OptionsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playModeMenuState;
#else
#line 63
extern GUEST_PTR_FIELD(void *) g_playModeMenuState;
#define g_playModeMenuState STORAGE_VIEW(g_playModeMenuState, OptionsScreen *)
#endif

extern s8 g_profileSlotEnabledFlags[];
extern u8 g_profileUnlockGroupFlags[];
#if RAGE_NATIVE_SETTINGS
extern int n64c_enable_all_unlocks(void);
#endif
extern void ScenarioSetup_SetCupCategory(int);
extern void Random_SetSelectedStage(s32, s32);
extern void Tsmos_SetIdleTimer(f32);
extern void Tsmos_ActivateControllerState(void);
extern void *Cache_AllocateMemory(s32 size);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Widget_SetWidgetFlag100(void *, s32);
extern void Widget_SetWidgetFlag08(void *, s32);
extern void SmpButton_WrapButtonWidget(s32);
extern void Focus_AdvanceActiveSlot(int *);
extern s32 Control_IsControllerConnected(s32);
extern void *SmpFade_CreateFadeWidget(s32, s32);
extern void SmpSlider_DisableTransition(void *);
extern MenuWidget *SmpFlicker_CreateFlickerWidget(s32, s32);
extern u32 Menu_GetBlockedScreenOwner(void);
#if defined(VERSION_EU_X)
#define WID_42 68
#define WID_43 69
#define WID_44 70
#define WID_45 71
#define WID_46 72
#define WID_47 75
#define WID_48 77
#define WID_4A 78
#define WID_4B 73
#define WID_4C 74
#define WID_49 76
#else
#define WID_4A 74
#define WID_4B 75
#define WID_4C 76
#define WID_42 66
#define WID_43 67
#define WID_44 68
#define WID_45 69
#define WID_46 70
#define WID_47 71
#define WID_48 72
#define WID_49 73
#endif
/* Builds the options screen: clears the per-player settings, retires bots that are no longer wanted, allocates
 * the screen record in g_playModeMenuState and picks the button layout. The layout is 3 when any human is on a pad
 * that Defs_TestBit reports in group 0 (or the game flag 0x20000000 is set), 2 for group 1, else the
 * default; it positions the first widget and shows or hides the sibling widgets. */
s32 Frontend_InitPlayModeMenu(void *menu) {
    CGameStatus *counters = &g_gameSettings.counters;
    MenuWidget *title;
    MenuWidget *widget;
    s32 i;
    s32 layout;
    s32 groupA;
    s32 groupB;
    s32 groupC;
#if !RAGE_NATIVE_SETTINGS
#line 103
    s32 mode;
#line 103
#endif

#ifdef RAGE_NATIVE_SETTINGS
    Frontend_ResetMainMenuWhoosh();
#endif
    ScenarioSetup_SetCupCategory(-1);
    Random_SetSelectedStage(0, 0);
    counters->humanWon = 0;
    Tsmos_SetIdleTimer(0.0f);
    g_gameSettings.local = 1;

    for (i = 0; i < 8; i++) {
        { Shared_PlayerSettingsRecord *entry = &g_gameSettings.playerSettings[i];
        entry->enabled = 0;
        entry->locked = 0; }
    }
    for (i = 0; i < 4; i++) {
        if (g_localPlayerProfiles[i].player >= 0 && g_profileSlotEnabledFlags[i * sizeof(Profile)] == 1) {
            Player_InitializeProfile((char *)&g_localPlayerProfiles[i]);
            g_localPlayerProfiles[i].player = -1;
            g_profileSlotEnabledFlags[i * sizeof(Profile)] = 0;
        }
        XPlus_FillMemory((char *)&g_localPlayerProfiles[i] + ((char *)&((Profile *)0)->levelFlags[1] - (char *)0), 0, 5);
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playModeMenuState, Cache_AllocateMemory(28));
#else
#line 124
    g_playModeMenuState = Cache_AllocateMemory(28);
#endif
    Tsmos_ActivateControllerState();
    groupA = 0;
    groupB = 0;
    groupC = 0;
    for (i = 0; i < 4; i++) {
        if (g_localPlayerProfiles[i].player >= 0) {
            groupA = groupA || Defs_TestBit(&g_profileUnlockGroupFlags[i * sizeof(Profile)], 0);
            groupB = groupB || Defs_TestBit(&g_profileUnlockGroupFlags[i * sizeof(Profile)], 1);
            groupC = groupC || Defs_TestBit(&g_profileUnlockGroupFlags[i * sizeof(Profile)], 2);
        }
    }
    if (g_gameSettings.flags & 0x20000000) {
        groupC = 1;
        groupB = 1;
    }
#if RAGE_NATIVE_SETTINGS
    if (n64c_enable_all_unlocks()) {
        groupA = 1;
        groupB = 1;
        groupC = 1;
    }
#endif
    layout = 0;
    if (groupC == 1) {
        layout = 3;
    } else if (groupB == 1) {
        layout = 2;
    }
    title = Node_FindWidgetByResourceId(menu, WID_42);
    switch (layout) {
    case 2:
        SmpButton_WrapButtonWidget(WID_48);
        widget = Node_FindWidgetByResourceId(menu, WID_4A);
        Widget_SetWidgetFlag100(widget, 1);
        Widget_SetWidgetFlag08(widget, 0);
        title->y = 51;
        title->height = 120;
        break;
    case 3:
        SmpButton_WrapButtonWidget(WID_4A);
        SmpButton_WrapButtonWidget(WID_48);
        title->y = 42;
        title->height = 136;
        break;
    default:
        widget = Node_FindWidgetByResourceId(menu, WID_48);
        Widget_SetWidgetFlag100(widget, 1);
        Widget_SetWidgetFlag08(widget, 0);
        widget = Node_FindWidgetByResourceId(menu, WID_4A);
        Widget_SetWidgetFlag100(widget, 1);
        Widget_SetWidgetFlag08(widget, 0);
        title->y = 60;
        title->height = 104;
        break;
    }
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_ConfigureMainRows(menu, WID_42, WID_44, WID_46, WID_45, WID_4C, WID_47);
#else
#line 173
    i = -1;
    Focus_AdvanceActiveSlot(&i);
    if (i < 0) {
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(menu, WID_4C), 1);
    }
    mode = Control_IsControllerConnected(0);
    if (mode != 1 || Control_IsControllerConnected(1) != mode) {
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(menu, WID_49), 1);
    }
#line 181
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->music, SmpFade_CreateFadeWidget(WID_42, 36));
#else
#line 182
    g_playModeMenuState->music = SmpFade_CreateFadeWidget(WID_42, 36);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpSlider_DisableTransition(GUEST_GET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->music, void *));
#else
#line 183
    SmpSlider_DisableTransition(g_playModeMenuState->music);
#endif
    SmpButton_WrapButtonWidget(WID_45);
    SmpButton_WrapButtonWidget(WID_46);
#if RAGE_NATIVE_SETTINGS
    SmpButton_WrapButtonWidget(WID_4C);
#else
#line 186
    SmpButton_WrapButtonWidget(WID_49);
    SmpButton_WrapButtonWidget(WID_4B);
    SmpButton_WrapButtonWidget(WID_4C);
#line 188
#endif
    SmpButton_WrapButtonWidget(WID_47);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->title, Node_FindWidgetByResourceId(menu, WID_43));
#else
#line 190
    g_playModeMenuState->title = Node_FindWidgetByResourceId(menu, WID_43);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->title, MenuWidget *)->alpha = 15;
#else
#line 191
    g_playModeMenuState->title->alpha = 15;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->prompt, SmpFlicker_CreateFlickerWidget(WID_44, 110));
#else
#line 192
    g_playModeMenuState->prompt = SmpFlicker_CreateFlickerWidget(WID_44, 110);
#endif
    if (Menu_GetBlockedScreenOwner() == 2) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->mode = 9;
#else
#line 194
        g_playModeMenuState->mode = 9;
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->mode = 1;
#else
#line 196
        g_playModeMenuState->mode = 1;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playModeMenuState, OptionsScreen *)->state = 3;
#else
#line 198
    g_playModeMenuState->state = 3;
#endif
    Frontend_RequestScreenMode(0);
    return 0;
}

#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/QUICKPLAY.H"
extern void Menu_SetQuickplayOptionsTransition(s32 active);
extern void Join_ApplyQuickplayBotCharacters(const int *characters, s32 count);

/* The entries of a match type's arena list the player can pick. Entry 0 is the list's own heading. */
static int quickplay_arena_count(int kind) {
    return ScenarioSetup_GetCategoryEntryCount(kind) - 1;
}

/* Quickplay builds the match a player would build in multiplayer, drawn at random (NativeQuickMatch_Roll): the type, a
 * discrete win condition of that type, the arena, 4 minus humans bots, every weapon switch on, and four deduplicated
 * characters drawn from all 17 playable models regardless of profile unlock state. The bots still draw their difficulty
 * tiers from Join_RandomizeJoinRequestEntries before Join_ApplyQuickplayBotCharacters assigns the remaining deduplicated
 * roster ids, and Join_SeatJoinRequests seats them from slot 7 down. No scenario setup opens: the match then starts
 * through screen 25, the options image transition every hand built match ends in (Menu_DispatchOptionsTransitionEvent),
 * which lays itself out on the basic animated menu panel for Quickmatch alone and runs Stage_StartConfiguredMatch itself. */
void Frontend_StartQuickplayPlayers(int humans) {
    NativeQuickMatchSetup setup;

    if (!NativeQuickMatch_Roll(&setup, quickplay_arena_count)) {
        return;
    }
    Frontend_StartQuickplaySetup(humans, &setup, -1);
}

/* The match of a setup, drawn or given: level is the level id to play, or -1 for the setup's arena entry of its type's
 * list. The scenario harness gives its own setup and level; a player's Quickplay passes the draw. */
void Frontend_StartQuickplaySetup(int humans, NativeQuickMatchSetup *setup_in, int level) {
    NativeQuickMatchSetup setup = *setup_in;
    s32 i;

    humans = Quickplay_HumansOrStop(humans);
    if (humans == 0) {
        return;
    }
    setup.bots = QUICKPLAY_PLAYERS - humans;
    g_gameSettings.controllerMode = 0;
    g_gameSettings.local = 1;
    for (i = 0; i < 8; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
        g_gameSettings.playerSettings[i].locked = 0;
    }
    for (i = 0; i < humans; i++) {
        Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[i];
        human->enabled = 1;
        human->slot = i;
        human->locked = 0;
        if (g_localPlayerProfiles[i].player < 0) {
            Player_InitializeProfileSlot(i);
        }
        human->character = (s8)setup.characters[i];
        human->variant = 0;
        {
            s32 w;
            struct Model *model;
            for (w = 0; w < WEAPON_COUNT; w++) {
                human->weapons[w] = 0;
                human->pad62[w] = 0;
            }
            model = Scene_FindActorDefinition(&g_world, 11, human->character);
            if (model != 0) {
                for (w = 0; w < 8; w++) {
                    const s32 weapon = Weapon_IndexOfModelId(model->slots[w]);
                    if (weapon >= 0) {
                        human->weapons[weapon] = 1;
                        human->pad62[weapon] = (char)w;
                    }
                }
            }
        }
    }
    Join_ResetJoinRequestEntries();
    if (setup.bots > 0) {
        Join_RandomizeJoinRequestEntries(setup.bots, setup.skill);
        Join_ApplyQuickplayBotCharacters(&setup.characters[humans], setup.bots);
        Join_SeatJoinRequests();
    }

    g_gameSettings.laps = setup.minutes;
    g_gameSettings.players = setup.frag_limit;
    g_gameSettings.trialScore = setup.tag_limit;
    g_gameSettings.trialOther = 0;
    g_gameSettings.firstMultiplayerWeaponEnabled = setup.weapons[0];
    for (i = 0; i < 9; i++) {
        g_gameSettings.menuToggles[i] = setup.weapons[i + 1];
    }
#ifdef RAGE_NATIVE_SETTINGS
    Frontend_ResetMainMenuWhoosh();
#endif
    ScenarioSetup_SetCupCategory(-1);
    Random_SetSelectedStage(setup.kind,
                            level >= 0 ? level : ScenarioSetup_ResolveArenaFromSelection(setup.kind, setup.arena));
    NativeQuickMatch_LogPlayer(g_gameSettings.playerSettings[0].character,
                               g_gameSettings.playerSettings[0].variant, &setup);
    Menu_SetQuickplayOptionsTransition(1);
    SmXlate_SwitchScreen(25);
}

void Frontend_StartQuickplay(void) {
    Frontend_StartQuickplayPlayers(1);
}

#include "PORT/NATIVE_HARNESS.H"
#include "FRONTEND/RANDOM_CHOOSERANDOMCHARACTER.H"
static const char harnessRule[] = "harness";

/* The harness's requests (PORT/NATIVE_HARNESS.H), each through the path the cartridge or a player takes: the cheat codes
 * through the entry screen's code check, the demo through the idle demo's own seating and start, and a Quickplay match
 * through the setup Quickplay builds. A character of -1 is the cartridge's own random pick. */
int Frontend_RunHarnessRequest(int owner) {
    NativeHarnessMatch match;
    NativeHarnessMatch seated;
    NativeQuickMatchSetup setup;
    s32 i;
    int flags;

    if (NativeHarness_TakeCheats()) {
        i = Encoded_ApplyEveryCheatCode(&flags);
        NativeHarness_NoteCheats(i, flags);
    }
    if (!NativeHarness_TakeMatch(owner, &match)) {
        return 0;
    }
    if (match.start == NATIVE_HARNESS_ATTRACT) {
        Random_SetupHarnessTeams(&match, &seated);
        NativeHarness_NoteMatch(&seated);
        Stage_StartConfiguredMatch();
        return 1;
    }
    seated = match;
    for (i = 0; i < NATIVE_HARNESS_SEATS; i++) {
        s32 tries, j, taken;
        for (tries = 0; seated.characters[i] < 0 && tries < 64; tries++) {
            /* Quickplay seats four different characters: draw again on one an earlier seat holds. */
            seated.characters[i] = Random_ChooseRandomCharacter();
            for (taken = 0, j = 0; j < i; j++) {
                taken |= seated.characters[j] == seated.characters[i];
            }
            if (taken) {
                seated.characters[i] = -1;
            }
        }
        if (seated.characters[i] < 0) {
            seated.characters[i] = Random_ChooseRandomCharacter();
        }
    }
    for (i = 0; i < (s32)sizeof setup; i++) {
        ((u8 *)&setup)[i] = 0;
    }
    setup.kind = seated.kind;
    setup.arena = 1;
    setup.minutes = seated.minutes;
    setup.frag_limit = seated.frag_limit;
    setup.tag_limit = seated.tag_limit;
    setup.bots = NATIVE_HARNESS_SEATS - seated.humans;
    setup.skill = seated.skill;
    for (i = 0; i < NATIVE_HARNESS_SEATS; i++) {
        setup.characters[i] = seated.characters[i];
    }
    for (i = 0; i < NATIVE_QUICK_WEAPON_BYTES; i++) {
        setup.weapons[i] = 1;
    }
    for (i = 0; i < NATIVE_QUICK_RULE_CAPACITY - 1 && harnessRule[i]; i++) {
        setup.rule[i] = harnessRule[i];
    }
    NativeHarness_NoteMatch(&seated);
    Frontend_StartQuickplaySetup(seated.humans, &setup, seated.level);
    return 1;
}

void Frontend_PrepareOnePlayerTrials(void) {
    Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[0];
    player->enabled = 1;
    player->slot = 0;
    if (g_localPlayerProfiles[0].player < 0) {
        Player_InitializeProfileSlot(0);
    }
    PAKInterface_SetScreenPhase(7);
    g_gameSettings.controllerMode = 1;
}

/* PLAYER STATS is always on the main menu. The statistics screen reads the first active profile slot, so a menu with
 * no profile yet gets a fresh slot 0 first. The next main menu build clears it again, as it does any slot of this kind. */
void Frontend_EnsureStatsProfile(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (g_localPlayerProfiles[i].player >= 0) {
            return;
        }
    }
    Player_InitializeProfileSlot(0);
}

void Frontend_PrepareTwoPlayerTrials(void) {
    s32 i;
    g_gameSettings.controllerMode = 2;
    for (i = 0; i < 2; i++) {
        Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[i];
        player->enabled = 1;
        player->slot = i;
        if (g_localPlayerProfiles[i].player < 0) Player_InitializeProfileSlot(i);
    }
}
#endif
#if !RAGE_NATIVE_SETTINGS
#line 249
#endif

s32 Frontend_ApplyModeChoice(void) {
    Shared_PlayerSettingsRecord *status;
#if !RAGE_NATIVE_SETTINGS
#line 253
    Shared_Game *settings;
#line 253
#endif

    s32 i;

    MarkMenuEventHandled();
#ifdef RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    if (Frontend_MainMenuWhooshActive() ||
        SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->music, void *)) == 2 ||
        SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->music, void *)) == 4) {
#else
#line 259
    if (Frontend_MainMenuWhooshActive() ||
        SmpSlider_GetTransitionMode(g_playModeMenuState->music) == 2 ||
        SmpSlider_GetTransitionMode(g_playModeMenuState->music) == 4) {
#endif
        return 0;
    }
    if (Menu_GetFocusedElementId() == WID_4C) {
        Frontend_EnsureStatsProfile();
    }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 257
#endif
    switch (Menu_GetFocusedElementId()) {
#ifdef RAGE_NATIVE_SETTINGS
    case WID_45:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = OPT_PAGE_MULTIPLAYER;
#else
#line 261
        g_playModeMenuState->nextScreen = OPT_PAGE_MULTIPLAYER;
#endif
        break;
    case WID_46:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = OPT_PAGE_TRIALS;
#else
#line 264
        g_playModeMenuState->nextScreen = OPT_PAGE_TRIALS;
#endif
        break;
    case MAIN_EXIT_ROW:
        Frontend_RequestMainMenuQuit();
        return 0;
#else
    #if defined(VERSION_EU_X)
    case 71:
#else
#if !RAGE_NATIVE_SETTINGS
#line 213
#endif
    case 69:
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 26;
#else
#line 216
        g_playModeMenuState->nextScreen = 26;
#endif
        g_gameSettings.controllerMode = 0;
        break;
#line 219
    #if defined(VERSION_EU_X)
    case 76:
#else
    case 73:
#endif
        settings = &g_gameSettings;
        status = settings->playerSettings;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 7;
#else
#line 226
        g_playModeMenuState->nextScreen = 7;
#endif
        settings->controllerMode = 2;
        for (i = 0; i < 2; i++) {
            status[i].enabled = 1;
            status[i].slot = i;
            if (g_localPlayerProfiles[i].player < 0) {
                Player_InitializeProfileSlot(i);
            }
        }
        break;
    #if defined(VERSION_EU_X)
    case 72:
#else
    case 70:
#endif
        status = g_gameSettings.playerSettings;
        status->enabled = 1;
        status[0].slot = 0;
        Player_InitializeProfile((char *)g_localPlayerProfiles);
        PAKInterface_SetScreenPhase(7);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 19;
#else
#line 246
        g_playModeMenuState->nextScreen = 19;
#endif
        g_gameSettings.controllerMode = 1;
        break;
#line 248
#endif
    #if defined(VERSION_EU_X)
    case 73:
#else
    case 75:
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 27;
#else
#line 254
        g_playModeMenuState->nextScreen = 27;
#endif
        break;
    #if defined(VERSION_EU_X)
    case 75:
#else
    case 71:
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 4;
#else
#line 261
        g_playModeMenuState->nextScreen = 4;
#endif
        break;
    #if defined(VERSION_EU_X)
    case 74:
#else
    case 76:
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 16;
#else
#line 268
        g_playModeMenuState->nextScreen = 16;
#endif
        break;
    #if defined(VERSION_EU_X)
    case 77:
#else
    case 72:
#endif
        status = g_gameSettings.playerSettings;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 7;
#else
#line 276
        g_playModeMenuState->nextScreen = 7;
#endif
        status->enabled = 1;
        status[0].slot = 0;
        if (g_localPlayerProfiles[0].player < 0) {
            Player_InitializeProfileSlot(0);
            for (i = 0; i < 20; i++) {
                Player_SetAchievementFlag7((char *)g_localPlayerProfiles, i);
            }
        }
        g_gameSettings.controllerMode = 3;
        break;
    #if defined(VERSION_EU_X)
    case 78:
#else
    case 74:
#endif
        status = g_gameSettings.playerSettings;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playModeMenuState, OptionsScreen *)->nextScreen = 10;
#else
#line 293
        g_playModeMenuState->nextScreen = 10;
#endif
        status->enabled = 1;
        status[0].slot = 0;
        if (g_localPlayerProfiles[0].player < 0) {
            Player_InitializeProfileSlot(0);
        }
        g_gameSettings.controllerMode = 4;
        g_currentStagePreset = 0;
        break;
    default:
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(GUEST_GET(g_playModeMenuState, OptionsScreen *)->music, void *), 2);
#else
#line 305
    SmpSlider_SetTransitionMode(g_playModeMenuState->music, 2);
#endif
    return 0;
}

s32 Frontend_DestroyPlayModeMenu(void) {
#ifdef RAGE_NATIVE_SETTINGS
    Frontend_ResetMainMenuWhoosh();
#endif
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_playModeMenuState, OptionsScreen *));
#else
#line 310
    Cache_FreeMemory(g_playModeMenuState);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playModeMenuState, 0);
#else
#line 311
    g_playModeMenuState = 0;
#endif
    return 0;
}

#if RAGE_NATIVE_SETTINGS
void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_MENU_CHOICE_FRONTEND_INITPLAYMODEMENU_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_MENU_CHOICE_FRONTEND_INITPLAYMODEMENU_C.H"
#endif
#endif
/* end of guest layout checks */

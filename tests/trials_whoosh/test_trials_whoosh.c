/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Trials transitions whoosh exactly where the us-rev1 cartridge whooshes. On the cartridge the menu image whoosh
 * (Frontend_StartMenuImageTransition, image 103, sound 3715) is started by the screens themselves, never by the screen
 * switch. Inside Trials that is screen 25 starting the match, the two results screens opening, their HIDE choices and the
 * Controller Pak save after a match. Every move between the Trials menus (main menu, Trials submenu, Controller Pak
 * profile, ladder list, character select, equipment, catalogue, trial options) is a plain switch with no whoosh.
 *
 * The game's own objects run: the real main menu choice (Frontend_ApplyModeChoice), the real screen switch
 * (SmXlate_SwitchScreen), the real screen 25 transition and the real menu image. Only what surrounds them is faked: the
 * screen archive, the sound, the slider, the controller gate and the match start. A switch that whooshes keeps the old
 * screen current and plays sound 3715, so each case reads the screen stack and the sound log after the call. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/MENUIMAGE.H"
#include "PORT/NATIVE_OPTIONS.H"

/* The us-rev1 screen ids (Level_GetScreenEventTable) and the native pages the port puts in front of them. */
enum {
    GAME = 2, MAIN = 3, GAME_OPTIONS = 4, CHARACTER_SELECT = 7, EQUIPMENT = 8, LADDER = 9, CATALOGUE = 10,
    MATCH_MENU = 14, TRIAL_OPTIONS = 15, PLAYER_STATS = 16, RESULTS_2P = 17, RESULTS_1P = 18, PAK_PROFILE = 19,
    SCENARIO_SETUP = 20, MATCH_START = 25, PLAYER_COUNT = 26, PAK_DIALOG = 29
};
/* The us-rev1 main menu rows (WID_45, WID_46 and WID_4C in FRONTEND_INITPLAYMODEMENU.c). */
enum { ROW_ARCADE = 69, ROW_ENTER_TRIALS = 70, ROW_PLAYER_STATS = 76 };
enum { WHOOSH_SOUND = 3715, WHOOSH_IMAGE = 103, SLIDE_OUT = 2, STACK_DEPTH = 8 };

extern s32 Frontend_ApplyModeChoice(void);
extern s32 Menu_CreateOptionsImageTransition(void);
extern s32 Menu_DestroyOptionsImageTransition(void);
extern s32 Menu_RequestOptionsImageTransition(void);
extern s32 Menu_StartOptionsImageTransition(void);
extern s32 Menu_DrawOptionsImageTransition(s32 unused0, s32 unused1, s32 event);
extern void Menu_SetQuickmatchOptionsTransition(s32 active);
extern void SmXlate_SwitchScreen(s32 index);

static int failures;
static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++failures;
}

/* Guest words for the few host blocks the game objects hold through 32 bit pointers. */
static const void *guest_table[32];
static unsigned guest_table_count;
void *n64c_guest_pointer(u32 word)
{
    if (word < 0x80010000u || (word & 3u)) return NULL;
    unsigned idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
/* No callback is registered here: a null word resolves to no callback. */
void (*n64c_callback_resolve(unsigned int token))(void)
{
    assert(token == 0);
    return NULL;
}
unsigned int n64c_callback_register(void (*function)(void))
{
    assert(function == NULL);
    return 0;
}

/* The game data the objects read. */
Shared_Game g_gameSettings;
#undef g_localPlayerProfiles
_Alignas(Profile) unsigned char g_localPlayerProfiles[4 * sizeof(Profile)];
s32 g_currentStagePreset;
N64cGuestPtr g_playModeMenuState;
N64cGuestPtr g_optionsImageTransition;
N64cGuestPtr g_screenDefaultFocus;
u32 g_screenManagerWord; /* the header names its symbol g_screenManager */

/* The screen manager the real switch walks: one screen per test, the one the player is on. */
static ScreenManager manager;
static ScreenEntry stack[STACK_DEPTH];
static unsigned char screen_data[256]; /* the archive's screen record: no flags, no default focus */
static unsigned char play_mode_menu[512]; /* the main menu record Frontend_ApplyModeChoice writes */

static int sounds, last_sound, slides, controller_off, matches_started, mode_after_match;
static int focused_row;

s32 SoundElement_PlayFlatSound(s32 id)
{
    ++sounds;
    last_sound = id;
    return 0;
}
s32 GetMenuScreenOwner(void) { return manager.current >= 0 ? stack[manager.current].owner : -1; }
void Menu_PopScreen(void) { --manager.current; }
void *Node_GetScreenData(s32 index) { (void)index; return screen_data; }
void Node_AcquireArchiveEntry(s32 index) { (void)index; }
void Node_ReleaseReferencedBuffer(s32 index) { (void)index; }
s32 Node_IsValidScreenIndex(s32 index) { return index > 0; }
void StreamBufferFree(void *buffer) { (void)buffer; }
void Stream_DrainResourceWork(void) {}
f64 N64Eng_GetTimeSeconds(void) { return 0.0; }
s32 SmSmngr_DispatchPrimaryScreenEvent(s32 event, s32 a, s32 b, s32 c) { (void)event; (void)a; (void)b; (void)c; return 0; }
void SmSmngr_InitializeCurrentScreen(void) {}
s32 DispatchCurrentScreenEvent(s32 recurse, s32 event, s32 value, s32 argument, s32 context)
{
    (void)recurse; (void)event; (void)value; (void)argument; (void)context;
    return 0;
}
s32 DispatchElementEvent(s32 id, s32 event, s32 a, s32 b, s32 c) { (void)id; (void)event; (void)a; (void)b; (void)c; return 0; }
/* The gateway opens the port's OPTIONS page in place of the game's page 4 and keeps every other id. The game objects
 * call it by its build name (NATIVE_OPTIONS.H maps NativeOptions_Gateway to it). */
int NativeControlOptions_Gateway(int id) { return id == GAME_OPTIONS ? OPT_PAGE_ROOT : id; }

/* The main menu's collaborators. */
void MarkMenuEventHandled(void) {}
s16 Menu_GetFocusedElementId(void) { return (s16)focused_row; }
s32 SmpSlider_GetTransitionMode(void *slider) { (void)slider; return 0; }
void SmpSlider_SetTransitionMode(void *slider, s32 mode) { (void)slider; if (mode == SLIDE_OUT) ++slides; }
static int quit_whoosh_requests;
int Frontend_MainMenuWhooshActive(void) { return 0; }
int Frontend_RequestMainMenuQuit(void) { ++quit_whoosh_requests; return 1; }
void Frontend_ResetMainMenuWhoosh(void) {}
void NativeOptions_QuitGame(void) {}
void NativeOptions_ConfigureAcquiredScreen(int screen, void *data) { (void)screen; (void)data; }
static int notice_layouts;
void NativeOptions_LayoutRumbleNotice(void *screen) { (void)screen; ++notice_layouts; }
void NativeOptions_StepRumbleNotice(void) {}
void NativeOptions_ReleaseRumbleNotice(void) {}
void Player_InitializeProfileSlot(s32 slot) { (void)slot; }
void Player_InitializeProfile(char *profile) { (void)profile; }
void Player_SetAchievementFlag7(char *profile, s32 flag) { (void)profile; (void)flag; }
void PAKInterface_SetScreenPhase(s32 phase) { (void)phase; }

/* Screen 25's collaborators. */
void Tsmos_ActivateControllerState(void) { controller_off = 0; }
void Tsmos_DeactivateControllerState(void) { controller_off = 1; }
void *Cache_AllocateMemory(s32 size)
{
    static s32 block[16];
    assert(size <= (s32)sizeof block);
    memset(block, 0, sizeof block);
    return block;
}
void Cache_FreeMemory(void *block) { (void)block; }
void Frontend_DrawMenuImage(void *record)
{
    assert(((MenuImageState *)record)->resource == WHOOSH_IMAGE);
}
void Cinema_ReleaseSequenceContext(void) {}
void ScenarioSetup_ResetSelectionIndicators(void) {}
void Menu_ReleaseOptionsScene(void) {}
void NativeQuickMatch_ClearIntroOverlay(void) {}
void NativeQuickMatch_SetCharacterData(int (*melee_only)(int character)) { (void)melee_only; }
void NativeQuickMatch_NoteHumans(int humans) { (void)humans; }
int NativeQuickMatch_Shuffle(NativeQuickMatchSetup *setup, int (*arena_count)(int kind), int *humans)
{
    (void)setup; (void)arena_count; (void)humans;
    return 0;
}
void Stage_StartConfiguredMatch(void) { ++matches_started; }
void Control_SetControllerMode(s32 mode) { mode_after_match = mode; }

/* The player stands on `from`, with `mode` the controllerMode the menus left behind. */
static void stand_on(int from, int mode)
{
    memset(&manager, 0, sizeof manager);
    memset(stack, 0, sizeof stack);
    manager.current = 0;
    manager.lowIndex = 0;
    manager.screens.gword = n64c_guest_word(stack);
    stack[0].owner = from;
    g_screenManagerWord = n64c_guest_word(&manager);
    g_gameSettings.controllerMode = (s8)mode;
    sounds = last_sound = 0;
}

/* The game's switch, made from the screen the player stands on. True when the target was built at once with no whoosh:
 * it is the current screen and no sound played. */
static int switches_without_whoosh(int from, int to, int mode)
{
    stand_on(from, mode);
    SmXlate_SwitchScreen(to);
    return GetMenuScreenOwner() == to && sounds == 0;
}

/* The main menu choice, made the way the player makes it: the row is focused and the choice is applied. The menu then
 * slides out and Frontend_UpdatePlayModeMenu switches to the page the choice picked. */
static void choose_main_menu_row(int row)
{
    stand_on(MAIN, 0);
    focused_row = row;
    slides = 0;
    memset(play_mode_menu, 0, sizeof play_mode_menu);
    g_playModeMenuState.gword = n64c_guest_word(play_mode_menu);
    Frontend_ApplyModeChoice();
    assert(slides == 1);
}

static const struct Move {
    int from, to, mode;
    const char *what;
} trials_moves[] = {
    {MAIN, OPT_PAGE_TRIALS, 0, "main menu to the Trials submenu"},
    {OPT_PAGE_TRIALS, PAK_PROFILE, 1, "Trials submenu to the 1 Player Controller Pak profile"},
    {OPT_PAGE_TRIALS, CHARACTER_SELECT, 2, "Trials submenu to 2 Player character select"},
    {OPT_PAGE_TRIALS, OPT_PAGE_TRIAL_INPUT, 0, "Trials submenu to the 2 Player controller prompt"},
    {OPT_PAGE_TRIAL_INPUT, OPT_PAGE_TRIALS, 0, "controller prompt back to the Trials submenu"},
    {OPT_PAGE_TRIALS, MAIN, 0, "Trials submenu back to the main menu"},
    {PAK_PROFILE, LADDER, 1, "Controller Pak profile to the ladder list"},
    {PAK_PROFILE, MAIN, 1, "Controller Pak profile back to the main menu"},
    {PAK_PROFILE, PAK_DIALOG, 1, "Controller Pak profile to the pak dialog"},
    {PAK_DIALOG, PAK_PROFILE, 1, "pak dialog back to the Controller Pak profile"},
    {LADDER, CHARACTER_SELECT, 1, "ladder list to character select"},
    {LADDER, CATALOGUE, 1, "ladder list to the trial catalogue"},
    {LADDER, MAIN, 1, "ladder list back to the main menu"},
    {CHARACTER_SELECT, CATALOGUE, 1, "1 Player character select to the trial catalogue"},
    {CHARACTER_SELECT, EQUIPMENT, 2, "2 Player character select to equipment"},
    {CHARACTER_SELECT, MAIN, 2, "character select back to the main menu"},
    {EQUIPMENT, TRIAL_OPTIONS, 2, "equipment to the trial options"},
    {EQUIPMENT, CHARACTER_SELECT, 2, "equipment back to character select"},
    {CATALOGUE, CHARACTER_SELECT, 1, "trial catalogue back to character select"},
    {CATALOGUE, MATCH_MENU, 1, "trial catalogue to the match menu"},
    {MATCH_MENU, CATALOGUE, 1, "match menu back to the trial catalogue"},
    {TRIAL_OPTIONS, CHARACTER_SELECT, 2, "trial options back to character select"},
    {RESULTS_2P, PAK_PROFILE, 2, "2 Player results SAVE to the Controller Pak"},
    {RESULTS_2P, TRIAL_OPTIONS, 2, "2 Player results CONTINUE to the trial options"},
    {RESULTS_1P, PAK_PROFILE, 1, "1 Player results BACK to the Controller Pak"},
    {CATALOGUE, MATCH_START, 1, "trial catalogue into screen 25 (screen 25 whooshes itself)"},
};

/* Quickmatch and the menus after it are not Trials and never whooshed on the cartridge either. */
static const struct Move other_moves[] = {
    {MAIN, OPT_PAGE_MULTIPLAYER, 0, "main menu to the multiplayer page"},
    {OPT_PAGE_MULTIPLAYER, OPT_PAGE_QUICKMATCH_PLAYERS, 0, "multiplayer page to the Quickmatch player count"},
    {OPT_PAGE_QUICKMATCH_PLAYERS, SCENARIO_SETUP, 0, "Quickmatch player count to scenario setup"},
    {SCENARIO_SETUP, MATCH_START, 0, "scenario setup into screen 25"},
    {GAME, MAIN, 0, "Quickmatch match back to the main menu"},
    {MAIN, OPT_PAGE_MULTIPLAYER, 1, "main menu to the multiplayer page after Trials left controllerMode 1"},
    {OPT_PAGE_MULTIPLAYER, MAIN, 2, "multiplayer page back to the main menu with controllerMode 2"},
    {MAIN, GAME_OPTIONS, 1, "main menu to OPTIONS after a Quickmatch"},
    {OPT_PAGE_ROOT, MAIN, 1, "OPTIONS back to the main menu after a Quickmatch"},
    {MAIN, PLAYER_STATS, 0, "main menu to player stats"},
    {MAIN, PLAYER_COUNT, 0, "main menu to the multiplayer player count"},
};

static void walk(const struct Move *moves, size_t count, const char *flow)
{
    char what[160];
    for (size_t i = 0; i < count; ++i) {
        int to = NativeControlOptions_Gateway(moves[i].to);
        stand_on(moves[i].from, moves[i].mode);
        SmXlate_SwitchScreen(moves[i].to);
        snprintf(what, sizeof what, "%s: %s switches at once with no whoosh", flow, moves[i].what);
        check(GetMenuScreenOwner() == to && sounds == 0, what);
    }
}

/* Entering Trials from the main menu, then walking every Trials move: none whooshes. */
static void trials_menus_never_whoosh(void)
{
    choose_main_menu_row(ROW_ENTER_TRIALS);
    check(switches_without_whoosh(MAIN, OPT_PAGE_TRIALS, 0), "ENTER TRIALS opens the Trials submenu with no whoosh");
    walk(trials_moves, sizeof trials_moves / sizeof trials_moves[0], "Trials");
}

/* A Quickmatch, the match exit and every menu after it: none whooshes, Trials visited before or not. */
static void quickmatch_menus_never_whoosh(void)
{
    walk(other_moves, sizeof other_moves / sizeof other_moves[0], "Quickmatch");
    choose_main_menu_row(ROW_ENTER_TRIALS);
    walk(other_moves, sizeof other_moves / sizeof other_moves[0], "after Trials");
    choose_main_menu_row(ROW_ARCADE);
    walk(other_moves, sizeof other_moves / sizeof other_moves[0], "after ARCADE MODE");
    choose_main_menu_row(ROW_PLAYER_STATS);
    walk(trials_moves, sizeof trials_moves / sizeof trials_moves[0], "after PLAYER STATS");
}

/* Screen 25 in a trial: the switch into it builds it at once, then the screen itself starts the one whoosh, keeps the
 * controller off while the image covers the screen and starts the match when the image is done. */
static void trial_match_start_whooshes_once(int mode, const char *what)
{
    char line[160];
    int frames = 0;

    Menu_SetQuickmatchOptionsTransition(0);
    notice_layouts = 0;
    check(switches_without_whoosh(CATALOGUE, MATCH_START, mode), "the switch into screen 25 adds no whoosh");
    Menu_CreateOptionsImageTransition();
    snprintf(line, sizeof line, "%s: screen 25 raises the one host notice, as Quickmatch does", what);
    check(notice_layouts == 1, line);
    Menu_RequestOptionsImageTransition();
    matches_started = 0;
    mode_after_match = -1;
    Menu_StartOptionsImageTransition();
    snprintf(line, sizeof line, "%s: screen 25 starts the menu image whoosh with sound 3715 without basic panel fade", what);
    check(sounds == 1 && last_sound == WHOOSH_SOUND && controller_off, line);
    while (matches_started == 0 && frames < 64) {
        Menu_DrawOptionsImageTransition(0, 0, 1);
        ++frames;
    }
    Menu_DestroyOptionsImageTransition();
    snprintf(line, sizeof line, "%s: the match starts once the 13 frame image is done, after one whoosh only", what);
    check(matches_started == 1 && frames == 13 && sounds == 1 && mode_after_match == 1 && notice_layouts == 1, line);
}

int main(void)
{
    trials_menus_never_whoosh();
    quickmatch_menus_never_whoosh();
    trial_match_start_whooshes_once(1, "1 Player Trials");
    trial_match_start_whooshes_once(2, "2 Player Trials");
    /* Quit Game on Main Menu requests the menu image whoosh without sliding the panel closed first. */
    stand_on(MAIN, 0);
    focused_row = MAIN_EXIT_ROW;
    slides = 0;
    quit_whoosh_requests = 0;
    memset(play_mode_menu, 0, sizeof play_mode_menu);
    g_playModeMenuState.gword = n64c_guest_word(play_mode_menu);
    Frontend_ApplyModeChoice();
    check(quit_whoosh_requests == 1 && slides == 0,
          "Quit Game on Main Menu triggers the menu whoosh without closing the panel");
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_character_ready.c
 * @brief Create Match starts through the ready rows: left and right turn the character, accept turns the costume, the last
 * ready row opens the weapon loadout, and the last loadout opens the arena page that leads to the match. The match starts on
 * the arena the page shows, and the Trials pages open the character page with rows that work.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/CONTROL.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ACHIEVE/ACHIEVE.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

enum { STACK_DEPTH = 8, WEAPON_BASE = 1219, CHARACTERS = 20, PROFILE_COSTUMES = 0x57, HEAP_POISON = 0xA5 };
/** Roster rows of the characters the tests name, and their keys. */
enum { KEY_FIRST = 146, KEY_SECOND = 134, KEY_SIXTH = 140, KEY_EIGHTH = 141, KEY_FIXED = 128 };

void *g_characterSelectionMenu;
EquipmentScreen *g_equipmentAndResultsScreen;
s32 g_menuModelFillEnabled;
f32 g_menuModelFillColor[5];
LevelGoal g_currentResultMode;
struct Cup g_scenarioCupProgress;
TrialCatalogue g_trialCatalogue;

/** Every level of the game is an arena of one match kind: 0 capture the flag, 1 frag tag, 2 individual, 3 team. */
enum { ARENAS = 36, CATEGORIES = 4, LEVEL_HOPELESS = 27, ENTRY_HOPELESS = 8 };
static_assert(sizeof g_scenarioCupProgress.played * 8 >= 40, "the cup has a stage bit for every arena it clears");

static UI_SelectState s_select;
static MatchState s_match;
static int s_stack[STACK_DEPTH];
static int s_depth;
static int s_blocks;
static int s_starts;
static int s_started_level;
static int s_started_kind;
static int s_random;
static int s_poses;
static int s_posed;
static uint32_t s_cue;
static bool s_unlocked[CHARACTERS];
static bool s_world_empty;

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

/* ---- the screen stack ------------------------------------------------------------------------------------------- */

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU && s_depth > 0 ? s_stack[s_depth - 1] : -1;
}

int UI_ScreenOpen(int owner) {
    Test_Check(s_depth < STACK_DEPTH, "the screen stack does not grow without end");
    s_stack[s_depth++] = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == owner, "a page closes only itself");
    s_depth--;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    return UI_ScreenTop(UI_LAYER_MENU) == owner ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

void G_FrontendSetModeOne(int flag) {
    (void)flag;
}

UI_SelectState *UI_SelectStateGet(void) {
    return &s_select;
}

MatchState *Match_StateGet(void) {
    return &s_match;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source;
    (void)voice;
    s_cue = cue;
    return MOTECH_OK;
}

/* ---- the heap, the world and the profiles ----------------------------------------------------------------------- */

void *Cache_AllocateMemory(s32 size) {
    void *block = malloc((size_t)size);
    Test_Check(block != nullptr, "the test has memory");
    memset(block, HEAP_POISON, (size_t)size);
    s_blocks++;
    return block;
}

void Cache_FreeMemory(void *allocation) {
    Test_Check(allocation != nullptr, "only a live block is released");
    s_blocks--;
    free(allocation);
}

void *Scene_FindActorDefinition(void *world, s32 kind, s32 character);
void *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    static struct Model model;
    (void)world;
    (void)character;
    /* The war hammer, two items of the first column, one of the last column and two weapons. */
    static const s32 slots[8] = {WEAPON_BASE,      WEAPON_BASE + 5, WEAPON_BASE + 3,  0,
                                 WEAPON_BASE + 10, WEAPON_BASE + 1, WEAPON_BASE + 13, 0};
    Test_Check(kind == 11, "the world is asked for a playable character");
    memcpy(model.slots, slots, sizeof slots);
    return s_world_empty ? nullptr : &model;
}

void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 extra, CVector3 position,
                               CVector3 facing, f32 scale, s32 pitchDegrees) {
    (void)id;
    (void)previewModelId;
    (void)extra;
    (void)position;
    (void)facing;
    (void)scale;
    (void)pitchDegrees;
    self->actorKind = modelKind;
    return self;
}

void Preview_SetPreviewTransformUpdate(ModelPreview *preview, s32 value) {
    (void)preview;
    s_poses++;
    s_posed = value;
}

s32 Defs_TestBit(void *bits, s32 index);
s32 Defs_TestBit(void *bits, s32 index) {
    return ((const u8 *)bits)[index / 8] >> (index % 8) & 1;
}

void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
void Defs_SetBitValue(u8 *bits, s32 index, s32 value) {
    const u8 mask = (u8)(1 << (index % 8));
    bits[index / 8] = (u8)(value ? bits[index / 8] | mask : bits[index / 8] & ~mask);
}

s32 Player_TestAchievementFlag7(void *profile, s32 character);
s32 Player_TestAchievementFlag7(void *profile, s32 character) {
    (void)profile;
    return s_unlocked[character];
}

s32 Player_HasProfileUnlockFlag(u8 *profile, s32 index);
s32 Player_HasProfileUnlockFlag(u8 *profile, s32 index) {
    (void)profile;
    (void)index;
    return 0;
}

void Player_InitializeProfileSlot(s32 slot) {
    g_localPlayerProfiles[slot].player = (s8)slot;
}

s32 Model_SetPreviewModel(void *record, s32 count);
s32 Model_SetPreviewModel(void *record, s32 count) {
    (void)record;
    return count;
}

/* ---- the setup pages past the loadout --------------------------------------------------------------------------- */

void Frontend_PrepareCustomGame(void);
void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}

void Setup_Release(void);

/** The name of a level as the pack holds it, in small letters here so the page has to raise them. */
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity);
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    (void)snprintf(name, (size_t)capacity, "level %d", (int)level);
}

/** Every trial leads to the next one. */
Preset *Achieve_CopyPreset(s32 trial, s32 row, s32 column) {
    static Preset preset;
    (void)row;
    (void)column;
    preset = (Preset){.header = {(u8)(trial + 2)}};
    return &preset;
}

s32 Graphu64_NextRandom(void);
s32 Graphu64_NextRandom(void) {
    return s_random++;
}

void Pak_BeginTrials(void) {
}

uint8_t IN_PadPresence(void);
uint8_t IN_PadPresence(void) {
    return 3;
}

void Stage_StartConfiguredMatch(void);
void Stage_StartConfiguredMatch(void) {
    s_starts++;
    s_started_level = g_selectedLevelId;
    s_started_kind = g_currentResultMode.kind;
}

void Frontend_StartQuickmatchPlayers(int humans);
void Frontend_StartQuickmatchPlayers(int humans) {
    (void)humans;
    Test_Check(false, "Create Match never starts a quickmatch");
}

int Menu_ResolveMatchExitScreen(int screen);
int Menu_ResolveMatchExitScreen(int screen) {
    return screen;
}

int Match_ResultsOverlayActive(void) {
    return 0;
}

void Match_ResultsOverlayEnd(void) {
}

/* ---- the join page, which these tests never open ------------------------------------------------------------------ */

#define UNREACHED(signature)                                 \
    s32 signature;                                           \
    s32 signature {                                          \
        Test_Check(false, "the join page is never touched"); \
        return 0;                                            \
    }
UNREACHED(Join_CycleJoinRequestRank([[maybe_unused]] s32 a, [[maybe_unused]] s32 b, [[maybe_unused]] u32 c, [[maybe_unused]] s32 d))
UNREACHED(Frontend_SelectNextJoinModel([[maybe_unused]] void *a, [[maybe_unused]] void *b, [[maybe_unused]] void *c, [[maybe_unused]] s32 d))
UNREACHED(Frontend_SelectPreviousJoinModel([[maybe_unused]] void *a, [[maybe_unused]] void *b, [[maybe_unused]] void *c, [[maybe_unused]] s32 d))
UNREACHED(Join_CountOpenPlayerSlots(void))
UNREACHED(Join_GetJoinRequestRank(void))
UNREACHED(Join_RequestJoinOptionsExit(void))
UNREACHED(Join_RequestJoinOptionsExitAlternate(void))
void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
void Join_RandomizeJoinRequestEntries(s32 count, s32 level) {
    (void)count;
    (void)level;
    Test_Check(false, "the join page is never touched");
}

/* ---- the tests -------------------------------------------------------------------------------------------------- */

/** Sends one action to the page on top through the handler that owns it. */
static int act(MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    switch (top) {
    case UI_SELECT_OWNER_CHARACTER:
    case UI_SELECT_OWNER_EQUIPMENT:
        return G_MenuSelectAction(top, &action);
    case TRIALS_OWNER_CATALOG:
    case TRIALS_OWNER_OPTIONS:
    case TRIALS_OWNER_SUBMENU:
        return G_MenuTrialsAction(top, &action);
    default:
        return G_MenuMatchAction(top, &action);
    }
}

/** The character page's entry of a player. */
static const SelectionScreenPlayer *entry_of(int player) {
    Test_Check(g_characterSelectionMenu != nullptr, "the character page has its state");
    return &((const SelectionScreenState *)g_characterSelectionMenu)->players[player];
}

/** Empties the screen stack and the match, and gives every player a fresh profile with three characters. */
static void fresh_game(void) {
    s_depth = 0;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    for (int i = 0; i < 4; i++) {
        g_localPlayerProfiles[i].player = -1;
    }
    memset(s_unlocked, 0, sizeof s_unlocked);
    s_unlocked[0] = s_unlocked[5] = s_unlocked[7] = true;
}

/** Opens the character page from the player count page of Create Match with a fresh profile. */
static void open_characters(int players) {
    fresh_game();
    g_gameSettings.controllerMode = 1; /* a trial was played before */
    g_gameSettings.playerSettings[5].enabled = 1; /* a bot of the match before */
    (void)UI_ScreenOpen(MATCH_SCREEN_PLAYERS);
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_PLAYERS_1 + players - 1, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "Create Match opens the character page");
}

/** Left and right walk the unlocked characters both ways and reset the costume, and accept turns the costume alone. */
static void check_character_turns(void) {
    static const s32 forward[] = {KEY_SECOND, KEY_SIXTH, KEY_EIGHTH, KEY_FIRST};
    open_characters(1);
    for (size_t i = 0; i < sizeof forward / sizeof forward[0]; i++) {
        Test_Check(act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1) == MOTECH_OK && entry_of(0)->kind == forward[i],
                   "right moves to the next unlocked character");
        Test_Check(entry_of(0)->model.actorKind == Key_GetCharacterPreviewModel(forward[i]) + 911,
                   "the portrait follows the character");
        Test_Check(s_cue == 3711, "a character change has its own cue");
    }
    Test_Check(strcmp(s_select.character_name[0], "TUROK") == 0, "the row names the character");
    Test_Check(act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, -1) == MOTECH_OK && entry_of(0)->kind == KEY_EIGHTH,
               "left moves the other way");
    (void)act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1);

    ProfileStorage()[PROFILE_COSTUMES] = 2; /* the first player earned two costumes for the first character */
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CHOICE, 0) == MOTECH_OK && entry_of(0)->choice == 1 &&
                   entry_of(0)->kind == KEY_FIRST,
               "accept turns the costume and keeps the character");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CHOICE, 0);
    Test_Check(entry_of(0)->choice == 0, "the costumes wrap");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CHOICE, 0);
    (void)act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1);
    Test_Check(entry_of(0)->choice == 0, "another character starts in the first costume");

    const s32 empty = entry_of(1)->kind;
    Test_Check(act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE + 1, 1) == MOTECH_OK && entry_of(1)->kind == empty,
               "an empty seat does not turn");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_PLAYERS && s_blocks == 0,
               "back leaves the character page and releases it");
}

/** The ready rows confirm each player, and back takes a confirm back. */
static void check_ready_confirms(void) {
    open_characters(2);
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY + 2, 0) == MOTECH_OK && entry_of(2)->selectionState == 0,
               "an empty seat does not confirm");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0) == MOTECH_OK && entry_of(0)->selectionState == 3 &&
                   entry_of(1)->selectionState == 1 && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "one ready row confirms one player and waits for the other");
    Test_Check(s_select.ready[0] == 1.0f && strcmp(s_select.character_phase[0], "Ready") == 0 && s_poses == 1 && s_posed == 0,
               "the confirmed player reads ready and holds the pose");
    (void)act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1);
    Test_Check(entry_of(0)->kind == KEY_FIRST, "a confirmed character does not turn");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && entry_of(0)->selectionState == 1 && s_posed == 1 &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "back takes the confirm back and stays on the page");
}

/** Two players confirm characters and loadouts and the match starts with exactly their choices. */
static void check_match_starts(void) {
    open_characters(2);
    (void)act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1);
    (void)act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1);
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY + 1, 0) == MOTECH_OK &&
                   act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && g_characterSelectionMenu == nullptr,
               "the last ready row opens the loadout page");
    const Shared_PlayerSettingsRecord *seats = g_gameSettings.playerSettings;
    Test_Check(seats[0].enabled == 1 && seats[0].character == 5 && seats[1].enabled == 1 && seats[1].character == 1 &&
                   seats[0].slot == 0 && seats[1].slot == 1,
               "the roster seats both players with their characters");
    for (int i = 2; i < 8; i++) {
        Test_Check(seats[i].enabled == 0, "no other seat is taken");
    }

    const EquipmentPanel *panels = g_equipmentAndResultsScreen->panels;
    Test_Check(s_select.player == 0 && panels[0].values[0] == 0 && panels[0].values[1] == 1 && panels[0].values[2] == 0 &&
                   panels[0].values[3] == 2 && panels[0].values[4] == 0,
               "the loadout starts from the weapons of the character");
    Test_Check(act(MWUI_ACT_ADJUST, UI_SELECT_ID_EQUIP_CHOICE + 4, 1) == MOTECH_OK && panels[0].values[4] == 1,
               "a loadout column turns");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_CONFIRM, 0) == MOTECH_OK && s_select.player == 1 &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "the first confirm hands the page to the second player");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && s_select.player == 0, "back returns to the first player");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_CONFIRM, 0);
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_CONFIRM, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO && g_equipmentAndResultsScreen == nullptr && s_blocks == 0,
               "the last confirm opens the arena page and releases the loadout");
    Test_Check(seats[0].weapons[12] == 1 && seats[0].weapons[10] == 0 && seats[0].loadout[12] == 4 && seats[1].weapons[10] == 1 &&
                   seats[1].weapons[12] == 0,
               "each player takes the chosen loadout into the match");

    Test_Check(Setup_Prepare() == MOTECH_OK && strcmp(s_match.arena, "GAUNTLET") == 0, "the arena page opens on the cup");
    for (int i = 0; i < ENTRY_HOPELESS; i++) {
        Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_ARENA, 1) == MOTECH_OK, "the arena row turns");
    }
    Test_Check(strcmp(s_match.arena, "LEVEL 27") == 0, "the arena row names the level in capitals");
    g_selectedLevelId = 0; /* the stage the main menu sets */
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_CONFIRM, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
               "the arena page leads to the match options");
    Test_Check(s_starts == 0 && act(MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) == MOTECH_OK && s_starts == 1, "the match starts");
    Test_Check(s_started_level == LEVEL_HOPELESS && s_started_kind == 2, "the match starts on the arena the page showed");
}

/** Every arena of every category is the stage its match starts on, and entry 0 starts a cup of that category. */
static void check_every_arena(void) {
    static const int kinds[CATEGORIES] = {2, 3, 1, 0};
    bool seen[ARENAS] = {false};
    int arenas = 0;
    fresh_game();
    (void)UI_ScreenOpen(MATCH_SCREEN_SCENARIO);
    Setup_Release();
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_CONFIRM, 0) == MOTECH_ERR_INVALID && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO,
               "a page that prepared no arena confirms nothing");
    Test_Check(Setup_Prepare() == MOTECH_OK, "the arena page prepares its lists");
    for (int category = 0; category < CATEGORIES; category++) {
        Test_Check(s_match.category == category && s_match.selection == 0, "a category opens on its cup");
        Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_CONFIRM, 0) == MOTECH_OK && g_scenarioCupProgress.index == kinds[category] &&
                       g_scenarioCupProgress.stages == 1 && g_currentResultMode.kind == kinds[category],
                   "entry 0 starts the cup of its category at its first stage");
        const int cup_level = g_selectedLevelId;
        bool cup_level_listed = false;
        Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "back returns to the arena page");
        for (int entry = 1; entry < s_match.selection_count; entry++) {
            char name[32];
            (void)act(MWUI_ACT_ADJUST, MATCH_ROW_ARENA, 1);
            g_selectedLevelId = -1;
            Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_CONFIRM, 0) == MOTECH_OK, "an arena confirms");
            const int level = g_selectedLevelId;
            Test_Check(level >= 0 && level < ARENAS && !seen[level], "each entry is an arena of its own");
            Test_Check(g_currentResultMode.kind == kinds[category] && g_scenarioCupProgress.index == -1,
                       "an arena plays the match kind of its category and no cup");
            (void)snprintf(name, sizeof name, "LEVEL %d", level);
            Test_Check(strcmp(s_match.arena, name) == 0, "the row names the arena the match starts on");
            seen[level] = true;
            cup_level_listed = cup_level_listed || level == cup_level;
            arenas++;
            (void)act(MWUI_ACT_BACK, 0, 0);
        }
        Test_Check(cup_level_listed, "the first stage of a cup is an arena of its category");
        Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_CATEGORY, 1) == MOTECH_OK, "the category turns");
    }
    Test_Check(arenas == ARENAS, "the four categories hold every arena once");
}

/** The Trials pages open the character page with its state: the rows turn, confirm and lead on, and the play mode stays. */
static void check_trials_selection(void) {
    fresh_game();
    (void)UI_ScreenOpen(TRIALS_OWNER_SUBMENU);
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_TWO_PLAYER, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   g_gameSettings.controllerMode == 2,
               "Two Player Trials opens the character page");
    Test_Check(entry_of(0)->selectionState == 1 && entry_of(1)->selectionState == 1 && entry_of(2)->selectionState == 0,
               "both players choose and nobody else");
    Test_Check(act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, 1) == MOTECH_OK && entry_of(0)->kind == KEY_SECOND,
               "the character row turns");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0);
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY + 1, 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT, "the ready rows lead to the loadouts");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   g_gameSettings.controllerMode == 2 && entry_of(1)->selectionState == 1,
               "back from the loadout stays in the two player trial");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0);
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY + 1, 0);
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_CONFIRM, 0);
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_CONFIRM, 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_OPTIONS && s_blocks == 0, "the loadouts lead to the trial map of two players");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   entry_of(0)->selectionState == 1 && entry_of(1)->selectionState == 1,
               "back from the trial map opens a character page that works");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && s_depth == 0 && s_blocks == 0, "back leaves the page and releases it");

    fresh_game();
    g_gameSettings.controllerMode = 1;
    (void)UI_ScreenOpen(TRIALS_OWNER_CATALOG);
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && entry_of(0)->selectionState == 1 && entry_of(1)->selectionState == 0,
               "back from the trial catalog seats the one player of the trial");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG && s_blocks == 0,
               "the ready row leads back to the catalog");
    TrialsCatalog catalog;
    for (int i = 0; i < 6; i++) {
        Defs_SetBitValue(g_localPlayerProfiles[0].levelFlags[0], i, 1);
    }
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.open[6] && !catalog.open[7],
               "the map opens the trial after the finished ones");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 7, 0) == MOTECH_ERR_INVALID &&
                   UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG,
               "a trial that is not open does not start");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 6, 0) == MOTECH_OK && g_selectedLevelId == 6 &&
                   g_currentResultMode.kind == 1,
               "a trial starts on its level in its own match kind");

    fresh_game();
    g_gameSettings.controllerMode = 4;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_ERR_INVALID && s_depth == 0 && s_blocks == 0,
               "a mode that chooses no character opens nothing");
}

/** Back on the first loadout returns to the character page, and a world without the character refuses the confirm. */
static void check_way_back(void) {
    open_characters(1);
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0);
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   g_equipmentAndResultsScreen == nullptr && entry_of(0)->selectionState == 1 && s_blocks == 1,
               "back on the loadout page opens the character page again");
    s_world_empty = true;
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0) == MOTECH_ERR_NOT_FOUND &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER && g_equipmentAndResultsScreen == nullptr,
               "a character the world lacks is reported and the page stays");
    s_world_empty = false;
}

/** A character with its own weapons confirms them as they are. */
static void check_fixed_loadout(void) {
    open_characters(1);
    s_unlocked[14] = true;
    (void)act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CHOICE, -1);
    Test_Check(entry_of(0)->kind == KEY_FIXED, "left from the first character wraps to the last unlocked one");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_READY, 0);
    Test_Check(g_equipmentAndResultsScreen->panels[0].mode == EQUIP_MODE_FIXED && s_select.equip_name[0][0] == '\0',
               "a fixed loadout offers no item");
    (void)act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_CONFIRM, 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO && g_gameSettings.playerSettings[0].weapons[13] == 1 &&
                   g_gameSettings.playerSettings[0].loadout[13] == 6,
               "a fixed loadout goes into the match unchanged");
}

/** A character page with no selection behind it refuses its rows and still closes. */
static void check_no_selection(void) {
    s_depth = 0;
    Test_Check(g_characterSelectionMenu == nullptr, "no selection is open");
    (void)UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
    Test_Check(Menu_ConfirmPlayerCharacter(0) == MOTECH_ERR_INVALID && Menu_StepPlayerCharacter(0, 1) == MOTECH_ERR_INVALID &&
                   Menu_StepPlayerCostume(0) == MOTECH_ERR_INVALID && Menu_ReopenPlayerCharacter() == MOTECH_ERR_NOT_FOUND,
               "nothing turns or confirms without a selection");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && s_depth == 0, "the page still closes");
}

/**
 * Runs the Create Match checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_character_turns();
    check_ready_confirms();
    check_match_starts();
    check_every_arena();
    check_trials_selection();
    check_way_back();
    check_fixed_loadout();
    check_no_selection();
    return 0;
}

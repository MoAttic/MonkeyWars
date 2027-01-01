/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_character_ready.c
 * @brief Create Match from the player count to the match start notice: every seat has its own cursor and confirm, the last
 * confirm opens the weapon loadout, and the last loadout opens the arena page that leads to the match. The match starts on
 * the arena the page shows, and the Trials pages open the character page with rows that work.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/CONTROL.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "FRONTEND/SCREEN.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ACHIEVE/ACHIEVE.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "MENU/MENU_MODELS.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/ARENA_ROTATION.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "PORT/QUICKMATCH.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "assets/pack_cast.h"
#include "audio/s_events.h"
#include "fighter_seat/cast_fake.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/weapon_icon.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/player_select.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "modes/modes.h"
#include "modes/tests/mode_sample.h"
#include "ui/screens/mode_words.h"
#include "qcommon/com_format.h"
#include "character_kits/cartridge_slots.h"

enum { STACK_DEPTH = 8, WEAPON_BASE = 1219, CHARACTERS = 20, PROFILE_COSTUMES = 0x57, HEAP_POISON = 0xA5 };
/** Roster rows of the characters the tests name, and their keys. */
enum { ROW_FIRST = 0, ROW_SECOND = 1, ROW_SIXTH = 5, ROW_EIGHTH = 7, ROW_FIXED = 14, ROW_RAPTOR = 15, ROW_MITES = 16 };

void *g_characterSelectionMenu;
EquipmentScreen *g_equipmentAndResultsScreen;
s32 g_menuModelFillEnabled;
f32 g_menuModelFillColor[5];
TrialCatalogue g_trialCatalogue;

/** The width of the first table mode, the one the mode id starts on. */
enum { TABLE_MODE_WIDTH = 320 };
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);
extern void Join_SeatJoinRequests(void);
extern void MatchOptions_SeatBots(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern s32 Join_GetJoinRankThreshold(s32 column, s32 row);
extern s32 Join_FindJoinModelIndex(s32 row, s32 id);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern bool g_seam_pack; /* engine_seam.c */
extern void Random_ReplaceTextOccurrences(char *text, char *find, char *replacement);
extern s32 Random_AddStageOpponent(u8 *request);
extern void Stage_PlaceStageOpponents(void);
extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);

/** The levels of the cartridge. */
enum { ARENAS = 36, LEVEL_HOPELESS = 27, MATCH_TEAMS = 4 };

static UI_SelectState s_select;
static MatchState s_match;
static int s_stack[STACK_DEPTH];
static int s_depth;
static int s_blocks;
static int s_starts;
static int s_seat;
static int s_random;
static int s_audio_status = MOTECH_OK;
static int s_refreshes;
static bool s_unlocked[CHARACTERS];
static bool s_world_empty;
/** The one weapon every character of the world holds beside the war hammer, or -1 for the usual set. */
static int s_one_weapon = -1;
static bool s_look_broken; /* no pack character loads */
/** Every character has the weapon slots of the cartridge. */
static bool s_cartridge;

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

static int s_choices; /* how often a fighter was heard to be locked in */
static int s_turns;   /* how often the turn of another fighter was heard with it */
static int s_steps;   /* how often a step before the last one was heard */
static int s_step;    /* what the last of those was heard as */

void UI_SceneRaise(int layer, int events) {
    if (events == MWUI_EVENT_FIGHTER || events == MWUI_EVENT_SKILL || events == MWUI_EVENT_SKIN || events == MWUI_EVENT_TEAM) {
        s_steps++;
        s_step = events;
        return;
    }
    Test_Check(layer == UI_LAYER_MENU && ((unsigned)events & ~(unsigned)MWUI_EVENT_MOVE_SOUND) == (unsigned)MWUI_EVENT_CHOICE,
               "the page raises the choice of a fighter and the turn it starts alone");
    s_choices++;
    s_turns += ((unsigned)events & (unsigned)MWUI_EVENT_MOVE_SOUND) != 0;
}

void Fighter_PlaySelect(int number) {
    (void)number;
}
bool Fighter_Ready(int number) {
    if (s_look_broken) {
        Pack_CastHide(number, "torn");
    }
    return !s_look_broken;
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
    s_refreshes++;
    return UI_ScreenTop(UI_LAYER_MENU) == owner ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

static int s_scrolled; /* the rows the wheel scrolled the arenas by */

void UI_MatchMapScroll(int rows) {
    s_scrolled += rows;
}

int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons) {
    (void)player;
    (void)weapons_out;
    (void)max_weapons;
    return 0;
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
    (void)cue;
    return s_audio_status;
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
    /* The war hammer, two items of the first column, one of the last column and two weapons. */
    static const s32 slots[8] = {WEAPON_BASE,      WEAPON_BASE + 5, WEAPON_BASE + 3,  0,
                                 WEAPON_BASE + 10, WEAPON_BASE + 1, WEAPON_BASE + 13, 0};
    Test_Check(kind == 11, "the world is asked for a playable character");
    memcpy(model.slots, slots, sizeof slots);
    if (s_one_weapon >= 0) {
        memset(model.slots, 0, sizeof model.slots);
        model.slots[0] = WEAPON_BASE;
        model.slots[1] = WEAPON_BASE + s_one_weapon;
    }
    if (s_cartridge) {
        memcpy(model.slots, CARTRIDGE_SLOTS[Fighter_RosterRow(character)], sizeof model.slots);
    }
    return s_world_empty ? nullptr : &model;
}

void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 extra, CVector3 position,
                               CVector3 facing, f32 scale, s32 pitchDegrees) {
    (void)position;
    (void)facing;
    (void)scale;
    (void)pitchDegrees;
    Test_Check(id >= 0 && modelKind >= 0 && previewModelId >= 0 && extra >= 0, "a preview asks for a model that can exist");
    self->actorKind = modelKind;
    return self;
}

s32 Defs_TestBit(void *bits, s32 index);
s32 Defs_TestBit(void *bits, s32 index) {
    return (s32)(((unsigned)((const u8 *)bits)[index / 8] >> (unsigned)(index % 8)) & 1u);
}

void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
void Defs_SetBitValue(u8 *bits, s32 index, s32 value) {
    const unsigned mask = 1u << (unsigned)(index % 8);
    bits[index / 8] = (u8)(value ? (unsigned)bits[index / 8] | mask : (unsigned)bits[index / 8] & ~mask);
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

static s32 s_badge;

s32 Model_SetPreviewModel(void *record, s32 count);
s32 Model_SetPreviewModel(void *record, s32 count) {
    (void)record;
    s_badge = count;
    return count;
}

static s32 s_qualifies = 1;

s32 Achieve_MatchQualifies(void);
s32 Achieve_MatchQualifies(void) {
    return s_qualifies;
}

void Runner_NoteStageOpponent(int kind, int control, int shield);
void Runner_NoteStageOpponent(int kind, int control, int shield) {
    (void)kind;
    (void)control;
    (void)shield;
}

/* ---- the setup pages past the loadout --------------------------------------------------------------------------- */

void Frontend_PrepareCustomGame(void);
void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}

void Setup_Release(void);
void Join_ResetJoinRequestEntries(void);

/** No player has a profile file here. */
void Awards_ModeRecord(int player, int type, MatchRecord *out) {
    Test_Check(player == 0 && Arenas_Count(type) > 0, "the mode page asks for the first player in a mode it has");
    *out = (MatchRecord){0};
}

/** The name of a level as the pack holds it, in small letters here so the page has to raise them. */
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity);
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Com_Text(name, (size_t)capacity, "level %d", (int)level);
}

/** Every trial leads to the next one. */
Preset *Achieve_CopyPreset(s32 trial, s32 row, s32 column) {
    static Preset preset;
    (void)row;
    (void)column;
    preset = (Preset){.header = {(u8)(trial + 2)}};
    return &preset;
}

void Com_RngHold(void);
void Com_RngHold(void) {
}

s32 Graphu64_NextRandom(void);
s32 Graphu64_NextRandom(void) {
    return s_random++;
}

/** The people Player Select was opened for last. */
static int s_picking;
/** The players of the last run that character select started. */
static int s_runs;
int TrialsFlow_Begin(void) {
    s_runs = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        s_runs += g_gameSettings.playerSettings[i].enabled == 1;
    }
    return MOTECH_OK;
}

/* Player Select, which goes on once everyone_picks. */
int G_MenuOpenPlayerSelect(int players) {
    s_picking = players;
    return UI_ScreenOpen(PLAYER_SELECT_OWNER);
}
int Achieve_SavePlayers(void) {
    return MOTECH_OK;
}
const char *Achieve_SaveText(void) {
    return "";
}
const OptPage *Options_PageFind(int owner) {
    (void)owner;
    return nullptr;
}

uint8_t IN_PadPresence(void);
uint8_t IN_PadPresence(void) {
    return 3;
}

/** No scenario runs, so the bots drive no seat of a human. */
int Runner_BotPilot(void) {
    return 0;
}

/** The match start notice, screen 25. */
int G_PauseOpenMatchStart(void) {
    s_starts++;
    return MOTECH_OK;
}
int G_PauseStartTrial(void) {
    s_starts++;
    return MOTECH_OK;
}
int G_PauseOpenMatchup(void) {
    s_starts++;
    return MOTECH_OK;
}

void Frontend_StartQuickmatchPlayers(int humans, int bots);
void Frontend_StartQuickmatchPlayers(int humans, int bots) {
    (void)humans;
    (void)bots;
    Test_Check(false, "Create Match never starts a quickmatch");
}

/* ---- the title slice beside screen 9's CONTINUE ------------------------------------------------------------------ */

/* Time Trial and Frag Fest stay locked here, so nothing enters them. */
int Frontend_UnlockedTrialModes(void);
int Frontend_UnlockedTrialModes(void) {
    return 0;
}
void Frontend_SeatOnePlayer(void);
void Frontend_SeatOnePlayer(void) {
    Test_Check(false, "no locked mode is entered");
}
void Frontend_SeatCatalogPlayer(void);
void Frontend_SeatCatalogPlayer(void) {
    Test_Check(false, "no locked mode is entered");
}
void *Scene_GetBlLevelData(void *world, s32 level);
void *Scene_GetBlLevelData(void *world, s32 level) {
    (void)world;
    (void)level;
    Test_Check(false, "no Frag Fest map is read");
    return nullptr;
}

/* The other rows of the title slice, which no test here presses. */
void Frontend_EnsureStatsProfile(void);
void Frontend_EnsureStatsProfile(void) {
    Test_Check(false, "CONTINUE reads no statistics");
}
void Frontend_ResetPlayedLevels(void);
void Frontend_ResetPlayedLevels(void) {
    Test_Check(false, "CONTINUE resets no trial");
}
int Frontend_HasPlayedLevels(void);
int Frontend_HasPlayedLevels(void) {
    Test_Check(false, "CONTINUE asks about no reset");
    return 0;
}
int Frontend_BeginModeFade(int target);
int Frontend_BeginModeFade(int target) {
    (void)target;
    Test_Check(false, "CONTINUE starts no mode fade");
    return 0;
}
int Frontend_EndTitleFade(void);
int Frontend_EndTitleFade(void) {
    Test_Check(false, "CONTINUE ends no title fade");
    return 0;
}
void G_BootPress(void) {
    Test_Check(false, "CONTINUE is no boot press");
}
int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)owner;
    (void)how;
    Test_Check(false, "CONTINUE cuts to no page");
    return MOTECH_ERR_INVALID;
}

/* ---- the 3D of the pages ----------------------------------------------------------------------------------------- */

void Menu_PlaceLoadoutItem(struct MenuModelItem *item, s32 player) {
    Test_Check(item != nullptr && player >= 0 && player < UI_SELECT_PLAYERS, "each seat has its own item");
}

/* ---- the tests -------------------------------------------------------------------------------------------------- */

/** Sends one action of the seat s_seat names to the page on top through the handler that owns it. */
static int act(MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta, .seat = s_seat};
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    int status = MOTECH_OK;
    switch (top) {
    case UI_SELECT_OWNER_CHARACTER:
        status = G_MenuSelectAction(top, &action);
        return status == MOTECH_OK ? G_MenuReadyStep(MENU_READY_SECONDS) : status;
    case UI_SELECT_OWNER_EQUIPMENT:
        status = G_MenuSelectAction(top, &action);
        return status == MOTECH_OK ? G_EquipReadyStep(MENU_READY_SECONDS) : status;
    case TITLE_OWNER_NEW_GAME:
        return G_MenuTitleAction(top, &action);
    case TRIALS_OWNER_CATALOG:
    case TRIALS_OWNER_OPTIONS:
    case TRIALS_OWNER_SUBMENU:
    case TRIALS_OWNER_QUIT:
    case TRIALS_OWNER_NOTICE:
        return G_MenuTrialsAction(top, &action);
    case HEADCOUNT_SCREEN:
        return G_MenuPlayerFlowAction(top, &action);
    case PLAYER_SELECT_OWNER:
        Test_Check(kind == MWUI_ACT_BACK && UI_ScreenClose(PLAYER_SELECT_OWNER) == MOTECH_OK, "only back leaves the picking here");
        return G_PlayerFlowReturn();
    default:
        return G_MenuMatchAction(top, &action);
    }
}

/** Sends one action of a seat. */
static int act_as(int seat, MwuiActionKind kind, int id, int delta) {
    s_seat = seat;
    const int status = act(kind, id, delta);
    s_seat = 0;
    return status;
}

/** The selector of what is chosen for a seat. */
static int selector(int seat) {
    return UI_SELECT_ID_CHARACTER_ROW + seat;
}

/** Accepts what the fighter of a seat stands on: its character, its skin, its team or its level. */
static int take_step(int seat) {
    const SelectionScreenPlayer *entry = &((const SelectionScreenState *)g_characterSelectionMenu)->players[Menu_FirstOnShow() + seat];
    const bool grid = Menu_FighterStep(Menu_FirstOnShow() + seat) == SELECT_STEP_FIGHTER;
    return act_as(seat, MWUI_ACT_ACTIVATE, grid ? UI_SELECT_ID_CHARACTER_CELL + Fighter_Cell(entry->number) : selector(seat), 0);
}

/** Makes every bot ready as it was dealt, once each person is. The players press in turn. Gives the first refusal. */
static int bots_ready(void) {
    for (int press = 0; press < 4 * COM_SEAT_MAX && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER; press++) {
        const SelectionScreenState *menu = g_characterSelectionMenu;
        int seat = SELECT_NOBODY;
        for (int fighter = 0; fighter < COM_SEAT_MAX; fighter++) {
            if (Menu_PlayerIsChoosing(fighter) && !menu->players[fighter].leveled) {
                return MOTECH_OK; /* a person still chooses */
            }
        }
        for (int player = 0; player < UI_SELECT_PLAYERS && seat == SELECT_NOBODY; player++) {
            const int drives = Menu_DrivenSeat(player);
            if (drives != SELECT_NOBODY && Menu_PlayerIsChoosing(Menu_FirstOnShow() + drives)) {
                seat = drives;
            }
        }
        Test_Check(seat != SELECT_NOBODY && menu->players[Menu_FirstOnShow() + seat].leveled, "a player has a bot to choose for");
        const int status = take_step(seat);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

/** Accepts the portrait of a roster row for a player, and after the last player chooses the bots. */
static int confirm_character(int seat, int row) {
    const int status = act_as(seat, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + row, 0);
    return status == MOTECH_OK ? bots_ready() : status;
}

/** Accepts the OK of a player's rack. */
static int confirm_loadout(int seat) {
    return act_as(seat, MWUI_ACT_ACTIVATE, UI_SelectEquipRow(seat % SELECT_CORNERS, UI_SELECT_EQUIP_COLUMNS), 0);
}

/** The character page's entry of a player. */
static const SelectionScreenPlayer *entry_of(int player) {
    Test_Check(g_characterSelectionMenu != nullptr, "the character page has its state");
    return &((const SelectionScreenState *)g_characterSelectionMenu)->players[player];
}

/** Tells whether a fighter stands on the character of a row of the roster. */
static bool stands_on(int fighter, int row) {
    return entry_of(fighter)->number == Fighter_OfCell(row);
}

/** Empties the screen stack and the match, and gives every player a fresh profile with three characters. */
static void fresh_game(void) {
    s_depth = 0;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    for (int i = 0; i < IN_PLAYERS; i++) {
        g_localPlayerProfiles[i].player = -1;
    }
    memset(s_unlocked, 0, sizeof s_unlocked);
    s_unlocked[0] = s_unlocked[5] = s_unlocked[7] = true;
}

/** Turns the humans, then the bots under them. */
static void choose_count(Headcount count) {
    const HeadcountChoice *choice = Headcount_Choice();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == HEADCOUNT_SCREEN, "the screen asks who plays");
    for (int turn = 0; turn < UI_SELECT_PLAYERS && choice->count.humans != count.humans; turn++) {
        (void)act(MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, choice->count.humans < count.humans ? 1 : -1);
    }
    for (int turn = 0; turn < COM_SEAT_MAX && choice->count.bots != count.bots; turn++) {
        (void)act(MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, choice->count.bots < count.bots ? 1 : -1);
    }
    Test_Check(choice->count.humans == count.humans && choice->count.bots == count.bots, "the rows turn to the count");
}

/** Lets everyone on Player Select pick, which closes it for the page that follows. */
static void everyone_picks(int players) {
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PLAYER_SELECT_OWNER && s_picking == players, "every human picks who to play as");
    Test_Check(UI_ScreenClose(PLAYER_SELECT_OWNER) == MOTECH_OK, "and goes on");
}

/** Finds the row of the arena of a level in the mode in force. */
static int arena_row(int level) {
    int place = 0;
    while (place < s_match.arenas && Arenas_Level(s_match.mode.type, place) != level) {
        place++;
    }
    Test_Check(place < s_match.arenas, "the mode plays on the level");
    return MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + place;
}

/** Opens the mode page of a Create Match for so many fighters, whose humans picked their profiles before it. It stands on Blood Lust. */
static void open_modes(Headcount count) {
    fresh_game();
    Setup_Release();
    g_gameSettings.controllerMode = 1; /* a trial was played before */
    g_gameSettings.playerSettings[5].enabled = 1; /* a bot of the match before */
    Test_Check(G_PlayerFlowOpen(PLAYER_FLOW_MATCH) == MOTECH_OK, "Create Match asks how many play");
    choose_count(count);
    Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_CONTINUE, 0) == MOTECH_OK, "who plays leads on");
    if (count.humans > 0) {
        everyone_picks(count.humans);
        (void)UI_ScreenOpen(MATCH_SCREEN_MODE);
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE && Setup_Prepare() == MOTECH_OK && s_match.mode.type == MODES_KIND_BLOOD_LUST,
               "to the modes");
}

/** Goes on from the mode page to its arenas. */
static void to_maps(void) {
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_CONTINUE, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS && Setup_Prepare() == MOTECH_OK,
               "CONTINUE leads to the maps");
}

/** Opens the map page of a Blood Lust for so many fighters. */
static void open_maps(Headcount count) {
    open_modes(count);
    to_maps();
}

/** Opens the character page through every page before it, for a Blood Lust of at least four fighters. */
static void open_characters(int players) {
    open_maps((Headcount){players, players < 4 ? 4 - players : 0});
    Test_Check(act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "a map leads to the character page");
}

/** The page as its tree would show it now. */
static const UI_SelectState *shown(int owner) {
    G_SelectSnapshot(owner, &s_select);
    return &s_select;
}

/** The cursor gives the player the unlocked character it stands on in the first skin, and the selector turns the skin after it. */
static void check_character_turns(void) {
    static const int walk[] = {ROW_SECOND, ROW_SIXTH, ROW_EIGHTH, ROW_FIRST};
    open_characters(1);
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        const bool open = row == ROW_FIRST || row == ROW_SECOND || row == ROW_SIXTH || row == ROW_EIGHTH;
        Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->open[row] == open, "the grid shows the unlocked characters alone");
    }
    for (size_t i = 0; i < sizeof walk / sizeof walk[0]; i++) {
        Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + walk[i], 0) == MOTECH_OK &&
                       stands_on(0, walk[i]) && entry_of(0)->selectionState == 1,
                   "the cursor chooses the character it stands on");
        Test_Check(entry_of(0)->model.actorKind == entry_of(0)->number + 911,
                   "the portrait follows the character");
        Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->seat[0].cell == walk[i], "the seat's cursor lies on the character");
    }
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_FIXED, 0) == MOTECH_ERR_INVALID &&
                   stands_on(0, ROW_FIRST),
               "a locked character is refused");

    ProfileStorage()[PROFILE_COSTUMES] = 2; /* the first player earned two costumes for the first character */
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->seat[0].costumes == 2, "the page has the earned skins");
    Test_Check(act(MWUI_ACT_ADJUST, selector(0), 1) == MOTECH_OK && act(MWUI_ACT_ACTIVATE, selector(0), 0) == MOTECH_OK && stands_on(0, ROW_FIRST) &&
                   entry_of(0)->choice == 0 && Menu_FighterStep(0) == SELECT_STEP_FIGHTER,
               "the name turns nothing and takes no press, the grid chooses");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && Menu_FighterStep(0) == SELECT_STEP_SKIN &&
                   entry_of(0)->selectionState == 1 && entry_of(0)->choice == 0,
               "a character with more skins asks for one after it");
    Test_Check(act(MWUI_ACT_ADJUST, selector(0), 1) == MOTECH_OK && entry_of(0)->choice == 1 && stands_on(0, ROW_FIRST),
               "the selector turns the skin and keeps the character");
    Test_Check(act(MWUI_ACT_ADJUST, selector(0), 1) == MOTECH_OK && entry_of(0)->choice == 0 && act(MWUI_ACT_ADJUST, selector(0), -1) == MOTECH_OK &&
                   entry_of(0)->choice == 1,
               "the skins wrap both ways");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(0) == SELECT_STEP_FIGHTER, "back returns to the character");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && entry_of(0)->choice == 1,
               "the cursor back on the same character keeps the skin");
    (void)act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_SECOND, 0);
    Test_Check(entry_of(0)->choice == 0, "another character starts in the first skin");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK && !stands_on(0, ROW_SECOND) &&
                   entry_of(0)->selectionState == 1,
               "the cursor on the question mark draws another character and confirms nothing");
    const s32 drawn = entry_of(0)->number;
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK && entry_of(0)->number == drawn,
               "a pointer that moves over it draws no other");
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->seat[0].costumes == 1, "and shows no costumes of a fighter who passes by");

    Test_Check(!shown(UI_SELECT_OWNER_CHARACTER)->seat[SELECT_CORNERS].seated, "a free seat shows no fighter");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS && s_blocks == 0,
               "back leaves the character page and releases it");
}

/** Accept on the question mark locks the fighter the bay shows, of the roster or of a pack, and puts the cursor on him. */
static void check_random_locks(void) {
    bool roster = false, pack = false;
    for (int round = 0; round < 64; round++) {
        open_characters(2);
        s_random = 7 * round;
        (void)act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0);
        const s32 number = entry_of(0)->number;
        const bool cast = number >= PACK_CHARACTER_FIRST;
        Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK && entry_of(0)->number == number &&
                       entry_of(0)->selectionState == 3 && !(entry_of(0)->blink > 0.0),
                   "accept confirms the fighter on show, whose blink is over within the ready time");
        const UI_SelectState *page = shown(UI_SELECT_OWNER_CHARACTER);
        Test_Check(page->cursor[0] == UI_SELECT_ID_NONE && page->seat[0].cell == Fighter_Cell(number) && page->named == (cast ? 0 : -1),
                   "the cursor stands on his square and a pack character is named");
        Test_Check(entry_of(1)->selectionState == 1, "the other player still chooses");
        roster = roster || !cast;
        pack = pack || cast;
        Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && entry_of(0)->selectionState == 1 && entry_of(0)->number == number,
                   "back takes the confirm back and keeps the fighter");
        Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "back leaves the page");
    }
    Test_Check(roster && pack, "both the roster and the packs are drawn");

    open_characters(1);
    (void)act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_SECOND, 0);
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK, "a tap with no hover is taken");
    Test_Check(bots_ready() == MOTECH_OK, "every bot is ready");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT &&
                   (Fighter_Number(&g_gameSettings.playerSettings[0]) != Fighter_OfCell(ROW_SECOND)),
               "a tap with no hover draws a fighter, and the last confirm opens the loadouts with him");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "both pages close");
}

/** Every player has an own cursor, confirms in any order and takes back the own confirm alone. */
static void check_seats_choose(void) {
    static const int rows[] = {ROW_FIRST, ROW_SECOND, ROW_SIXTH, ROW_EIGHTH};
    for (int players = 2; players <= SELECT_CORNERS; players++) {
        open_characters(players);
        for (int seat = 0; seat < SELECT_CORNERS; seat++) {
            const UI_SelectSeat *entry = &shown(UI_SELECT_OWNER_CHARACTER)->seat[seat];
            Test_Check(entry->seated && entry->leveled == (seat >= players) && entry->idle == (seat >= players),
                       "the page seats the players of the match, and bots that wait after them");
            if (seat >= players) {
                Test_Check(s_select.drives[seat] == SELECT_NOBODY, "a pad with no player chooses for nobody");
                continue;
            }
            Test_Check(act_as(seat, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + rows[seat], 0) == MOTECH_OK, "a cursor moves");
        }
        for (int seat = 0; seat < players; seat++) {
            Test_Check(stands_on(seat, rows[seat]) && shown(UI_SELECT_OWNER_CHARACTER)->seat[seat].cell == rows[seat],
                       "every player stands on the own character");
        }
        const int last = players - 1;
        (void)act_as(last, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0);
        for (int seat = 0; seat < players; seat++) {
            Test_Check(s_select.cursor[seat] == (seat == last ? UI_SELECT_ID_CHARACTER_RANDOM : UI_SELECT_ID_NONE),
                       "one cursor on the question mark moves no other");
        }
        Test_Check(confirm_character(last, rows[last]) == MOTECH_OK && entry_of(last)->selectionState == 3 &&
                       s_select.cursor[last] == UI_SELECT_ID_NONE,
                   "the last player may confirm first");
        for (int seat = 0; seat < last; seat++) {
            Test_Check(Menu_PlayerIsChoosing(seat), "the others still choose");
        }
        Test_Check(act_as(last, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && stands_on(last, rows[last]),
                   "a confirmed player moves no more");
        Test_Check(act_as(last, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && entry_of(last)->selectionState == 1 &&
                       UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
                   "back takes the own confirm back and stays on the page");
        (void)confirm_character(last, rows[last]);
        Test_Check(act_as(0, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS && s_blocks == 0,
                   "back of a player with no confirm leaves the page");
    }
}

/** The bots chosen before the characters reach the options and the match. */
static void check_bot_default(void) {
    const MatchOptions *options = &s_match.options;
    for (int players = 1; players <= UI_SELECT_PLAYERS; players++) {
        open_characters(players);
        for (int seat = 0; seat < players; seat++) {
            (void)confirm_character(seat, ROW_FIRST);
        }
        for (int seat = 0; seat < players; seat++) {
            (void)confirm_loadout(seat);
        }
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS, "the last loadout leads to the options");
        const int chosen = s_match.count.bots;
        Test_Check(options->bots == chosen && Join_CountUsedSlots() == chosen && chosen == (players < 4 ? 4 - players : 0),
                   "the options keep the bots chosen");
        s_starts = 0;
        Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) == MOTECH_OK && s_starts == 1, "the notice opens");
        int bots = 0;
        for (int i = 0; i < COM_SEAT_MAX; i++) {
            bots += g_gameSettings.playerSettings[i].enabled && g_gameSettings.playerSettings[i].locked;
            Test_Check(!g_gameSettings.playerSettings[i].watched, "the people have the views");
        }
        Test_Check(bots == options->bots, "the match seats the bots of the options");
        Setup_Release();
    }
    Join_ResetJoinRequestEntries();
}


/** Left and right turn the level of the first bot around both ends, and nobody turns that of another fighter. */
static void check_level_turns(void) {
    static const struct {
        int delta, level;
    } turns[] = {{1, 2}, {1, 0}, {-1, 2}, {-1, 1}};
    for (size_t i = 0; i < sizeof turns / sizeof turns[0]; i++) {
        Test_Check(act_as(1, MWUI_ACT_ADJUST, selector(1), turns[i].delta) == MOTECH_OK && entry_of(1)->level == turns[i].level, "the selector turns the level");
    }
    const s32 other = entry_of(2)->level;
    Test_Check(act_as(1, MWUI_ACT_FOCUS, selector(1), 0) == MOTECH_OK && entry_of(1)->level == 1, "a pointer over it turns nothing");
    Test_Check(act_as(1, MWUI_ACT_ADJUST, selector(2), 1) == MOTECH_OK && entry_of(2)->level == other && entry_of(1)->level == 1,
               "nor does the selector of another bot");
}

/** Turns the level of the bot of a seat to one it plays on. */
static void set_level(int seat, int level) {
    for (int turn = 0; turn < UI_SELECT_LEVELS && entry_of(seat)->level != level; turn++) {
        Test_Check(act_as(seat, MWUI_ACT_ADJUST, selector(seat), 1) == MOTECH_OK, "the level turns");
    }
    Test_Check(entry_of(seat)->level == level, "to the one asked for");
}

/** The bots of a match on character select: a player who is ready chooses for the next one, first its character and then its level, and
 * what is chosen goes into the match. */
static void check_match_bots(void) {
    open_characters(1);
    const UI_SelectState *page = shown(UI_SELECT_OWNER_CHARACTER);
    for (int bot = 1; bot < 4; bot++) {
        const UI_SelectSeat *seat = &page->seat[bot];
        Test_Check(seat->seated && seat->choosing && seat->idle && seat->leveled && seat->number == bot + 1 &&
                       page->open[seat->cell] && Join_PlaysTier(Fighter_OfCell(seat->cell), seat->level) && UI_SelectSeatPlace(page, bot) == SELECT_PLACE_NONE,
                   "a bot waits unseen on a character the page offers, on a level that one plays on");
    }
    Test_Check(page->drives[0] == 0, "the player starts on the own fighter");
    s_choices = s_turns = 0;
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && s_choices == 1 && s_turns == 1,
               "a choice is heard, and the turn of the bot with it");
    page = shown(UI_SELECT_OWNER_CHARACTER);
    Test_Check(page->drives[0] == 1 && !page->seat[1].idle && page->seat[2].idle, "and the player goes on to the first bot");
    Test_Check(UI_SelectSeatPlace(page, 1) == SELECT_PLACE_WHOLE && UI_SelectSeatPlace(page, 2) == SELECT_PLACE_NONE,
               "which has its whole bay while the next one waits unseen");
    Test_Check(act_as(1, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_SIXTH, 0) == MOTECH_OK && stands_on(1, ROW_SIXTH), "its cursor moves");
    const int dealt = entry_of(1)->level;
    Test_Check(act_as(1, MWUI_ACT_ADJUST, selector(1), 1) == MOTECH_OK && act_as(1, MWUI_ACT_ACTIVATE, selector(1), 0) == MOTECH_OK &&
                   entry_of(1)->level == dealt && stands_on(1, ROW_SIXTH) && Menu_FighterStep(1) == SELECT_STEP_FIGHTER,
               "nothing turns or takes a press before the fighter is chosen");
    memset(s_unlocked, true, sizeof s_unlocked);
    Test_Check(act_as(1, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_FIXED, 0) == MOTECH_OK && entry_of(1)->level == 2 &&
                   act_as(1, MWUI_ACT_ADJUST, selector(1), 1) == MOTECH_OK && entry_of(1)->level == 2 &&
                   act_as(1, MWUI_ACT_BACK, 0, 0) == MOTECH_OK,
               "a character that plays on HARD alone stays there");
    Test_Check(act_as(1, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_EIGHTH, 0) == MOTECH_OK && entry_of(1)->level == dealt,
               "and the level from before comes back with another one");
    s_choices = s_turns = s_steps = 0;
    Test_Check(act_as(1, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_EIGHTH, 0) == MOTECH_OK && s_choices == 0 && s_steps == 1 && s_step == MWUI_EVENT_FIGHTER && s_turns == 0 &&
                   !(entry_of(1)->blink > 0.0) &&
                   entry_of(1)->selectionState == 1 && shown(UI_SELECT_OWNER_CHARACTER)->seat[1].step == SELECT_STEP_LEVEL &&
                   UI_SelectSeatPlace(&s_select, 1) == SELECT_PLACE_WHOLE,
               "accept on the character goes on to its level with a light cue of its own, no lock and no flash");
    Test_Check(act_as(1, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && stands_on(1, ROW_EIGHTH),
               "a pointer over the grid leaves the character");
    Test_Check(act_as(1, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(1) == SELECT_STEP_FIGHTER && entry_of(0)->selectionState == 3 &&
                   UI_SelectSeatPlace(shown(UI_SELECT_OWNER_CHARACTER), 1) == SELECT_PLACE_WHOLE,
               "back returns to the character");
    s_turns = 0;
    Test_Check(act_as(1, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_EIGHTH, 0) == MOTECH_OK &&
                   act_as(1, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && stands_on(1, ROW_EIGHTH) &&
                   Menu_FighterStep(1) == SELECT_STEP_LEVEL,
               "a press on another portrait takes nothing while the panel is open");
    set_level(1, 1);
    s_choices = s_steps = 0;
    check_level_turns();
    Test_Check(s_choices == 0 && s_steps > 0 && s_step == MWUI_EVENT_SKILL, "a level that turns has a light cue of its own");
    Test_Check(act_as(1, MWUI_ACT_ACTIVATE, selector(1), 0) == MOTECH_OK && entry_of(1)->selectionState == 3 &&
                   g_joinRequestEntries[0].id == Fighter_OfCell(ROW_EIGHTH) && g_joinRequestEntries[0].variant == 1 &&
                   s_turns == 1,
               "the bot goes into the match with its level, and the turn of the next one is heard");
    Test_Check(act_as(2, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(1) == SELECT_STEP_LEVEL && entry_of(0)->selectionState == 3,
               "back takes the last bot back first, on its level");
    Test_Check(act_as(1, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(1) == SELECT_STEP_FIGHTER, "then its character");
    Test_Check(act_as(1, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && entry_of(0)->selectionState == 1, "then the own fighter");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS, "and then leaves");
    Join_ResetJoinRequestEntries();
}

/** Every fighter of the roster chosen for a bot goes into the match as itself on each level it plays on: its number, its first costume
 * and its own name. A hard Adon in the costume of its level would be a Huntress. */
static void check_bots_as_chosen(void) {
    enum { BOT = 1 };
    const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[Runner_JoinSlot(0)];
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        const s32 number = Fighter_OfCell(row);
        for (int level = 0; level < UI_SELECT_LEVELS; level++) {
            if (!Join_PlaysTier(number, level)) {
                continue;
            }
            open_characters(1);
            memset(s_unlocked, true, sizeof s_unlocked);
            Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK &&
                           act_as(BOT, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + row, 0) == MOTECH_OK,
                       "the bot is chosen");
            set_level(BOT, level);
            Test_Check(act_as(BOT, MWUI_ACT_ACTIVATE, selector(BOT), 0) == MOTECH_OK, "then its level");
            MatchOptions_SeatBots();
            Test_Check(seat->enabled && seat->locked && Fighter_Number(seat) == number && seat->look == 0, "the bot is the fighter that was chosen");
            Test_Check(seat->team == level && seat->variant == 0, "on its level, in the first costume");
            Test_Check(strcmp((const char *)seat->name, g_rewardItemTiers[row].text[g_gameSettings.language]) == 0, "and by its own name");
        }
    }
    Join_ResetJoinRequestEntries();
}

/** Any pad chooses for a match of bots alone, and for one person. */
static void check_any_pad(void) {
    open_maps((Headcount){0, 2});
    Test_Check(act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK, "two bots alone are chosen");
    for (int bot = 0; bot < 2; bot++) {
        const UI_SelectState *page = shown(UI_SELECT_OWNER_CHARACTER);
        for (int pad = 0; pad < UI_SELECT_PLAYERS; pad++) {
            Test_Check(page->drives[pad] == bot, "every pad moves the one cursor");
        }
        Test_Check(take_step(bot) == MOTECH_OK && take_step(bot) == MOTECH_OK, "the bot is ready");
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS, "and both lead on");
    Join_ResetJoinRequestEntries();
    open_characters(1);
    for (int pad = 0; pad < UI_SELECT_PLAYERS; pad++) {
        Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->drives[pad] == 0, "one person chooses with any pad");
    }
    Join_ResetJoinRequestEntries();
}

/** The options of a Blood Lust with two players: each row turns its own setting and the numbers wrap. */
static void check_options(void) {
    const MatchOptions *options = &s_match.options;
    static s16 *const settings[MATCH_LIMIT_COUNT] = {&g_gameSettings.players, &g_gameSettings.laps, &g_gameSettings.trialScore,
                                                     &g_gameSettings.trialOther};
    Test_Check(!options->limit_off[MATCH_LIMIT_FRAG] && !options->limit_off[MATCH_LIMIT_TIME] &&
                   options->limit_off[MATCH_LIMIT_TAG] && options->limit_off[MATCH_LIMIT_FLAG],
               "Blood Lust plays to frags and time");
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        *settings[i] = 0;
        if (options->limit_off[i]) {
            Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_LIMIT + i, 1) == MOTECH_ERR_INVALID && *settings[i] == 0,
                       "a limit the match does not use is refused");
            continue;
        }
        Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_LIMIT + i, -1) == MOTECH_OK && *settings[i] == MATCH_LIMIT_MAX &&
                       options->limit[i] == MATCH_LIMIT_MAX,
                   "a limit wraps from none to the most");
        Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_LIMIT + i, 1) == MOTECH_OK && *settings[i] == 0, "and back");
        (void)act(MWUI_ACT_ADJUST, MATCH_ROW_LIMIT + i, 1);
        Test_Check(options->limit[i] == 1, "a limit steps by one");
    }
    Test_Check(options->friend_off && act(MWUI_ACT_ACTIVATE, MATCH_ROW_KILL_FRIEND, 0) == MOTECH_ERR_INVALID,
               "with no teams nobody has a friend");
    s_audio_status = MOTECH_ERR_CONTRACT;
    s_refreshes = 0;
    Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_LIMIT + MATCH_LIMIT_TIME, 1) == MOTECH_OK && options->limit[MATCH_LIMIT_TIME] == 2 &&
                   s_refreshes == 1,
               "a run with no audio still turns a row and shows it");
    s_audio_status = MOTECH_OK;
    Test_Check(options->bots == 2 && options->model == 0, "the bots stay and the model of the mode stands in the bay");
}

/** Turns the mode page to a mode, alone or in teams. */
static void turn_to(int type, bool sides) {
    const int alone = type == MODES_KIND_TEAM_BLOOD_LUST ? (int)MODES_KIND_BLOOD_LUST : type; /* its teams make the other type of it */
    for (int i = 0; i < s_match.mode_count && s_match.mode.type != alone && s_match.mode.type != type; i++) {
        Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_MODE, 1) == MOTECH_OK, "the mode turns");
    }
    if (s_match.mode.sides != sides) {
        Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_SIDES, 1) == MOTECH_OK, "its teams turn");
    }
    Test_Check(s_match.mode.type == type && s_match.mode.sides == sides, "the page has the mode, alone or in teams");
}

/** Takes the first item of every rack of two players, which leads to the options. */
static void two_loadouts(void) {
    Test_Check(confirm_loadout(0) == MOTECH_OK && confirm_loadout(1) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
               "the loadouts lead to the options");
}

/** A mode past the four without teams: nobody is asked for one, and its rules take the first limit rows. */
static void check_mode_alone(void) {
    const MatchOptions *options = &s_match.options;
    const int sample = Modes_KindOf(k_mode_sample.id);
    open_modes((Headcount){2, 1});
    turn_to(sample, false);
    to_maps();
    Test_Check(act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK && g_selectedLevelId == LEVEL_HOPELESS, "a map plays it");
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->teams == 0, "with nobody asked for a team");
    Test_Check(confirm_character(0, ROW_FIRST) == MOTECH_OK && entry_of(0)->selectionState == 3 && confirm_character(1, ROW_SECOND) == MOTECH_OK,
               "a character makes a player ready");
    two_loadouts();
    Test_Check(g_currentResultMode.kind == sample && options->model == -1 && !options->teamed && options->friend_off &&
                   strcmp(options->mode, k_mode_sample.title) == 0 && G_TeamsCount() == 0,
               "the options are those of the mode without teams");
    Test_Check(options->rule[0] && ModeWords(options->rule[0]) && options->rule[1] && ModeWords(options->rule[1]) &&
                   !options->limit_off[0] && !options->limit_off[1] && options->limit_off[2] && options->limit_off[3],
               "its two rules take the first two limit rows");
    const int before = options->limit[0];
    const s16 frags = g_gameSettings.players;
    Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_LIMIT, 1) == MOTECH_OK && options->limit[0] == before + 1 &&
                   Modes_Values(sample)[0] == before + 1 && g_gameSettings.players == frags,
               "a rule turns and the limit of the cartridge stays");
    Test_Check(act(MWUI_ACT_ADJUST, MATCH_ROW_KILL_FRIEND, 1) == MOTECH_ERR_INVALID && options->bots == 1, "nobody has a friend");
}

/** Turns a fighter who is past its character to a team and accepts it, and then the level of a bot. */
static void take_team(int fighter, int team) {
    while (Menu_FighterStep(fighter) != SELECT_STEP_TEAM) {
        Test_Check(take_step(fighter) == MOTECH_OK && entry_of(fighter)->selectionState == 1, "nobody is ready without a team");
    }
    for (int turn = 0; turn < MATCH_TEAMS && entry_of(fighter)->team != team; turn++) {
        Test_Check(act_as(fighter, MWUI_ACT_ADJUST, selector(fighter), 1) == MOTECH_OK, "the team turns");
    }
    Test_Check(entry_of(fighter)->team == team && entry_of(fighter)->selectionState == 1 &&
                   act_as(fighter, MWUI_ACT_ACTIVATE, selector(fighter), 0) == MOTECH_OK,
               "the selector turns to a team and accept takes it");
    if (entry_of(fighter)->leveled) {
        Test_Check(Menu_FighterStep(fighter) == SELECT_STEP_LEVEL && entry_of(fighter)->selectionState == 1 && take_step(fighter) == MOTECH_OK,
                   "the level of a bot comes after its team, as its last choice");
    }
}

/** Back closes the panel of a bot from its team and from its level alike, and what was chosen stays for the next time. */
static void check_back_from_every_row(int bot) {
    const SelectStep rows[] = {SELECT_STEP_TEAM, SELECT_STEP_LEVEL};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        while (Menu_FighterStep(bot) != rows[i]) {
            Test_Check(take_step(bot) == MOTECH_OK && entry_of(bot)->selectionState == 1, "the bot goes on to the row");
        }
        Test_Check(act_as(bot, MWUI_ACT_ADJUST, selector(bot), 1) == MOTECH_OK, "the row turns");
        const int team = entry_of(bot)->team, level = entry_of(bot)->level;
        Test_Check(act_as(bot, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(bot) == SELECT_STEP_FIGHTER && entry_of(bot)->selectionState == 1,
                   "back leads from every row to the characters");
        Test_Check(entry_of(bot)->team == team && entry_of(bot)->level == level, "and keeps what was chosen");
    }
}

/** Chooses the characters of two players and a bot and a team for each, which leads to the racks. */
static void choose_teams(int first, int second, int bot) {
    const int teams[3] = {first, second, bot};
    for (int fighter = 0; fighter < 3; fighter++) {
        Test_Check(entry_of(fighter)->team == fighter % 2, "the fighters start on two teams in turn");
    }
    for (int fighter = 0; fighter < 3; fighter++) {
        take_team(fighter, teams[fighter]);
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT, "the last team leads to the racks");
}

/** A mode past the four in teams: each fighter chooses one of four after its character, the last one is not offered the team that would
 * hold everyone, and the seats of the match have the teams that were chosen. */
static void check_mode_in_teams(void) {
    const MatchOptions *options = &s_match.options;
    const int sample = Modes_KindOf(k_mode_sample.id);
    open_modes((Headcount){2, 1});
    turn_to(sample, true);
    to_maps();
    Test_Check(act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK, "a map plays it");
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->teams == 4, "four teams for three fighters");
    Test_Check(act(MWUI_ACT_ADJUST, selector(0), 1) == MOTECH_OK && entry_of(0)->team == 0, "no team before the character");
    Test_Check(take_step(0) == MOTECH_OK && Menu_FighterStep(0) == SELECT_STEP_TEAM && shown(UI_SELECT_OWNER_CHARACTER)->seat[0].step == SELECT_STEP_TEAM,
               "a player goes from the character to the team");
    Test_Check(act(MWUI_ACT_ADJUST, selector(1), 1) == MOTECH_OK && entry_of(0)->team == 0 && entry_of(1)->team == 1,
               "the selector of another corner is not the own");
    Test_Check(act(MWUI_ACT_ADJUST, selector(0), -1) == MOTECH_OK && entry_of(0)->team == 3 && act(MWUI_ACT_ADJUST, selector(0), 1) == MOTECH_OK &&
                   entry_of(0)->team == 0,
               "the teams wrap, and there is no fifth");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(0) == SELECT_STEP_FIGHTER && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "back returns to the character");

    take_team(0, 0);
    Test_Check(Menu_BarredTeam(2) < 0, "with one of three ready every team is open");
    take_team(1, 0);
    Test_Check(Menu_BarredTeam(2) == 0 && entry_of(2)->team != 0, "the last one stands off the team of all others");
    check_back_from_every_row(2);
    while (Menu_FighterStep(2) != SELECT_STEP_TEAM) {
        Test_Check(take_step(2) == MOTECH_OK, "the bot goes on to its team");
    }
    for (int turn = -MATCH_TEAMS; turn <= MATCH_TEAMS; turn++) {
        Test_Check(act_as(2, MWUI_ACT_ADJUST, selector(2), turn < 0 ? -1 : 1) == MOTECH_OK && entry_of(2)->team != 0, "and never turns to it");
    }
    take_team(2, 1);
    two_loadouts();
    Test_Check(options->teamed && !options->friend_off, "the options are those of teams");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "back leads over the racks to the characters");
    choose_teams(0, 0, 3);
    two_loadouts();
    s_starts = 0;
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) == MOTECH_OK && s_starts == 1, "the match starts");
    Test_Check(G_TeamsCount() == 4 && G_TeamOfSeat(0) == 0 && G_TeamOfSeat(1) == 0 && G_TeamOfSeat((uint32_t)Runner_JoinSlot(0)) == 3,
               "two people play together against the bot");
}

/** Team Blood Lust of the cartridge asks for a team in the same way, and Blood Lust after it forgets them. */
static void check_team_blood_lust(void) {
    const MatchOptions *options = &s_match.options;
    open_modes((Headcount){2, 1});
    turn_to(MODES_KIND_TEAM_BLOOD_LUST, true);
    to_maps();
    Test_Check(act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK && g_currentResultMode.kind == MODES_KIND_TEAM_BLOOD_LUST,
               "it plays on a map of Blood Lust");
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->teams == 4, "four teams");
    choose_teams(2, 1, 2);
    two_loadouts();
    Test_Check(options->model == 1 && !options->teamed && !options->friend_off && G_TeamsCount() == 3 && G_TeamOfSeat(0) == 2 &&
                   G_TeamOfSeat(1) == 1,
               "with the teams that were chosen");
    open_characters(2);
    Test_Check(G_TeamsCount() == 0 && shown(UI_SELECT_OWNER_CHARACTER)->teams == 0, "Blood Lust has none");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
}

/** Two players confirm characters and loadouts and the match starts with exactly their choices. */
static void check_match_starts(void) {
    Setup_Release(); /* the first visit of the maps */
    open_maps((Headcount){2, 2});
    const int hopeless = arena_row(LEVEL_HOPELESS);
    Test_Check(s_match.entry == MATCH_ENTRY_RANDOM && s_match.arenas == ARENAS, "the map page opens on the question mark, with every arena");
    Test_Check(act(MWUI_ACT_FOCUS, MATCH_ROW_ENTRY + MATCH_ENTRY_RANDOM, 0) == MOTECH_OK && strcmp(s_match.arena, "RANDOM") == 0 && s_match.level == -1 &&
                   act(MWUI_ACT_FOCUS, MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET, 0) == MOTECH_OK && strcmp(s_match.arena, "GAUNTLET") == 0,
               "beside them stand the two ways through all of them");
    Test_Check(act(MWUI_ACT_FOCUS, hopeless, 0) == MOTECH_OK && strcmp(s_match.arena, "LEVEL 27") == 0 && s_match.level == LEVEL_HOPELESS &&
                   strcmp(G_MatchArenaName(hopeless - MATCH_ROW_ENTRY - MATCH_ENTRY_ARENA), "LEVEL 27") == 0,
               "the cursor on a map names its level in capitals");
    Test_Check(act(MWUI_ACT_FOCUS, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + ARENAS, 0) == MOTECH_ERR_NOT_FOUND && s_match.entry == hopeless - MATCH_ROW_ENTRY,
               "a row past the list is no arena");
    g_selectedLevelId = 0; /* the stage the main menu sets */
    Test_Check(act(MWUI_ACT_ACTIVATE, hopeless, 0) == MOTECH_OK, "accept on a map leads on");
    g_gameSettings.playerSettings[7].enabled = g_gameSettings.playerSettings[7].locked = 1; /* a bot of the match before */
    Test_Check(confirm_character(0, ROW_SIXTH) == MOTECH_OK && confirm_character(1, ROW_SECOND) == MOTECH_OK, "both players are ready");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && g_characterSelectionMenu == nullptr,
               "the last confirm opens the loadout page");
    const Shared_PlayerSettingsRecord *seats = g_gameSettings.playerSettings;
    Test_Check(seats[0].enabled == 1 && seats[0].character == 5 && seats[1].enabled == 1 && seats[1].character == 1 &&
                   seats[0].slot == 0 && seats[1].slot == 1,
               "the roster seats both players with their characters");
    for (int i = 2; i < 8; i++) {
        Test_Check(seats[i].enabled == 0, "no other seat is taken");
    }

    const EquipmentPanel *panels = g_equipmentAndResultsScreen->panels;
    Test_Check(panels[0].values[1] == 0 && panels[0].values[2] == 1 &&
                   panels[0].values[3] == 0 && panels[0].values[4] == 2 && panels[0].values[5] == 0,
               "the loadout starts from the weapons of the character");
    /* The badges and the names of the cartridge's own tables, never a number in their place. */
    static const struct {
        int badge;
        const char *name;
    } items[UI_SELECT_EQUIP_COLUMNS] = {
        {WEAPON_ICON_WARHAMMER, "WARHAMMER"}, {169, "ASSAULT RIFLE"}, {171, "MAG 60"}, {179, "BOOMERANG"}, {154, "EMACIATOR"}, {152, "GRENADES"}};
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        Test_Check(act(MWUI_ACT_FOCUS, UI_SelectEquipRow(0, column), 0) == MOTECH_OK, "the cursor walks the rack");
        const UI_SelectLoadout *rack = &shown(UI_SELECT_OWNER_EQUIPMENT)->loadout[0];
        if (rack->badge[column] != items[column].badge || strcmp(rack->item, items[column].name) != 0) {
            (void)fprintf(stderr, "column %d shows badge %d and \"%s\"\n", column, rack->badge[column], rack->item);
        }
        Test_Check(!rack->packed && !rack->spare[column] && rack->column == column && rack->badge[column] == items[column].badge &&
                       strcmp(rack->item, items[column].name) == 0,
                   "a slot shows the badge of its item and the name of the one under the cursor");
    }
    Test_Check(act(MWUI_ACT_FOCUS, UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS), 0) == MOTECH_OK &&
                   shown(UI_SELECT_OWNER_EQUIPMENT)->loadout[0].item[0] == '\0',
               "OK names no item");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SelectEquipRow(0, UI_SELECT_EQUIP_MELEE), 0) == MOTECH_OK && s_badge == 5034 &&
                   act(MWUI_ACT_ADJUST, UI_SelectEquipRow(0, UI_SELECT_EQUIP_MELEE), 1) == MOTECH_OK &&
                   panels[0].values[UI_SELECT_EQUIP_MELEE] == 0 && panels[0].values[5] == 0,
               "the Warhammer turns as a model, and with no pack there is no other melee weapon");
    Test_Check(act(MWUI_ACT_ADJUST, UI_SelectEquipRow(0, 5), 1) == MOTECH_OK && panels[0].values[5] == 1 &&
                   panels[1].values[5] == 0,
               "a loadout column turns");
    Test_Check(act_as(1, MWUI_ACT_FOCUS, UI_SelectEquipRow(1, 4), 0) == MOTECH_OK && panels[1].selection == 0 &&
                   act_as(1, MWUI_ACT_ADJUST, UI_SelectEquipRow(1, 4), 1) == MOTECH_OK && panels[1].values[4] == 2 &&
                   act_as(1, MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT, 0) == MOTECH_OK && panels[0].values[5] == 1,
               "the second player waits for the turn and moves nothing");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_EQUIP_DEFAULT, 0) == MOTECH_OK && panels[0].values[5] == 1,
               "a pointer that only passes DEFAULT resets nothing");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT + 1, 0) == MOTECH_OK && panels[0].values[1] == 0 &&
                   panels[0].values[2] == 1 && panels[0].values[3] == 0 && panels[0].values[4] == 2 && panels[0].values[5] == 0 &&
                   panels[0].selection == 5,
               "DEFAULT gives the weapons of the character back and leaves the cursor");
    Test_Check(act(MWUI_ACT_ADJUST, UI_SelectEquipRow(0, 5), 1) == MOTECH_OK && panels[0].values[5] == 1, "the column turns again");
    /* The model of the item under the cursor turns as its slot does: on with a press, back with a secondary press. */
    enum { MODEL = UI_SELECT_ID_EQUIP_ITEM_TURN };
    const s32 other = panels[1].values[4];
    Test_Check(act(MWUI_ACT_ADJUST, MODEL, 1) == MOTECH_OK && panels[0].values[5] == 2 && act(MWUI_ACT_ADJUST, MODEL, -1) == MOTECH_OK &&
                   panels[0].values[5] == 1 && panels[0].selection == 5,
               "the model turns the slot under the cursor and leaves the cursor there");
    Test_Check(act_as(1, MWUI_ACT_ADJUST, MODEL + 1, 1) == MOTECH_OK && act(MWUI_ACT_FOCUS, MODEL, 0) == MOTECH_OK && panels[0].values[5] == 1 &&
                   panels[1].values[4] == other,
               "another player and a pointer that only passes turn nothing");
    Test_Check(confirm_loadout(0) == MOTECH_OK && panels[0].state == EQUIP_PANEL_CONFIRMED && Equip_PlayerIsChoosing(1) &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "the first confirm waits for the second player");
    Test_Check(act_as(0, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Equip_PlayerIsChoosing(0) &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "back takes the own confirm back");
    (void)confirm_loadout(0);
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT, 0) == MOTECH_OK && panels[0].values[5] == 1,
               "a player who confirmed keeps the rack");
    Test_Check(act_as(1, MWUI_ACT_FOCUS, UI_SelectEquipRow(1, 4), 0) == MOTECH_OK && panels[1].selection == 4 &&
                   panels[0].selection == UI_SELECT_EQUIP_COLUMNS,
               "the second player has an own cursor on the own turn");
    Test_Check(act_as(1, MWUI_ACT_ADJUST, UI_SelectEquipRow(0, 5), 1) == MOTECH_OK && panels[0].values[5] == 1 && panels[1].values[5] == 0,
               "a player turns nothing on the rack of another");
    Test_Check(confirm_loadout(1) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS && g_equipmentAndResultsScreen == nullptr && s_blocks == 0,
               "the last confirm opens the match options and releases the loadout");
    Test_Check(seats[0].weapons[0] == 1 && seats[0].loadout[0] == 0 && seats[0].weapons[12] == 1 && seats[0].weapons[10] == 0 && seats[0].loadout[12] == 4 && seats[1].weapons[10] == 1 &&
                   seats[1].weapons[12] == 0,
               "each player takes the chosen loadout into the match");

    check_options();
    s_starts = 0;
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) == MOTECH_OK && s_starts == 1 && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
               "START GAME opens the match start notice over the options");
    Test_Check(g_selectedLevelId == LEVEL_HOPELESS && g_currentResultMode.kind == 2, "the match is set to the arena the page showed");
    int bots = 0;
    for (int i = 0; i < 8; i++) {
        bots += seats[i].enabled && seats[i].locked;
        Test_Check(i < 2 || seats[i].enabled == seats[i].locked, "a seat past the players holds a bot or nobody");
    }
    Test_Check(bots == 2 && s_match.options.bots == 2, "the match seats the bots of its options and none of the match before");
}

/** A match of bots alone skips Player Select. The first player chooses for every bot, and no weapons follow. It seats every bot and gives
 * the view to the first. After it the map page stands with no page under it, and still leads back. */
static void check_bots_alone(void) {
    for (int bots = 2; bots <= COM_SEAT_MAX; bots++) {
        open_maps((Headcount){0, bots});
        Test_Check(act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK &&
                       UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
                   "bots alone lead from the map to their characters");
        Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS &&
                       act(MWUI_ACT_ACTIVATE, arena_row(LEVEL_HOPELESS), 0) == MOTECH_OK,
                   "and back to the map");
        Test_Check(bots_ready() == MOTECH_OK, "every bot is ready");
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS && g_characterSelectionMenu == nullptr && s_blocks == 0 &&
                       s_match.options.bots == bots,
                   "and those to the options, which have the bots chosen");
        for (int round = 0; round < 2; round++) {
            s_starts = 0;
            Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) == MOTECH_OK && s_starts == 1, "the match starts");
            int seated = 0, watched = 0;
            for (int i = 0; i < COM_SEAT_MAX; i++) {
                const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
                Test_Check(seat->enabled == seat->locked, "nobody but a bot is seated");
                seated += seat->enabled;
                watched += seat->enabled && seat->watched;
            }
            Test_Check(seated == bots && watched == 1 && g_gameSettings.playerSettings[7].watched, "each bot has a seat and the first the view");
        }
        s_depth = 0; /* the match closed every page and opens the mode page again */
        (void)UI_ScreenOpen(MATCH_SCREEN_MODE);
        static const int way[] = {HEADCOUNT_SCREEN, MATCH_SCREEN_MULTIPLAYER,
                                  TRIALS_NEXT_MAIN};
        for (size_t i = 0; i < sizeof way / sizeof way[0]; i++) {
            Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == way[i],
                       "after the match back leads through the count to the main menu");
        }
    }
    Join_ResetJoinRequestEntries();
}

/** The strap of the mode page and of the map page opens the options over the page. Neither page leads on, and closing the options
 * leaves the page and its choice as they were. */
static void check_strap(void) {
    static const int pages[] = {MATCH_SCREEN_MODE, MATCH_SCREEN_MAPS};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        open_modes((Headcount){1, 3});
        if (pages[i] == MATCH_SCREEN_MAPS) {
            to_maps();
        }
        const int entry = s_match.entry, depth = s_depth;
        Test_Check(act(MWUI_ACT_FOCUS, MATCH_ROW_STRAP, 0) == MOTECH_OK && s_depth == depth && s_match.entry == entry,
                   "the cursor on the strap changes nothing");
        Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_STRAP, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS &&
                       s_depth == depth + 1,
                   "the strap opens the options over the page");
        Test_Check(UI_ScreenClose(PAUSE_PAGE_OPTIONS) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == pages[i] && s_match.entry == entry,
                   "which close back to it");
    }
    Join_ResetJoinRequestEntries();
}

/** A press on the mode or on its teams turns it by one and stays on the page: CONTINUE alone leads on. */
static void check_mode_presses(void) {
    open_modes((Headcount){1, 3});
    const int depth = s_depth, type = s_match.mode.type;
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_SIDES, 0) == MOTECH_OK && s_match.mode.sides && s_depth == depth &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE,
               "a press on free for all turns it to teams");
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_SIDES, 0) == MOTECH_OK && !s_match.mode.sides && s_match.mode.type == type,
               "and a second one back");
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_MODE, 0) == MOTECH_OK && s_match.mode.type != type && s_depth == depth &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE,
               "a press on the mode turns it to the next one");
    to_maps();
    Join_ResetJoinRequestEntries();
}

/** A Gauntlet plays every arena of the mode in force once and in the order of the page, and RANDOM never the same twice in a row.*/
static void check_rotations(void) {
    const int type = s_match.mode.type, arenas = s_match.arenas;
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_ENTRY + MATCH_ENTRY_GAUNTLET, 0) == MOTECH_OK && g_currentResultMode.kind == type, "GAUNTLET leads on");
    for (int place = 0; place < arenas; place++) {
        Test_Check(g_selectedLevelId == Arenas_Level(type, place) && Rotation_Next() == (place + 1 < arenas), "it plays the arenas in their order, each once");
    }
    (void)act(MWUI_ACT_BACK, 0, 0);
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_ENTRY + MATCH_ENTRY_RANDOM, 0) == MOTECH_OK && g_currentResultMode.kind == type, "RANDOM leads on");
    for (int match = 0; match < 3 * ARENAS; match++) {
        const s32 before = g_selectedLevelId;
        s_random += 7 * match;
        Test_Check(before >= 0 && before < ARENAS && Rotation_Next() && (arenas == 1 || g_selectedLevelId != before), "each match has another arena");
    }
    (void)act(MWUI_ACT_BACK, 0, 0);
}

/** Every arena of every mode of the cartridge is the stage its match starts on. */
static void check_every_arena(void) {
    static const struct {
        int type;
        bool sides, whole; /* it plays on every level */
    } modes[] = {{MODES_KIND_BLOOD_LUST, false, true}, {MODES_KIND_TEAM_BLOOD_LUST, true, true}, {MODES_KIND_FRAG_TAG, false, false},
                 {MODES_KIND_CAPTURE_THE_FLAG, true, false}};
    fresh_game();
    s_match.count = (Headcount){1, 3};
    Setup_Release();
    (void)UI_ScreenOpen(MATCH_SCREEN_MAPS);
    Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA, 0) == MOTECH_ERR_INVALID &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS,
               "a page that prepared no arena confirms nothing");
    const int entry = s_match.entry, refreshes = s_refreshes;
    s_scrolled = 0;
    Test_Check(act(MWUI_ACT_PAGE, MATCH_ROW_ENTRY, 1) == MOTECH_OK && act(MWUI_ACT_PAGE, MATCH_ROW_ENTRY, 1) == MOTECH_OK &&
                   act(MWUI_ACT_PAGE, MATCH_ROW_ENTRY, -1) == MOTECH_OK && s_scrolled == 1 && s_match.entry == entry && s_refreshes == refreshes,
               "the wheel scrolls the arenas and chooses none");
    s_depth = 0;
    (void)UI_ScreenOpen(MATCH_SCREEN_MODE);
    Test_Check(Setup_Prepare() == MOTECH_OK, "the mode page prepares its lists");
    for (size_t m = 0; m < sizeof modes / sizeof modes[0]; m++) {
        bool seen[ARENAS] = {false};
        turn_to(modes[m].type, modes[m].sides);
        Test_Check(s_match.mode.fixed == !modes[m].whole, "the two that play on their own levels are played one way");
        Test_Check(modes[m].whole ? s_match.arenas == ARENAS : s_match.arenas > 0 && s_match.arenas < ARENAS, "a mode has its arenas");
        to_maps();
        for (int place = 0; place < s_match.arenas; place++) {
            char name[32];
            (void)act(MWUI_ACT_FOCUS, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + place, 0);
            g_selectedLevelId = -1;
            Test_Check(act(MWUI_ACT_ACTIVATE, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + place, 0) == MOTECH_OK,
                       "an arena confirms");
            const int level = g_selectedLevelId;
            Test_Check(level >= 0 && level < ARENAS && !seen[level], "each entry is an arena of its own");
            Test_Check(g_currentResultMode.kind == modes[m].type && !Rotation_Runs(), "an arena plays its mode and no match follows it");
            Com_Text(name, sizeof name, "LEVEL %d", level);
            Test_Check(strcmp(s_match.arena, name) == 0, "the row names the arena the match starts on");
            seen[level] = true;
            (void)act(MWUI_ACT_BACK, 0, 0);
        }
        check_rotations();
        Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE && s_match.mode.type == modes[m].type,
                   "back leads to the mode, which stays");
    }
}

/** A pack arena stands after the levels of the cartridge in every mode it takes, and leads to character select and the options of the mode. */
static void check_pack_modes(void) {
    const MatchOptions *options = &s_match.options;
    int played = 0;
    fresh_game();
    s_match.count = (Headcount){1, 3};
    g_seam_pack = true;
    (void)UI_ScreenOpen(MATCH_SCREEN_MODE);
    Setup_Release();
    Test_Check(Setup_Prepare() == MOTECH_OK && s_match.arenas == ARENAS + 1, "the pack brings an arena");
    for (int turn = 0; turn < 2 * s_match.mode_count; turn++) {
        const int last = s_match.arenas - 1, row = MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + last, type = s_match.mode.type;
        const bool takes = Arenas_Pack(type, last) != nullptr;
        Test_Check(takes == (type != MODES_KIND_CAPTURE_THE_FLAG && type != MODES_KIND_FRAG_TAG), "the arena has no flag and no pads, and takes every other mode");
        if (takes) {
            to_maps();
            Test_Check(act(MWUI_ACT_FOCUS, row, 0) == MOTECH_OK && s_match.packed && s_match.level == -1 && strcmp(s_match.arena, "YARD") == 0,
                       "the cursor chooses it");
            Test_Check(act(MWUI_ACT_ACTIVATE, row, 0) == MOTECH_OK && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                           g_currentResultMode.kind == type && g_selectedLevelId == PACK_LEVEL_FIRST,
                       "accept sets the match to the mode and the arena and leads to the fighters");
            Test_Check(G_MenuOpenMatchOptions() == MOTECH_OK && options->model == s_match.mode.model && options->friend_off == !s_match.mode.sides &&
                           UI_ScreenClose(MATCH_SCREEN_OPTIONS) == MOTECH_OK,
                       "the options are those of the mode");
            Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS && s_match.entry == row - MATCH_ROW_ENTRY &&
                           act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE,
                       "back leads over the arena to the mode");
            played++;
        }
        if (turn % 2 == 0) {
            (void)act(MWUI_ACT_ADJUST, MATCH_ROW_SIDES, 1);
        } else {
            (void)act(MWUI_ACT_ADJUST, MATCH_ROW_MODE, 1);
        }
    }
    Test_Check(played == 2 * (s_match.mode_count - 2), "every mode but two, each way it is played");
    g_seam_pack = false;
    Setup_Release();
}

/** The places of the two Trials in the list, which the pack of this test does not lengthen. */
enum { TRIAL_ARENA, TRIAL_NETHERSCAPE, TRIALS };

/** Chooses a Trial from the list and starts it with its players, the second of them a bot when asked. The list refuses a disabled
 * Trial, which is then taken behind its row. */
static void open_trial(int place, int players, bool bot) {
    TrialsList list;
    fresh_game();
    const Headcount count = {bot ? 1 : players, bot ? players - 1 : 0};
    s_select.trial = (UI_SelectTrial){0};
    (void)UI_ScreenOpen(TRIALS_OWNER_SUBMENU);
    const int chosen = act(MWUI_ACT_ACTIVATE, TRIALS_ID_LIST_FIRST + place, 0);
    Test_Check(G_TrialsList(&list) == MOTECH_OK && list.count == TRIALS &&
                   (G_TrialsListDisabled(place) ? chosen == MOTECH_ERR_UNSUPPORTED && G_TrialsChoose(place) == MOTECH_OK
                                                : chosen == MOTECH_OK),
               "the list leads to how many play the Trial");
    choose_count(count);
    Test_Check(act(MWUI_ACT_ACTIVATE, HEADCOUNT_ID_CONTINUE, 0) == MOTECH_OK && s_select.trial.count.humans == count.humans &&
                   s_select.trial.count.bots == count.bots,
               "and they start it");
    everyone_picks(count.humans);
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "their profiles lead to the character page");
}

/** Back on character select in a Trial returns through its two screens to the list, over the main menu that lies under the pages of
 * the Trials and also with no page under it. */
static void check_trials_back(void) {
    for (int under = 0; under < 2; under++) {
        open_trial(TRIAL_ARENA, 2, true);
        s_depth = 0;
        if (under) {
            (void)UI_ScreenOpen(TRIALS_NEXT_MAIN);
        }
        (void)UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
        static const int way[] = {PLAYER_SELECT_OWNER, HEADCOUNT_SCREEN,
                                  TRIALS_OWNER_SUBMENU};
        for (size_t i = 0; i < sizeof way / sizeof way[0]; i++) {
            Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == way[i] && s_depth == 1 + under &&
                           s_blocks == 0,
                       "back leads through the players of the Trial to the list");
        }
    }
}

/** The first player chooses for a bot Player 2, whose seat, rack and side the match start keeps. */
static void check_trials_bot(void) {
    open_trial(TRIAL_ARENA, 2, true);
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->second_is_bot && s_select.packs == 1 && s_select.pack_shut(0),
               "a bot has the second seat, and a pack fighter is shut out of The Arena");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_ERR_INVALID && entry_of(0)->selectionState == 1,
               "a shut fighter is refused");
    (void)confirm_character(0, ROW_SECOND);
    Test_Check(entry_of(0)->selectionState == 3 && act_as(1, MWUI_ACT_BACK, 0, 0) == MOTECH_OK &&
                   entry_of(0)->selectionState == 1 && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "back from the choice for the bot is the own choice again");
    (void)confirm_character(0, ROW_SECOND);
    (void)confirm_character(1, ROW_SIXTH);
    Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[0], *bot = &g_gameSettings.playerSettings[1];
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && human->locked == 0 && !human->partner && bot->locked == 1 &&
                   Seat_IsTrialPartner(bot) && bot->name[0] != '\0' && shown(UI_SELECT_OWNER_EQUIPMENT)->second_is_bot,
               "the roster holds a human and a named bot, and both have a rack");
    (void)confirm_loadout(0);
    Test_Check(!Equip_PlayerIsChoosing(0) && act_as(1, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Equip_PlayerIsChoosing(0),
               "back from the rack of the bot is the own rack again");
    (void)confirm_loadout(0);
    (void)confirm_loadout(1);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_OPTIONS && g_gameSettings.controllerMode == 2,
               "the loadouts lead to the trial map of two players");

    static Preset preset;
    preset = (Preset){.opponents = {{4, 1, 1, 0}, {5, 2, 1, 0}}};
    for (int round = 0; round < 2; round++) {
        g_currentStagePreset = &preset;
        Stage_PlaceStageOpponents();
        int seated = 0;
        for (int i = 0; i < COM_SEAT_MAX; i++) {
            seated += g_gameSettings.playerSettings[i].enabled == 1;
        }
        Test_Check(seated == 4 && bot->enabled == 1 && bot->locked == 1 && bot->rank == 0 && bot->team == 1,
                   "each start seats the opponents anew and keeps the bot on the side of the human");
    }
    /* The partner takes the mean tier of the opponents, where a half rounds down and a drawn tier counts as the middle one. */
    static const struct {
        int opponents;
        u8 tiers[3];
        u8 partner;
    } scaled[] = {{2, {2, 2}, 2}, {2, {0, 0}, 0}, {2, {0, 1}, 0},    {3, {0, 0, 2}, 1},
                  {2, {3, 3}, 1}, {3, {0, 2, 2}, 1}, {3, {1, 2, 2}, 2}, {1, {2}, 2}};
    for (size_t row = 0; row < sizeof scaled / sizeof scaled[0]; row++) {
        preset = (Preset){0};
        for (int j = 0; j < scaled[row].opponents; j++) {
            preset.opponents[j][0] = (u8)(4 + j);
            preset.opponents[j][1] = scaled[row].tiers[j];
            preset.opponents[j][2] = 1;
        }
        g_currentStagePreset = &preset;
        Stage_PlaceStageOpponents();
        int seated = 0;
        for (int i = 0; i < COM_SEAT_MAX; i++) {
            seated += g_gameSettings.playerSettings[i].enabled == 1;
        }
        Test_Check(seated == 2 + scaled[row].opponents && bot->rank == 0 && bot->team == scaled[row].partner,
                   "the partner is as skilled as the typical opponent, never copied from the hardest");
    }
    SharedPlayer one = {.record = human}, two = {.record = bot, .computerControlled = 1};
    SharedPlayer other = {.record = &g_gameSettings.playerSettings[4], .computerControlled = 1};
    Test_Check(Player_IsTrialSide(&two) && !Player_IsTrialSide(&other), "a goal of the partner is one of the people, not of an opponent");
    Test_Check(!Player_AreRunMates(&one, &two), "outside a run the two are no run mates");
    g_gameSettings.controllerMode = 0;
    Test_Check(!Seat_IsTrialPartner(bot), "outside a Trial the bot is a bot as any");
    g_currentStagePreset = nullptr;

    open_trial(TRIAL_ARENA, 2, false);
    (void)confirm_character(0, ROW_FIRST);
    (void)confirm_character(1, ROW_FIRST);
    Test_Check(g_gameSettings.playerSettings[1].locked == 0 && !g_gameSettings.playerSettings[1].partner,
               "a human takes the seat back");
    Equip_EndSelection();
}

/** The Netherscape takes any fighter, and the last confirm starts the run on its map with no loadout page between. */
static void check_netherscape(void) {
    for (int players = 1; players <= 2; players++) {
        open_trial(TRIAL_NETHERSCAPE, players, true);
        Test_Check(s_picking == 1 && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
                   "the one human picks the player that keeps the run");
        Test_Check(g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH && Menu_PackShow(0) == TRIALS_SHOW_OPEN &&
                       (entry_of(1)->selectionState == 1) == (players == 2) && entry_of(2)->selectionState == 0,
                   "The Netherscape seats its players and shuts no fighter out");
        Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_OK, "a pack fighter enters");
        if (players == 2) {
            (void)confirm_character(1, ROW_FIRST);
        }
        Test_Check(s_runs == players && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG && s_blocks == 0,
                   "the last confirm starts the run and opens its map");
    }

    /* The campaign of a pack is played with its own fighters alone. */
    fresh_game();
    s_select.trial = (UI_SelectTrial){.campaign = {.pack = "fixture", .roster = TRIALS_ROSTER_PACK, .seats = 2}, .count = {1, 0}};
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_OK && shown(UI_SELECT_OWNER_CHARACTER)->seat[0].cell == UI_SELECT_ROSTER &&
                   !s_select.pack_shut(0) && !s_select.pack_hidden(0),
               "the page starts on the first fighter of the pack");
    Pack_Character *const body = (Pack_Character *)Pack_CastAt(0); /* the cast is a stand in that may change */
    body->boss = true;
    Test_Check(Menu_PackShow(0) == TRIALS_SHOW_HIDDEN, "a body for bosses alone is on no page, not even faded");
    body->boss = false;
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        Test_Check(!s_select.open[row], "no fighter of the cartridge is open");
    }
    s_select.trial.campaign.pack[0] = 'x'; /* "xixture" */
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->pack_hidden(0) && !s_select.pack_shut(0) && Menu_PackShow(0) == TRIALS_SHOW_HIDDEN,
               "the campaign of another pack hides the fighter");
    (void)act(MWUI_ACT_BACK, 0, 0);
    s_select.trial = (UI_SelectTrial){0};
}

/** Tells whether the page in force shows the three fighters of the whole cast in these ways. */
static bool cast_shows(TrialsShow scout, TrialsShow brute, TrialsShow rook) {
    (void)shown(UI_SELECT_OWNER_CHARACTER);
    return Menu_PackShow(CAST_FAKE_SCOUT) == scout && Menu_PackShow(CAST_FAKE_BRUTE) == brute && Menu_PackShow(CAST_FAKE_ROOK) == rook;
}

/** The Arena over two packs: everybody of them is faded, a locked one too, and nobody of them is taken. */
static void check_arena_roster(void) {
    open_trial(TRIAL_ARENA, 2, true);
    Test_Check(cast_shows(TRIALS_SHOW_FADED, TRIALS_SHOW_FADED, TRIALS_SHOW_FADED) && s_select.open[ROW_FIRST],
               "The Arena fades the fighters of every pack and takes the cartridge");
    for (int place = 0; place < CAST_FAKE_MOST; place++) {
        Test_Check(s_select.pack_shut(place) && !s_select.pack_hidden(place) &&
                       act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_PACK_CELL + place, 0) == MOTECH_ERR_INVALID,
                   "a faded fighter stands in its square and is refused");
    }
}

/** The Netherscape over two packs: everybody who is unlocked, of the cartridge and of both. */
static void check_netherscape_roster(void) {
    open_trial(TRIAL_NETHERSCAPE, 1, true);
    Test_Check(cast_shows(TRIALS_SHOW_OPEN, TRIALS_SHOW_HIDDEN, TRIALS_SHOW_OPEN) && s_select.open[ROW_FIRST],
               "The Netherscape shows the unlocked fighters of the cartridge and of every pack");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_PACK_CELL + CAST_FAKE_BRUTE, 0) == MOTECH_ERR_INVALID, "and refuses the locked one");
    CastFake_Lock(CAST_FAKE_BRUTE, false);
    Test_Check(cast_shows(TRIALS_SHOW_OPEN, TRIALS_SHOW_OPEN, TRIALS_SHOW_OPEN), "an unlock shows it at once");
}

/** The campaign of a pack beside another pack: its own fighters alone, also for a player whose fighter locks. */
static void check_campaign_roster(void) {
    fresh_game();
    s_select.trial = (UI_SelectTrial){.campaign = {.pack = "fixture", .roster = TRIALS_ROSTER_PACK, .seats = 2}, .count = {1, 0}};
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_OK && cast_shows(TRIALS_SHOW_OPEN, TRIALS_SHOW_OPEN, TRIALS_SHOW_HIDDEN) &&
                   entry_of(0)->number == PACK_CHARACTER_FIRST + CAST_FAKE_SCOUT,
               "the campaign of a pack shows its own fighters and hides those of another pack");
    CastFake_Lock(CAST_FAKE_SCOUT, true);
    Test_Check(cast_shows(TRIALS_SHOW_FADED, TRIALS_SHOW_OPEN, TRIALS_SHOW_HIDDEN) &&
                   entry_of(0)->number == PACK_CHARACTER_FIRST + CAST_FAKE_BRUTE,
               "a player whose fighter locks goes to another one of the pack, not to the cartridge");
    CastFake_Lock(CAST_FAKE_SCOUT, false);
    (void)act(MWUI_ACT_BACK, 0, 0);
    s_select.trial = (UI_SelectTrial){0};
}

/** Who stands on character select of each kind of Trial with two packs installed, one of whose fighters is locked at first. */
static void check_trial_rosters(void) {
    CastFake_Grow(CAST_FAKE_MOST);
    CastFake_Lock(CAST_FAKE_BRUTE, true);
    check_arena_roster();
    check_netherscape_roster();
    check_campaign_roster();
    CastFake_Grow(1);
}

/** The Trials pages open the character page with its state: the rows turn, confirm and lead on, and the play mode stays. */
static void check_trials_selection(void) {
    fresh_game();
    open_trial(TRIAL_ARENA, 2, false);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   g_gameSettings.controllerMode == 2,
               "The Arena with two players opens the character page");
    Test_Check(entry_of(0)->selectionState == 1 && entry_of(1)->selectionState == 1 && entry_of(2)->selectionState == 0,
               "both players choose and nobody else");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_SECOND, 0) == MOTECH_OK && stands_on(0, ROW_SECOND),
               "the cursor turns the character");
    Test_Check(act_as(1, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_SIXTH, 0) == MOTECH_OK && stands_on(0, ROW_SECOND) &&
                   stands_on(1, ROW_SIXTH),
               "the second player of a trial has an own cursor");
    (void)confirm_character(0, ROW_SECOND);
    (void)confirm_character(1, ROW_FIRST);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT, "the confirms lead to the loadouts");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   g_gameSettings.controllerMode == 2 && entry_of(1)->selectionState == 1,
               "back from the loadout stays in the two player trial");
    (void)confirm_character(0, ROW_FIRST);
    (void)confirm_character(1, ROW_FIRST);
    (void)confirm_loadout(0);
    (void)confirm_loadout(1);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_OPTIONS && s_blocks == 0, "the loadouts lead to the trial map of two players");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_QUIT &&
                   act(MWUI_ACT_ACTIVATE, TRIALS_ID_NO, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_OPTIONS,
               "back on the trial map asks, and NO stays on it");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && act(MWUI_ACT_ACTIVATE, TRIALS_ID_YES, 0) == MOTECH_OK &&
                   s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_NEXT_MAIN && s_blocks == 0,
               "YES leaves the trial map for the main menu");

    fresh_game();
    g_gameSettings.controllerMode = 1;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_OK && entry_of(0)->selectionState == 1 && entry_of(1)->selectionState == 0,
               "a one player trial seats one player on the character page");
    Test_Check(confirm_character(0, ROW_FIRST) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG && s_blocks == 0,
               "the confirm leads back to the catalog");
    TrialsCatalog catalog;
    for (int i = 0; i < 6; i++) {
        Defs_SetBitValue(g_localPlayerProfiles[0].levelFlags[0], i, 1);
    }
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.stage[6] == TRIAL_STAGE_PENDING &&
                   catalog.stage[7] < TRIAL_STAGE_PENDING,
               "the map opens the trial after the finished ones");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 7, 0) == MOTECH_ERR_INVALID &&
                   UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG,
               "a trial that is not open does not start");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 6, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG,
               "a first tap on a trial shows it on the map");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 6, 0) == MOTECH_OK && g_selectedLevelId == 6 &&
                   g_currentResultMode.kind == 1,
               "a trial starts on its level in its own match kind");

    fresh_game();
    g_gameSettings.controllerMode = 4;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_ERR_INVALID && s_depth == 0 && s_blocks == 0,
               "a mode that chooses no character opens nothing");
}

/** CONTINUE of a loaded player seats the character it played last and opens the map with no character page between. */
static void check_trials_continue(void) {
    fresh_game();
    g_gameSettings.controllerMode = 1;
    g_gameSettings.playerSettings[1].enabled = 1; /* the second player of a match before */
    g_localPlayerProfiles[0].player = 0; /* a player of the first pak */
    g_localPlayerProfiles[0].slot = 5;
    Test_Check(G_MenuContinueTrials() == MOTECH_OK && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG,
               "CONTINUE opens the map");
    Test_Check(g_gameSettings.controllerMode == 1 && g_gameSettings.playerSettings[0].enabled == 1 &&
                   g_gameSettings.playerSettings[0].locked == 0 && g_gameSettings.playerSettings[0].character == 5 &&
                   g_gameSettings.playerSettings[1].enabled == 0 && s_blocks == 0,
               "the player sits alone, with the character of the profile");
    /* A starter is open to a profile that never earned it. */
    fresh_game();
    g_gameSettings.controllerMode = 1;
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].slot = ROW_SECOND;
    Test_Check(G_MenuContinueTrials() == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG &&
                   g_gameSettings.playerSettings[0].character == ROW_SECOND,
               "the Mantid Drone goes on with its trials");
    static const u8 refused[] = {2, 12, 19, 200}; /* one still locked, a boss, and two that are no character */
    for (size_t i = 0; i < sizeof refused; i++) {
        fresh_game();
        g_gameSettings.controllerMode = 1;
        s_unlocked[12] = true;
        g_localPlayerProfiles[0].player = 0;
        g_localPlayerProfiles[0].slot = refused[i];
        Test_Check(G_MenuContinueTrials() == MOTECH_ERR_INVALID && s_depth == 0, "a character that plays no trial opens nothing");
    }
}

/** CONTINUE of two players seats both as they played last, with the racks the loadout page starts from, and opens the map for two. A
 * guest or a bot beside the first player gets a character that is open. */
static void check_pair_continue(void) {
    enum { SAVED, GUEST, BOT, PARTNERS };
    for (int partner = SAVED; partner < PARTNERS; partner++) {
        fresh_game();
        g_gameSettings.controllerMode = 2;
        g_gameSettings.playerSettings[2].enabled = 1; /* a player of a match before */
        s_select.trial.count = (Headcount){partner == BOT ? 1 : 2, partner == BOT};
        g_localPlayerProfiles[0].player = 0;
        g_localPlayerProfiles[0].slot = 5;
        if (partner == SAVED) {
            g_localPlayerProfiles[1].player = 0;
            g_localPlayerProfiles[1].slot = 7;
        }
        Test_Check(G_MenuContinueTrials() == MOTECH_OK && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_OPTIONS,
                   "CONTINUE opens the map for two");
        const Shared_PlayerSettingsRecord *first = &g_gameSettings.playerSettings[0], *second = &g_gameSettings.playerSettings[1];
        Test_Check(g_gameSettings.controllerMode == 2 && first->enabled == 1 && first->locked == 0 && first->character == 5 &&
                       second->enabled == 1 && second->locked == (partner == BOT) && (second->partner != 0) == (partner == BOT) &&
                       g_gameSettings.playerSettings[2].enabled == 0,
                   "both sit, and nobody else");
        Test_Check(partner == SAVED ? second->character == 7 : second->character >= 0, "the partner has its character or an open one");
        Test_Check(g_equipmentAndResultsScreen == nullptr && s_blocks == 0, "no page is built for it");
        for (int player = 0; player < 2; player++) {
            int weapons = 0;
            for (int weapon = 0; weapon < 22; weapon++) {
                weapons += g_gameSettings.playerSettings[player].weapons[weapon];
            }
            Test_Check(weapons > 1, "each carries a rack");
        }
    }
    s_select.trial = (UI_SelectTrial){0};
}

/** CONTINUE on screen 9, pressed through its own handler, opens the map and never the character page. */
static void check_new_game_continue(void) {
    fresh_game();
    g_gameSettings.controllerMode = 1;
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].slot = 5;
    (void)UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
    Test_Check(act(MWUI_ACT_ACTIVATE, TITLE_ID_NEW_CONTINUE, 0) == MOTECH_OK && s_depth == 1 &&
                   UI_ScreenTop(UI_LAYER_MENU) == TRIALS_OWNER_CATALOG,
               "CONTINUE on screen 9 routes to the map");
    Test_Check(g_gameSettings.playerSettings[0].character == 5 && s_blocks == 0,
               "with the character of the profile and no character page built");
    (void)UI_ScreenClose(TRIALS_OWNER_CATALOG);
    static const MwuiActionKind leaves[] = {MWUI_ACT_ACTIVATE, MWUI_ACT_BACK};
    for (size_t i = 0; i < sizeof leaves / sizeof leaves[0]; i++) {
        (void)UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
        Test_Check(act(leaves[i], TITLE_ID_NEW_BACK, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == TRIALS_NEXT_MAIN,
                   "GO BACK on screen 9 leads to the main menu");
        (void)UI_ScreenClose(TRIALS_NEXT_MAIN);
    }
}

/** Back on the first loadout returns to the character page, and a world without the character refuses the confirm. The arena
 * page a finished match returns to has no page under it, and still leads back. */
static void check_way_back(void) {
    fresh_game();
    s_match.count = (Headcount){1, 1};
    (void)UI_ScreenOpen(MATCH_SCREEN_MODE);
    static const int way[] = {PLAYER_SELECT_OWNER, HEADCOUNT_SCREEN,
                              MATCH_SCREEN_MULTIPLAYER, TRIALS_NEXT_MAIN};
    for (size_t i = 0; i < sizeof way / sizeof way[0]; i++) {
        Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == way[i] && s_blocks == 0,
                   "back from the mode page after a match leads through its players to the main menu");
    }
    open_characters(1);
    (void)confirm_character(0, ROW_FIRST);
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER &&
                   g_equipmentAndResultsScreen == nullptr && entry_of(0)->selectionState == 1 && s_blocks == 1,
               "back on the loadout page opens the character page again");
    s_world_empty = true;
    Test_Check(confirm_character(0, ROW_FIRST) == MOTECH_ERR_NOT_FOUND &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER && g_equipmentAndResultsScreen == nullptr,
               "a character the world lacks is reported and the page stays");
    s_world_empty = false;
}

/** A character with its own weapons confirms them as they are. */
static void check_fixed_loadout(void) {
    open_characters(1);
    s_unlocked[14] = true;
    (void)act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_FIXED, 0);
    Test_Check(stands_on(0, ROW_FIXED), "an unlocked character takes the cursor");
    (void)confirm_character(0, ROW_FIXED);
    const UI_SelectLoadout *rack = &shown(UI_SELECT_OWNER_EQUIPMENT)->loadout[0];
    Test_Check(g_equipmentAndResultsScreen->panels[0].mode == EQUIP_MODE_FIXED && rack->fixed && strcmp(rack->item, "BOOMERANG") == 0 &&
                   rack->column == UI_SELECT_EQUIP_COLUMNS,
               "a fixed loadout names its weapon and starts on OK");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT, 0) == MOTECH_OK && Equip_PlayerIsChoosing(0), "DEFAULT leaves a fixed kit");
    (void)confirm_loadout(0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS && g_gameSettings.playerSettings[0].weapons[13] == 1 &&
                   g_gameSettings.playerSettings[0].loadout[13] == 6,
               "a fixed loadout goes into the match unchanged");
}

/** What a fighter with a fixed kit shows on the loadout page, by its roster row: the name of the weapon and its turning model. */
static const struct {
    const char *name;
    int model;
} k_kits[UI_SELECT_ROSTER] = {[ROW_FIXED] = {"SHOTGUN", 5003}, [ROW_RAPTOR] = {"RAPTOR CLAW", 5008}, [ROW_MITES] = {"MITE BITE", 5010}};

/**
 * Seats people on the character page, one of them on a fighter and the others on the first one, and accepts them all.
 * @param players The people.
 * @param seat The one with the fighter.
 * @param row The roster row of the fighter.
 */
static void seat_fighter(int players, int seat, int row) {
    open_characters(players);
    memset(s_unlocked, true, sizeof s_unlocked);
    for (int player = 0; player < players; player++) {
        const int own = player == seat ? row : ROW_FIRST;
        Test_Check(act_as(player, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + own, 0) == MOTECH_OK && stands_on(player, own),
                   "a cursor takes every fighter of the cartridge");
        if (confirm_character(player, own) != MOTECH_OK) {
            (void)fprintf(stderr, "%d players, player %d with character %d\n", players, seat + 1, (int)Fighter_OfCell(row));
            Test_Check(false, "every fighter of the cartridge is accepted");
        }
    }
}

/** With the weapon slots of the cartridge, every fighter leads from every seat to the loadout page and on to the options. */
static void check_roster_in_every_seat(void) {
    s_cartridge = true;
    for (int players = 1; players <= UI_SELECT_PLAYERS; players *= 2) {
        for (int at = 0; at < players * UI_SELECT_ROSTER; at++) {
            const int seat = at / UI_SELECT_ROSTER, row = at % UI_SELECT_ROSTER;
            s_badge = 0;
            seat_fighter(players, seat, row);
            const UI_SelectLoadout *rack = &shown(UI_SELECT_OWNER_EQUIPMENT)->loadout[seat];
            Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && rack->seated && rack->choosing,
                       "the last fighter accepted opens the loadout page");
            Test_Check(rack->fixed == (k_kits[row].name != nullptr) && (!rack->fixed || strcmp(rack->item, k_kits[row].name) == 0),
                       "and a fixed kit names the weapon of its fighter");
            Test_Check(!rack->fixed || seat != players - 1 || s_badge == k_kits[row].model, "with its turning model");
            for (int player = 0; player < players; player++) {
                (void)confirm_loadout(player);
            }
            Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS, "and the last rack accepted opens the options");
        }
    }
    s_cartridge = false;
}

/** A fixed kit of a fighter who carries weapons and has the war hammer alone is refused. */
static void check_empty_kit(void) {
    s_one_weapon = 0;
    open_characters(1);
    s_unlocked[14] = true;
    (void)act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_FIXED, 0);
    Test_Check(confirm_character(0, ROW_FIXED) == MOTECH_ERR_NOT_FOUND && g_equipmentAndResultsScreen == nullptr,
               "a fixed kit with no weapon of its own is refused");
    s_one_weapon = -1;
}

/** A character page with no selection behind it refuses its rows and still closes. */
static void check_no_selection(void) {
    s_depth = 0;
    Test_Check(g_characterSelectionMenu == nullptr, "no selection is open");
    (void)UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
    Test_Check(Menu_ConfirmPlayerCharacter(0) == MOTECH_ERR_INVALID && Menu_ChoosePlayerCharacter(0, 0) == MOTECH_ERR_INVALID &&
                   Menu_StepPlayerCostume(0, 1) == MOTECH_ERR_INVALID && Menu_ReopenPlayerCharacter(0) == MOTECH_ERR_NOT_FOUND,
               "nothing turns or confirms without a selection");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS, "the page still closes");
}

/** A rack takes no more items than it has columns, and a slot, column or value outside the rack changes nothing. */
static void check_rack_edges(void) {
    static EquipmentScreen screen;
    memset(&screen, 0, sizeof screen);
    fresh_game();
    g_equipmentAndResultsScreen = &screen;
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[0];
    memset(record->weapons, 1, sizeof record->weapons);
    record->enabled = 1;

    screen.panels[0].mode = EQUIP_MODE_FREE;
    screen.panels[1].state = 77;
    screen.panels[0].item = &screen;
    Equip_LoadEquipmentSelections(0);
    const EquipmentPanel *panel = &screen.panels[0];
    Test_Check(panel->values[0] == 0 && panel->values[1] == 0 && panel->values[2] == 1 && panel->values[3] == 0 &&
                   panel->values[4] == 1 && panel->values[5] == 0 && panel->item == &screen && panel->mode == EQUIP_MODE_FREE &&
                   screen.panels[1].state == 77,
               "a character that owns every weapon fills the five guns and leaves the melee weapon");

    screen.panels[0].mode = 1;
    Equip_LoadEquipmentSelections(0);
    Test_Check(panel->values[0] == 0 && panel->values[1] == 0 && panel->values[2] == 0 && panel->mode == 1,
               "the three column rack takes one item of each group");
    Equip_LoadEquipmentSelections(-1);
    Equip_LoadEquipmentSelections(4);

    screen.panels[0].mode = EQUIP_MODE_FREE;
    s_badge = -5;
    Equip_SelectEquipmentColumn(0, EQUIP_ITEM_COLUMNS + 1);
    Equip_SelectEquipmentColumn(0, -1);
    Equip_SelectEquipmentColumn(4, 0);
    Equip_CycleEquipmentChoice(4, 1);
    Test_Check(panel->selection == 0 && s_badge == -5, "a column or a player outside the rack is refused");
    Equip_ShowEquipChoice(0, EQUIP_FIRST_GUN, 99);
    Test_Check(s_badge == 0, "a choice outside its table shows no badge");
    s_badge = -5;
    Equip_SelectEquipmentColumn(0, EQUIP_ITEM_COLUMNS);
    Test_Check(panel->selection == EQUIP_ITEM_COLUMNS && s_badge == 0 && Equip_PackWeaponShown(0) == -1, "OK shows no weapon");

    screen.panels[0].selection = 9;
    Equip_CycleEquipmentChoice(0, 1);
    screen.panels[0].selection = 3;
    screen.panels[0].values[3] = INT32_MAX;
    screen.panels[0].values[4] = 1;
    Equip_CycleEquipmentChoice(0, 0);
    Test_Check(panel->values[3] >= 0 && panel->values[3] < 8 && panel->values[3] != 1,
               "a damaged choice and a step of none still land on a free entry");
    Equip_CycleEquipmentChoice(0, INT32_MIN);
    Test_Check(panel->values[3] >= 0 && panel->values[3] < 8, "a large step turns back by one");

    screen.panels[0].values[1] = -1;
    screen.panels[0].values[2] = 99;
    screen.panels[0].values[3] = 0;
    screen.panels[0].values[4] = 8;
    screen.panels[0].values[5] = 3;
    Equip_ApplySelectedPlayerLoadouts();
    int owned = 0;
    for (size_t i = 0; i < sizeof record->weapons; i++) {
        owned += record->weapons[i];
    }
    Test_Check(owned == 2 && record->weapons[0] == 1 && record->weapons[g_loadoutWeaponItems[0].kind] == 1,
               "a column value outside its table adds no weapon");
    g_equipmentAndResultsScreen = nullptr;
    Equip_ApplySelectedPlayerLoadouts();
    Equip_SelectEquipmentColumn(0, 0);
}

/** The loadout page arms two main guns, two weapons and one heavy weapon. A drawn rack takes any items on the same keys. */
static void check_arm_rack(void) {
    static const u8 levels[EQUIP_ITEM_COLUMNS] = {0, 1, 2, 5, 6, 4};
    static const s32 page[EQUIP_ITEM_COLUMNS] = {0, 3, 0, 7, 1, 2};
    static const s32 drawn[EQUIP_GUN_COLUMNS] = {14, 4, 11, 12, 3};
    const s32 page_kinds[EQUIP_ITEM_COLUMNS] = {WEAPON_MELEE_WARHAMMER, g_loadoutColumnOneItems[3].kind,
                                                g_loadoutColumnOneItems[0].kind, g_loadoutWeaponItems[7].kind,
                                                g_loadoutWeaponItems[1].kind, g_loadoutColumnFourItems[2].kind};
    const s32 drawn_kinds[EQUIP_GUN_COLUMNS] = {g_loadoutColumnFourItems[2].kind, g_loadoutWeaponItems[0].kind,
                                                 g_loadoutWeaponItems[7].kind, g_loadoutColumnFourItems[0].kind,
                                                 g_loadoutColumnOneItems[3].kind};
    Shared_PlayerSettingsRecord by_page = {0};
    Shared_PlayerSettingsRecord by_draw = {0};
    by_page.drawnRack = 1;
    Equip_ArmRecord(&by_page, page);
    Equip_ArmDrawn(&by_draw, drawn);
    Test_Check(by_page.drawnRack == 0 && by_draw.drawnRack == 1, "only a drawn rack is marked as drawn");
    int owned = 0;
    for (size_t i = 0; i < sizeof by_page.weapons; i++) {
        owned += by_page.weapons[i] + by_draw.weapons[i];
    }
    Test_Check(owned == 2 * EQUIP_ITEM_COLUMNS && by_page.weapons[0] == 1 && by_draw.weapons[0] == 1,
               "five weapons beside the first one");
    for (int i = 0; i < EQUIP_ITEM_COLUMNS; i++) {
        Test_Check(by_page.weapons[page_kinds[i]] == 1 && by_page.loadout[page_kinds[i]] == levels[i],
                   "a column of the page arms its own table");
    }
    for (int i = 0; i < EQUIP_GUN_COLUMNS; i++) {
        Test_Check(by_draw.weapons[drawn_kinds[i]] == 1 && by_draw.loadout[drawn_kinds[i]] == levels[EQUIP_FIRST_GUN + i],
                   "a drawn item takes the key it was drawn for");
    }

    static const s32 outside[EQUIP_GUN_COLUMNS] = {-1, EQUIP_ITEMS, INT32_MAX, INT32_MIN, 5};
    Equip_ArmDrawn(&by_draw, outside);
    owned = 0;
    for (size_t i = 0; i < sizeof by_draw.weapons; i++) {
        owned += by_draw.weapons[i];
    }
    Test_Check(owned == 2 && by_draw.weapons[g_loadoutWeaponItems[1].kind] == 1, "a place outside the page adds no weapon");
}

/** A full table seats no further player, and no computer player takes the first seat. */
static void check_full_table(void) {
    fresh_game();
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].character = 3;
    }
    Join_RandomizeJoinRequestEntries(3, 0);
    Join_SeatJoinRequests();
    static u8 request[4] = {1, 0, 2, 0};
    Test_Check(Random_AddStageOpponent(request) == -1 && g_gameSettings.playerSettings[0].character == 3 &&
                   !g_gameSettings.playerSettings[0].locked,
               "a full table seats nobody");

    fresh_game();
    g_gameSettings.playerSettings[0].enabled = g_gameSettings.playerSettings[1].enabled = 1;
    g_gameSettings.playerSettings[0].character = g_gameSettings.playerSettings[1].character = 3;
    static Preset preset;
    for (int i = 0; i < 7; i++) {
        preset.opponents[i][0] = 1;
    }
    g_currentStagePreset = &preset;
    Stage_PlaceStageOpponents();
    int bots = 0;
    for (int i = 2; i < COM_SEAT_MAX; i++) {
        bots += g_gameSettings.playerSettings[i].enabled && g_gameSettings.playerSettings[i].locked;
    }
    Test_Check(bots == 6 && !g_gameSettings.playerSettings[0].locked && !g_gameSettings.playerSettings[1].locked &&
                   g_gameSettings.playerSettings[0].character == 3,
               "seven opponents beside two players take the six free seats of the cartridge and no others");
    g_currentStagePreset = nullptr;
    Stage_PlaceStageOpponents();
    Join_ResetJoinRequestEntries();
}

/** Indices outside the tables are refused, and a replacement that holds the searched text ends. */
static void check_table_edges(void) {
    Test_Check(ScenarioSetup_ResolveArenaFromSelection(0, 5) == 0 && ScenarioSetup_ResolveArenaFromSelection(0, -1) == 0 &&
                   ScenarioSetup_ResolveArenaFromSelection(4, 1) == 0 && ScenarioSetup_ResolveArenaFromSelection(3, INT32_MAX) == 0,
               "an entry outside an arena list names no arena");
    Test_Check(Join_GetJoinRankThreshold(JOIN_REQUESTS + 1, 0) == 0 && Join_GetJoinRankThreshold(1, 5) == 0 &&
                   Join_GetJoinRankThreshold(1, -1) == 0 && Join_FindJoinModelIndex(3, 0) == 0,
               "a budget or tier outside the table is none");
    Join_ResetJoinRequestEntries();
    Join_RandomizeJoinRequestEntries(JOIN_REQUESTS + 1, 0);
    Join_RandomizeJoinRequestEntries(1, 5);
    Test_Check(Join_CountUsedSlots() == 0, "more requests or a higher level than there are deal nothing");
    Test_Check(Join_SeatBot(0, 0, 3, 0) == MOTECH_ERR_INVALID && Join_SeatBot(0, 0, -1, 0) == MOTECH_ERR_INVALID &&
                   Join_SeatBot(JOIN_REQUESTS, 0, 0, 0) == MOTECH_ERR_INVALID && Join_SeatBot(0, -1, 0, 0) == MOTECH_ERR_INVALID &&
                   Join_SeatBot(0, 0, 0, 3) == MOTECH_ERR_INVALID && Join_SeatBot(0, 0, 0, -1) == MOTECH_ERR_INVALID &&
                   Join_CountUsedSlots() == 0,
               "a bot with no such tier, seat, character or skin is refused");

    char text[200] = "a.b.a";
    char find[] = "a";
    char twice[] = "aa";
    Random_ReplaceTextOccurrences(text, find, twice);
    Test_Check(strcmp(text, "aa.b.aa") == 0, "each occurrence is replaced once");
}

/** Medals are listed for a seated player alone. */
static void check_medals(void) {
    s32 awarded[2] = {7, 7};
    fresh_game();
    Frontend_AwardMatchAchievements(IN_PLAYERS, awarded);
    Test_Check(awarded[0] == -1 && awarded[1] == -1, "a slot with no profile earns nothing");
    Frontend_AwardMatchAchievements(-1, awarded);
    Frontend_AwardMatchAchievements(0, nullptr);
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].total = 5;
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == 39 && awarded[1] == -1, "a seated player earns the medal of the total");
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1, "a medal is given once");

    /* The medal for a player whom all the others left behind: three other people at least, whatever the bots did. */
    for (int people = 2; people <= IN_PLAYERS; people++) {
        fresh_game();
        g_gameSettings.players = 20;
        for (int i = 0; i < COM_SEAT_MAX; i++) {
            g_gameSettings.playerSettings[i].enabled = 1;
            g_gameSettings.playerSettings[i].locked = i >= people;
            g_gameSettings.playerSettings[i].score = i == people - 1 || i >= people ? 1 : 12;
        }
        Frontend_AwardMatchAchievements(people - 1, awarded);
        Test_Check((awarded[0] == 40) == (people >= 4), "it takes a match of four people or more");
        fresh_game();
        g_gameSettings.players = 20;
        for (int i = 0; i < people; i++) {
            g_gameSettings.playerSettings[i].enabled = 1;
            g_gameSettings.playerSettings[i].score = i == 0 || i == people - 1 ? 1 : 12;
        }
        Frontend_AwardMatchAchievements(0, awarded);
        Test_Check(awarded[0] != 40, "and nobody else may be as far behind");
    }
    fresh_game();
}

/** A pack character is chosen, named under the grid and seated as a look on the base body. A trial offers none. */
static void check_pack_character(void) {
    const int number = PACK_CHARACTER_FIRST;
    const char *title = Pack_CastByNumber(number)->title;

    open_characters(1);
    const UI_SelectState *state = shown(UI_SELECT_OWNER_CHARACTER);
    Test_Check(state->packs == (int)Pack_CastCount() && state->named == -1 && !state->pack_hidden(0),
               "the page holds the cast and names nobody yet");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_OK && entry_of(0)->number == number,
               "the cursor chooses the pack character it stands on");
    state = shown(UI_SELECT_OWNER_CHARACTER);
    Test_Check(state->seat[0].cell == UI_SELECT_ROSTER && state->seat[0].costumes == 1 && state->named == 0 &&
                   strcmp(state->named_title, title) == 0,
               "it has one costume and its title stands under the grid");
    Test_Check(strcmp(state->seat[0].name, title) == 0, "and names the bay");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK &&
                   shown(UI_SELECT_OWNER_CHARACTER)->named == -1,
               "a move off the portraits takes the title away");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_OK, "accept takes it");
    Test_Check(bots_ready() == MOTECH_OK, "every bot is ready");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT &&
                   g_gameSettings.playerSettings[0].character == FIGHTER_BODY_CHARACTER &&
                   Fighter_Number(&g_gameSettings.playerSettings[0]) == number,
               "the confirmed pack character is a look on the base body");
    Equip_EndSelection();

    open_characters(1);
    g_gameSettings.controllerMode = 1;
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->packs == 1 && s_select.pack_shut(0) &&
                   act(MWUI_ACT_FOCUS, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_ERR_INVALID &&
                   entry_of(0)->number < PACK_CHARACTER_FIRST,
               "a one player trial of The Arena shows a pack character and refuses it");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");

    Test_Check(Join_SeatBot(0, number, 1, 0) == MOTECH_OK && strncmp(g_joinRequestEntries[0].name, title, sizeof g_joinRequestEntries[0].name - 1) == 0 &&
                   g_joinRequestEntries[0].variant == 1,
               "a pack bot has as much of its title as a name holds, on every level");
}

/** The bay of a seated player names the character: of the cartridge by its roster name, and no one on the question mark. */
static void check_seat_names(void) {
    open_characters(1);
    memset(s_unlocked, true, sizeof s_unlocked);
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + ROW_SIXTH, 0) == MOTECH_OK, "the cursor moves");
    const UI_SelectState *state = shown(UI_SELECT_OWNER_CHARACTER);
    Test_Check(strcmp(state->seat[0].name, "ADON") == 0 && state->seat[SELECT_CORNERS].name[0] == '\0',
               "the bay names the character and a free seat none");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK &&
                   strcmp(shown(UI_SELECT_OWNER_CHARACTER)->seat[0].name, "RANDOM") == 0,
               "the question mark names no fighter");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
}

/** The wheel and the arrows turn the ring of one pack column after the three of the grid, and choose nobody. A
 * locked character leaves its square to the pack character, whose column is gone then. */
static void check_ring_turns(void) {
    open_characters(1);
    (void)shown(UI_SELECT_OWNER_CHARACTER);
    s_select.ring = (UI_SelectRing){0};
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_RING_PREV, 0) == MOTECH_OK && s_select.ring.turn == 2,
               "with characters locked the ring is the grid alone");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    open_characters(1);
    memset(s_unlocked, true, sizeof s_unlocked);
    (void)shown(UI_SELECT_OWNER_CHARACTER);
    const s32 number = entry_of(0)->number;
    s_select.ring = (UI_SelectRing){0};
    Test_Check(act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_CELL, -1) == MOTECH_OK && s_select.ring.turn == 1 &&
                   act(MWUI_ACT_ADJUST, UI_SELECT_ID_PACK_CELL, 1) == MOTECH_OK && s_select.ring.turn == 0 &&
                   act(MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_RANDOM, 1) == MOTECH_OK && s_select.ring.turn == 3,
               "the wheel turns one column and wraps both ways");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_RING_NEXT, 0) == MOTECH_OK && s_select.ring.turn == 0 &&
                   act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_RING_PREV, 0) == MOTECH_OK && s_select.ring.turn == 3,
               "so do the arrows");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_RING_NEXT, 0) == MOTECH_OK && s_select.ring.turn == 3,
               "a pointer over an arrow turns nothing");
    Test_Check(entry_of(0)->number == number && entry_of(0)->selectionState == 1, "no turn chooses a character");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    s_select.ring.seen[0] = UI_SELECT_ID_PACK_CELL;
    open_characters(1);
    Test_Check(s_select.ring.turn == 0 && s_select.ring.seen[0] == 0, "a new visit starts the ring anew");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
}

/** Presses the strap of a side and gives the category the page shows then. */
static SelectCategory press_strap(int seat, int side) {
    Test_Check(act_as(seat, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CATEGORY + side, 0) == MOTECH_OK, "the strap takes a press");
    return shown(UI_SELECT_OWNER_CHARACTER)->category;
}

/** Counts the characters of the cartridge the page shows. */
static int roster_shown(void) {
    int count = 0;
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        count += s_select.open[row];
    }
    return count;
}

/** Opens the page for two people and two bots who may be everybody. */
static void open_everybody(void) {
    open_characters(2);
    memset(s_unlocked, true, sizeof s_unlocked);
    s_cartridge = true;
}

/** Each press of a strap shows the next category with its own fighters alone and takes the cursors along that would have no square. */
static void check_category_turns(void) {
    open_everybody();
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->category == SELECT_CATEGORY_ALL && roster_shown() == UI_SELECT_ROSTER && !s_select.pack_hidden(0),
               "the page opens on everybody");
    const s32 people[2] = {entry_of(0)->number, entry_of(1)->number}, bots[2] = {entry_of(2)->number, entry_of(3)->number};
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CATEGORY, 0) == MOTECH_OK && act(MWUI_ACT_ADJUST, UI_SELECT_ID_CATEGORY, 1) == MOTECH_OK &&
                   shown(UI_SELECT_OWNER_CHARACTER)->category == SELECT_CATEGORY_ALL && s_select.ring.turn == 0,
               "a pointer or a wheel over the strap turns nothing");

    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_RAGE_WARS && roster_shown() == UI_SELECT_ROSTER && s_select.pack_hidden(0),
               "RAGE WARS has the seventeen of the cartridge alone");
    Test_Check(entry_of(0)->number == people[0] && entry_of(1)->number == people[1], "and a cursor on one of them stays");

    Test_Check(press_strap(1, 1) == SELECT_CATEGORY_MELEE_ONLY && roster_shown() == 2 && s_select.open[ROW_RAPTOR] && s_select.open[ROW_MITES] &&
                   s_select.pack_hidden(0),
               "MELEE ONLY has the Raptor and the Mites, and no pack character, whose base body has guns");
    Test_Check(stands_on(0, ROW_RAPTOR) && stands_on(1, ROW_RAPTOR) && s_select.seat[0].cell == ROW_RAPTOR, "every cursor stands on one of them");
    Test_Check(entry_of(2)->number == bots[0] && entry_of(3)->number == bots[1], "a bot nobody chooses for yet stays who it is");

    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_MODS && roster_shown() == 0 && !s_select.pack_hidden(0), "MODS has the pack characters alone");
    Test_Check(entry_of(0)->number == PACK_CHARACTER_FIRST && entry_of(1)->number == PACK_CHARACTER_FIRST && s_select.named == 0,
               "and names the one the cursors went to");

    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_ALL && roster_shown() == UI_SELECT_ROSTER && entry_of(0)->number == PACK_CHARACTER_FIRST,
               "after the last one comes everybody, and a cursor keeps its fighter");
    (void)press_strap(0, 0);
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    open_characters(1);
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->category == SELECT_CATEGORY_ALL, "a new visit starts on everybody again");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    s_cartridge = false;
}

/** A category nobody may be chosen in is passed over, and one that loses its last fighter gives way to everybody. */
static void check_category_skips(void) {
    Pack_Character *const mod = (Pack_Character *)Pack_CastAt(0); /* the cast is a stand in that may change */
    open_everybody();
    mod->boss = true;
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_RAGE_WARS && press_strap(0, 0) == SELECT_CATEGORY_MELEE_ONLY &&
                   press_strap(0, 0) == SELECT_CATEGORY_ALL,
               "without a pack character there is no MODS");
    mod->boss = false;
    s_unlocked[Fighter_OfCell(ROW_RAPTOR)] = false;
    (void)press_strap(0, 0);
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_MELEE_ONLY && roster_shown() == 1 && stands_on(0, ROW_MITES), "a locked fighter is in no category");
    (void)press_strap(0, 0);
    (void)press_strap(0, 0);
    s_cartridge = false;
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_RAGE_WARS && press_strap(0, 0) == SELECT_CATEGORY_MODS, "with a gun for everybody there is no MELEE ONLY");
    mod->boss = true;
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->category == SELECT_CATEGORY_ALL && stands_on(0, ROW_FIRST) && roster_shown() == UI_SELECT_ROSTER - 1,
               "MODS whose last fighter goes gives way to everybody");
    mod->boss = false;
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");

    /* A one player trial of The Arena fades the pack characters, which nobody may choose there. */
    open_everybody();
    g_gameSettings.controllerMode = 1;
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->pack_shut(0) && !s_select.pack_hidden(0), "everybody has the faded ones too");
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_RAGE_WARS && press_strap(0, 0) == SELECT_CATEGORY_MELEE_ONLY &&
                   press_strap(0, 0) == SELECT_CATEGORY_ALL,
               "but they fill no category");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    s_cartridge = false;
}

/** The question mark draws from the category on show, also when the strap turns under it. */
static void check_category_random(void) {
    bool drawn[2] = {false, false};
    open_everybody();
    (void)press_strap(0, 0);
    (void)press_strap(0, 0);
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK, "the cursor goes to the question mark");
    for (int i = 0; i < 2 * UI_SELECT_ROSTER; i++) {
        Menu_RandomizeCharacterPreview(0);
        Test_Check(stands_on(0, ROW_RAPTOR) || stands_on(0, ROW_MITES), "which draws a melee fighter");
        drawn[stands_on(0, ROW_MITES)] = true;
    }
    Test_Check(drawn[0] && drawn[1], "each of them in turn");
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_MODS && entry_of(0)->number == PACK_CHARACTER_FIRST &&
                   s_select.cursor[0] == UI_SELECT_ID_CHARACTER_RANDOM && strcmp(s_select.seat[0].name, "RANDOM") == 0,
               "the cursor stays there and the draw goes on in the next category");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_RANDOM, 0) == MOTECH_OK && entry_of(0)->selectionState == 3 &&
                   entry_of(0)->number == PACK_CHARACTER_FIRST,
               "and a press locks one of it");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "back leaves the page");
    s_cartridge = false;
}

/** A fighter who is ready or past the choice of its character stays when the category has it not, and moves once its cursor is back on
 * the grid. */
static void check_category_keeps(void) {
    open_everybody();
    ProfileStorage()[PROFILE_COSTUMES] = 2; /* so the first character asks for a skin */
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + ROW_FIRST, 0) == MOTECH_OK && Menu_FighterStep(0) == SELECT_STEP_SKIN, "the skin comes next");
    (void)press_strap(0, 0);
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_MELEE_ONLY && stands_on(0, ROW_FIRST) && Menu_FighterStep(0) == SELECT_STEP_SKIN,
               "a fighter who chooses its skin stays");
    Test_Check(act(MWUI_ACT_ACTIVATE, selector(0), 0) == MOTECH_OK && entry_of(0)->selectionState == 3, "and gets ready");
    Test_Check(press_strap(0, 0) == SELECT_CATEGORY_MODS && stands_on(0, ROW_FIRST) && entry_of(0)->selectionState == 3 &&
                   shown(UI_SELECT_OWNER_CHARACTER)->seat[0].cell == ROW_FIRST,
               "its player may still press the strap, and it stays ready");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Menu_FighterStep(0) == SELECT_STEP_FIGHTER, "back leads to the grid");
    Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->seat[0].cell == UI_SELECT_ROSTER, "where the cursor stands on a fighter of the category");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    s_cartridge = false;
}

/** An action from a seat the page has not, or on an id it has not, is refused and turns nothing. */
static void check_hostile_actions(void) {
    static const int seats[] = {-2, UI_SELECT_SEATS, INT32_MAX, INT32_MIN};
    static const MwuiActionKind kinds[] = {MWUI_ACT_FOCUS, MWUI_ACT_ACTIVATE, MWUI_ACT_ADJUST, MWUI_ACT_BACK};
    const int blocks = s_blocks;
    open_characters(2);
    const s32 number = entry_of(0)->number;
    for (size_t s = 0; s < sizeof seats / sizeof seats[0]; s++) {
        for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; k++) {
            Test_Check(act_as(seats[s], kinds[k], UI_SELECT_ID_CHARACTER_CELL + ROW_SIXTH, 1) == MOTECH_ERR_INVALID,
                       "a seat outside the eight is refused on the character page");
        }
    }
    Test_Check(act(MWUI_ACT_ACTIVATE, -1, 0) == MOTECH_ERR_NOT_FOUND && act(MWUI_ACT_ACTIVATE, INT32_MAX, 0) == MOTECH_ERR_NOT_FOUND &&
                   entry_of(0)->number == number && entry_of(0)->selectionState == 1,
               "an id the character page has not is refused");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, nullptr) == MOTECH_ERR_INVALID, "a missing action is refused");

    Test_Check(act_as(SELECT_NOBODY, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "a pad with nobody to choose for does nothing");
    (void)confirm_character(0, ROW_FIRST);
    (void)confirm_character(1, ROW_SECOND);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT, "the confirms lead to the loadouts");
    const int column = g_equipmentAndResultsScreen->panels[0].selection;
    for (size_t s = 0; s < sizeof seats / sizeof seats[0]; s++) {
        for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; k++) {
            Test_Check(act_as(seats[s], kinds[k], UI_SelectEquipRow(0, 0), 1) == MOTECH_ERR_INVALID,
                       "a seat outside the eight is refused on the loadout page");
        }
    }
    Test_Check(act(MWUI_ACT_ACTIVATE, 0, 0) == MOTECH_ERR_NOT_FOUND &&
                   act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT + 2, 0) == MOTECH_ERR_NOT_FOUND &&
                   act(MWUI_ACT_ACTIVATE, INT32_MAX, 0) == MOTECH_ERR_NOT_FOUND &&
                   g_equipmentAndResultsScreen->panels[0].selection == column && Equip_PlayerIsChoosing(0),
               "an id past the racks and their DEFAULT buttons is refused");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && s_blocks == blocks,
               "back releases both pages");
}

/** A pack character that does not load is hidden at the confirm, its player goes to the starter of
 * its corner and no bot can take it. The cast fake keeps it hidden, so this check runs last. */
static void check_broken_character(void) {
    open_characters(1);
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_OK && !shown(UI_SELECT_OWNER_CHARACTER)->pack_hidden(0),
               "nobody knows yet that it is broken");
    s_look_broken = true;
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "the confirm of a broken character leaves the page open");
    const UI_SelectState *state = shown(UI_SELECT_OWNER_CHARACTER);
    Test_Check(state->pack_hidden(0) && state->named == -1 && state->seat[0].choosing &&
                   state->seat[0].cell == ROW_FIRST,
               "it is hidden and its player stands on the starter of its corner");
    Test_Check(act(MWUI_ACT_FOCUS, UI_SELECT_ID_PACK_CELL, 0) == MOTECH_OK &&
                   stands_on(0, ROW_FIRST),
               "a cursor cannot choose it again");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");

    /* A bot that was dealt it stands on a character the page offers. */
    open_characters(1);
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
    g_joinRequestEntries[0].id = PACK_CHARACTER_FIRST;
    Test_Check(G_MenuOpenCharacterSelect() == MOTECH_OK && entry_of(1)->leveled && entry_of(1)->number < PACK_CHARACTER_FIRST,
               "no bot takes a character that does not load");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK, "the page closes");
}

/** Eight people get from character select over the racks to the match, 5 to 8 after the one whose corner they share. */
static void check_eight_people(void) {
    static const int rows[] = {ROW_FIRST, ROW_SECOND, ROW_SIXTH, ROW_EIGHTH};
    open_characters(UI_SELECT_PLAYERS);
    const UI_SelectState *page = shown(UI_SELECT_OWNER_CHARACTER);
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const bool waits = player >= SELECT_CORNERS;
        Test_Check(page->seat[player].seated && !page->seat[player].leveled && page->seat[player].idle == waits &&
                       page->drives[player] == (waits ? SELECT_NOBODY : player),
                   "the first four people choose and the others wait");
    }
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const int corner = player % SELECT_CORNERS;
        Test_Check(shown(UI_SELECT_OWNER_CHARACTER)->drives[player] == player, "a person has the corner");
        Test_Check(confirm_character(player, rows[corner]) == MOTECH_OK, "and is ready");
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT, "all eight go on to the racks");
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[player];
        Test_Check(seat->enabled == 1 && seat->locked == 0 && seat->slot == player && Equip_PlayerIsChoosing(player), "the match seats every person");
    }
    for (int player = 1; player < UI_SELECT_PLAYERS; player++) {
        Test_Check(confirm_loadout(player) == MOTECH_OK && act_as(player, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Equip_PlayerIsChoosing(player) &&
                       UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
                   "a person who waits for the turn neither confirms nor leaves");
    }
    for (int player = 0; player < SELECT_CORNERS; player++) {
        Test_Check(Equip_CornerPlayer(g_equipmentAndResultsScreen, 0) == 0 && confirm_loadout(player) == MOTECH_OK &&
                       Equip_TurnPlayer(g_equipmentAndResultsScreen) == player + 1,
                   "the turn goes on to the next person");
    }
    Test_Check(Equip_CornerPlayer(g_equipmentAndResultsScreen, 0) == SELECT_CORNERS, "person 5 takes the rack of person 1 on the own turn");
    Test_Check(act_as(0, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && Equip_CornerPlayer(g_equipmentAndResultsScreen, 0) == 0 &&
                   Equip_TurnPlayer(g_equipmentAndResultsScreen) == 0,
               "person 1 may take the choice and the turn back");
    Test_Check(confirm_loadout(0) == MOTECH_OK && Equip_TurnPlayer(g_equipmentAndResultsScreen) == SELECT_CORNERS, "and hands it on again");
    for (int player = SELECT_CORNERS; player < UI_SELECT_PLAYERS; player++) {
        Test_Check(confirm_loadout(player) == MOTECH_OK, "each person confirms the own rack");
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS && s_match.count.humans == UI_SELECT_PLAYERS, "the last rack leads to the options");
    Setup_Release();
    Join_ResetJoinRequestEntries();
}

/** The page shows everyone ready for a moment before the next one, and a fighter taken back meanwhile stops that. */
static void check_ready_beat(void) {
    enum { LAST = SELECT_CORNERS - 1 };
    static constexpr double HALF = 0.5 * MENU_READY_SECONDS;
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = UI_SELECT_ID_CHARACTER_CELL + ROW_SECOND, .seat = LAST};
    const MwuiAction back = {.kind = MWUI_ACT_BACK, .seat = LAST};
    open_characters(SELECT_CORNERS);
    for (int seat = 0; seat < LAST; seat++) {
        Test_Check(confirm_character(seat, ROW_SECOND) == MOTECH_OK, "a player is ready");
    }
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &accept) == MOTECH_OK && G_MenuReadyStep(HALF) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "the last one leaves the page open");
    const UI_SelectState *state = shown(UI_SELECT_OWNER_CHARACTER);
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        Test_Check(state->seat[seat].seated && !state->seat[seat].choosing, "which shows everyone ready");
    }
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &accept) == MOTECH_OK && !Menu_PlayerIsChoosing(LAST),
               "another press changes nothing");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &back) == MOTECH_OK && Menu_PlayerIsChoosing(LAST) &&
                   G_MenuReadyStep(MENU_READY_SECONDS) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "back takes the last choice back and the page stays");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &accept) == MOTECH_OK && G_MenuReadyStep(HALF) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "the time starts anew");
    Test_Check(G_MenuReadyStep(HALF) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT &&
                   g_characterSelectionMenu == nullptr,
               "and leads to the racks");
    Test_Check(G_MenuReadyStep(MENU_READY_SECONDS) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "where it does nothing");
}

/** An OK on the racks is heard as a lock and its window blinks. The page stays for that, and a rack taken back meanwhile stops it. */
static void check_loadout_beat(void) {
    static constexpr double HALF = 0.5 * MENU_READY_SECONDS;
    const MwuiAction ok = {.kind = MWUI_ACT_ACTIVATE, .id = UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS), .seat = 0};
    const MwuiAction back = {.kind = MWUI_ACT_BACK, .seat = 0};
    const MwuiAction turn = {.kind = MWUI_ACT_ADJUST, .id = UI_SelectEquipRow(0, 1), .delta = 1, .seat = 0};
    open_characters(SELECT_CORNERS);
    for (int seat = 0; seat < SELECT_CORNERS; seat++) {
        (void)confirm_character(seat, ROW_SECOND);
    }
    for (int seat = 1; seat < SELECT_CORNERS; seat++) {
        g_equipmentAndResultsScreen->panels[seat].state = EQUIP_PANEL_CONFIRMED;
    }
    const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[0];
    s_choices = s_steps = 0;
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &turn) == MOTECH_OK && s_choices == 0 && s_steps == 0 && panel->blink == 0.0,
               "an item that turns locks nothing in");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &ok) == MOTECH_OK && s_choices == 1 && panel->blink == PREVIEW_BLINK_SECONDS,
               "OK is heard as a lock and starts the blink");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &ok) == MOTECH_OK && s_choices == 1, "and once alone");
    Test_Check(G_EquipReadyStep(HALF) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && panel->blink == 0.0,
               "the blink ends on the page");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &back) == MOTECH_OK && G_EquipReadyStep(MENU_READY_SECONDS) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "a rack taken back keeps the page");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &ok) == MOTECH_OK &&
                   G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &back) == MOTECH_OK && panel->blink == 0.0,
               "and ends the blink");
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &ok) == MOTECH_OK && G_EquipReadyStep(HALF) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT && G_EquipReadyStep(HALF) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS && g_equipmentAndResultsScreen == nullptr,
               "the time starts anew and leads to the options");
    Test_Check(G_EquipReadyStep(MENU_READY_SECONDS) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS, "where it does nothing");
    Setup_Release();
    Join_ResetJoinRequestEntries();
}

/**
 * Runs the Create Match checks.
 * @return 0 when every check passed
 */
int main(void) {
    Test_Check(g_gameSettings.players == 10 && g_gameSettings.laps == 10 && g_gameSettings.trialScore == 10 &&
                   g_gameSettings.trialOther == 10 && g_gameSettings.multiplayerRuleBytes[0] == 1 && Join_CountUsedSlots() == 0,
               "the game starts with every limit at ten, kill friend on and no bot");
    check_character_turns();
    check_random_locks();
    check_seats_choose();
    check_bot_default();
    check_match_bots();
    check_bots_as_chosen();
    check_any_pad();
    check_match_starts();
    check_ready_beat();
    check_loadout_beat();
    check_eight_people();
    Test_Check(Modes_Register(&k_mode_sample) == MOTECH_OK, "a mode past the four registers");
    check_mode_alone();
    check_mode_in_teams();
    check_team_blood_lust();
    check_bots_alone();
    check_strap();
    check_mode_presses();
    check_every_arena();
    check_pack_modes();
    check_trials_selection();
    check_trials_back();
    check_trials_bot();
    check_netherscape();
    check_trial_rosters();
    check_trials_continue();
    check_pair_continue();
    check_new_game_continue();
    check_way_back();
    check_roster_in_every_seat();
    check_empty_kit(); /* its refused kit leaves the character page open, which the next check opens afresh */
    check_fixed_loadout();
    check_no_selection();
    check_rack_edges();
    check_arm_rack();
    check_full_table();
    check_table_edges();
    check_medals();
    check_pack_character();
    check_ring_turns();
    check_category_turns();
    check_category_skips();
    check_category_random();
    check_category_keeps();
    check_seat_names();
    check_hostile_actions();
    check_broken_character();
    return 0;
}

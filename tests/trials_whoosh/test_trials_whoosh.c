/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Trials screens never whoosh. The seven Trials screens (map 10 and 15, list 20020, notice 20021, local players 20052, humans
 * and bots 20045 and quit 20047) are
 * UI_Scene trees and G_MenuTrialsAction answers their actions. Every move between them is a plain
 * open and close of the screen registry with no audio event. Only screen 25, which belongs to another slice, starts the
 * match and whooshes.
 *
 * The game's own G_MenuTrialsAction and the real trial trees run. Only what surrounds them is faked: the screen registry
 * is a recording stack, the audio events count their calls, and the controllers are a bit mask. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "../test_text.h"
#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/mwui_input.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

enum { MAX_DEFS = 16, MAX_OPEN = 8, PLAYER_SELECT = 19 };

static int failures;
static void check(int ok, const char *what) {
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++failures;
}

/* The game data G_MenuTrialsAction reads, and the stage it selects. Trial n is played on level n, in kind 100 plus n here. */
Shared_Game g_gameSettings;
#define STAGE(n) {.id = 0, .first = 100 + (n), .second = (n)}
#define STAGES(n) STAGE(n), STAGE((n) + 1), STAGE((n) + 2), STAGE((n) + 3), STAGE((n) + 4), STAGE((n) + 5)
struct ResultsOptionEntry g_trialCatalogueStages[] = {STAGES(0), STAGES(6), STAGES(12), STAGES(18), STAGES(24), STAGES(30)};
static_assert(sizeof g_trialCatalogueStages / sizeof g_trialCatalogueStages[0] == TRIALS_LEVEL_COUNT);
TrialCatalogue g_trialCatalogue;
struct Profile g_localPlayerProfiles[4];
Shared_World g_world;
s32 g_selectedLevelId;
static int all_unlocks;
static int stage_kind, stage_level, selections, selection_status, picking, picking_slot, open_refusal;
void Random_SetSelectedStage(s32 kind, s32 level);
void Random_SetSelectedStage(s32 kind, s32 level) {
    stage_kind = kind;
    stage_level = level;
}

/* The option g_unlockAllTrials, the only one these screens read. */
MoTechEngine *Sys_Engine(void) { return nullptr; }
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    assert(strcmp(name, "g_unlockAllTrials") == 0);
    *value = all_unlocks;
    return MOTECH_OK;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    abort();
}

s32 Defs_TestBit(void *bits, s32 index);
s32 Defs_TestBit(void *bits, s32 index) {
    return (s32)((unsigned)((const u8 *)bits)[index / 8] >> (unsigned)(index % 8) & 1U);
}
void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
void Defs_SetBitValue(u8 *bits, s32 index, s32 value) {
    const unsigned mask = 1U << (unsigned)(index % 8);
    bits[index / 8] = (u8)(value ? (unsigned)bits[index / 8] | mask : (unsigned)bits[index / 8] & ~mask);
}

/* The pack names level n "level n" in small letters, so the map has to raise them. */
void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);
void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity) {
    assert(world == &g_world);
    (void)snprintf(name, (size_t)capacity, "level %d", (int)level);
}

/* The presets. A trial links to trial numbers counted from one: trial 0 leads to 2 and, by its second list, 5. Trial 35
 * leads past the last trial with the 0xFF byte the pack holds. No other trial leads on. */
static int preset_row, preset_column, presets_missing;
Preset *Achieve_CopyPreset(s32 trial, s32 row, s32 column) {
    static Preset preset;
    preset_row = row;
    preset_column = column;
    preset = (Preset){0};
    if (trial == 0) {
        preset.header[0] = 3;
        preset.header[2] = 6;
    } else if (trial == 35) {
        preset.header[0] = 0xFF;
    }
    return presets_missing ? nullptr : &preset;
}

/* The goal line of a match start, in small letters as the pack holds it. */
void Scene_GoalLine(const LevelGoal *levelGoal, const struct Preset *preset, s32 playMode, char *goal, size_t size) {
    assert(preset != nullptr);
    Test_Text(goal, size, "goal %d of %d in %d", (int)levelGoal->kind, (int)levelGoal->goal, (int)playMode);
}

/* The one opener of character select, which creates the state its rows act on. */
int G_MenuOpenCharacterSelect(void) {
    ++selections;
    return selection_status == MOTECH_OK ? UI_ScreenOpen(TRIALS_NEXT_CHARACTER) : selection_status;
}

/* The one opener of Player Select, which leads on to character select. */
int G_MenuOpenPlayerSelect(int players, int slot) {
    picking = players;
    picking_slot = slot;
    return UI_ScreenOpen(PLAYER_SELECT);
}

/* The recording screen registry. */
static UI_ScreenDef defs[MAX_DEFS];
static int def_count;
static int open_stack[MAX_OPEN];
static int open_count;
static int sounds, pads;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    assert(def_count < MAX_DEFS);
    defs[def_count++] = *def;
    return MOTECH_OK;
}
static int layer_of(int owner) {
    for (int i = 0; i < def_count; ++i)
        if (defs[i].owner == owner) return defs[i].layer;
    return UI_LAYER_MENU;
}
int UI_ScreenOpen(int owner) {
    if (open_refusal != MOTECH_OK) return open_refusal;
    assert(open_count < MAX_OPEN);
    open_stack[open_count++] = owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    for (int i = 0; i < open_count; ++i) {
        if (open_stack[i] == owner) {
            memmove(&open_stack[i], &open_stack[i + 1], (size_t)(open_count - i - 1) * sizeof open_stack[0]);
            --open_count;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}
static int g_ticked;
int UI_ScreenRefresh(int owner) {
    ++g_ticked;
    for (int i = 0; i < open_count; ++i)
        if (open_stack[i] == owner) return MOTECH_OK;
    return MOTECH_ERR_NOT_FOUND;
}
int UI_ScreenTop(int layer) {
    for (int i = open_count - 1; i >= 0; --i)
        if (layer_of(open_stack[i]) == layer) return open_stack[i];
    return -1;
}

/* The audio events: a Trials move must never call one. */
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue; (void)source; (void)voice;
    return ++sounds, MOTECH_OK;
}
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)track; (void)gain; (void)loop;
    return ++sounds, MOTECH_OK;
}

uint8_t IN_PadPresence(void) { return (uint8_t)pads; }

/* The Badges counts: player p reads kills 100 p + 1, deaths 100 p + 2, wins 100 p + 3, medals 10 p + 4, icons p + 5. */
int G_BadgesStat(int player, int stat, int *value) {
    if (!value || player < 0 || player >= BADGES_PLAYERS || stat < BADGES_STAT_KILLS || stat > BADGES_STAT_ICONS)
        return MOTECH_ERR_INVALID;
    *value = stat == BADGES_STAT_ICONS ? player + 5 : stat == BADGES_STAT_MEDALS ? 10 * player + 4 : 100 * player + 1 + stat;
    return MOTECH_OK;
}

/* Player p is "SEAT p" and holds the first p medals. */
int G_BadgesPlayer(int player, BadgesPlayer *out) {
    if (!out || player < 0 || player >= BADGES_PLAYERS) return MOTECH_ERR_INVALID;
    *out = (BadgesPlayer){.rank = "ROOKIE"};
    (void)snprintf(out->name, sizeof out->name, "SEAT %d", player);
    for (int i = 0; i < player; ++i) out->medal[i] = true;
    return MOTECH_OK;
}
const char *G_BadgesMedalName(int medal) { return medal == 0 ? "FIRST BLOOD" : "ANOTHER MEDAL"; }

/* The strap, the loadout of a seat (two items) and the name of the character on the heading. */
int prompt_strap(const char *words, char *out, size_t capacity) {
    return snprintf(out, capacity, "%s", words) < (int)capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}
int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons) {
    (void)player;
    assert(max_weapons >= 2);
    weapons_out[0] = 205;
    weapons_out[1] = 206;
    return 2;
}
static const char *heading_name = "BASTILLE";
struct ResultsHeadingCharacter g_resultCharacterHeadings[] = {{.name = (void *)&heading_name}};
s32 Key_FindKeyIndex(s32 key) {
    (void)key;
    return 0;
}

/* The state the Trial chosen goes to, and the installed packs. The first has a fighter and no map, the second two maps. */
static UI_SelectState select_state;
UI_SelectState *UI_SelectStateGet(void) { return &select_state; }
static const Pack_Character fighters[] = {{.pack = "turok1", .id = "scout"}};
static const Pack_Additive packs[] = {{.id = "turok1", .characters = fighters, .character_count = 1}, {.id = "yard"}};
static size_t installed;
size_t Pack_AdditiveCount(void) { return installed; }
const Pack_Additive *Pack_AdditiveAt(size_t index) { return index < installed ? &packs[index] : nullptr; }
const TrialsProvider *Trials_AuthoredAt(size_t index) {
    static const TrialsProvider maps[] = {{.key = "yard:attic", .title = "The Attic"}, {.key = "yard:cellar", .title = "The Cellar"}};
    return installed && index < sizeof maps / sizeof maps[0] ? &maps[index] : nullptr;
}
const TrialsProvider *Trials_Endless(void) {
    static const TrialsProvider climb = {.key = TRIALS_ENDLESS_KEY, .title = "THE CATACOMBS"};
    return &climb;
}
static bool settled = true;
bool UI_SceneSettled(int layer) {
    (void)layer;
    return settled;
}

/* A fresh world with exactly one screen up. */
static void stand_on(int owner, int mode) {
    open_count = 0;
    sounds = 0;
    pads = 3;
    g_gameSettings.controllerMode = (u8)mode;
    UI_ScreenOpen(owner);
    if (mode != 0 && (owner == TRIALS_OWNER_CATALOG || owner == TRIALS_OWNER_OPTIONS)) {
        TrialsCatalog catalog; /* the open screen built its map */
        assert(G_TrialsCatalog(&catalog) == MOTECH_OK);
    }
}
static int act(int owner, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuTrialsAction(owner, &action);
}
static int top(void) { return open_count ? open_stack[open_count - 1] : -1; }

/* Every node of a tree: its words come back, and each focusable row is answered. */
static int walk(const UI_ScreenDef *def, const MwuiNode *node, int *rows) {
    int ok = 1;
    if (node->kind != MWUI_IMAGE && node->text_key && node->text_key[0] != MWUI_LITERAL_PREFIX && !def->text(def->state, node->text_key)) ok = 0;
    if (node->value_key && !def->text(def->state, node->value_key)) ok = 0;
    if (node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE || node->kind == MWUI_TABS) {
        ++*rows;
        stand_on(def->owner, 1);
        ok = ok && act(def->owner, MWUI_ACT_ACTIVATE, node->id, 0) == MOTECH_OK && sounds == 0;
    }
    for (int i = 0; i < node->child_count; ++i) ok = walk(def, &node->children[i], rows) && ok;
    return ok;
}

static void trees(void) {
    static const int owners[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS, BADGES_OWNER, TRIALS_OWNER_SUBMENU,
                                 TRIALS_OWNER_NOTICE, TRIALS_OWNER_QUIT, TRIALS_OWNER_PLAYERS, TRIALS_OWNER_LOCAL};
    char why[96] = "";
    all_unlocks = 1;
    g_gameSettings.controllerMode = 1;
    UI_ScreensTrials();
    check(def_count == 8, "seven Trials screens and the Badges screen register, and no profile reset screen");
    select_state.trial = (UI_SelectTrial){.campaign = {.title = "THE ARENA", .seats = 2, .installed = true, .map = true},
                                          .count = {1, 1}};
    for (int i = 0; i < def_count; ++i) {
        int focus = 0, rows = 0;
        char line[160];
        snprintf(line, sizeof line, "screen %d is registered, valid and answers every row", owners[i]);
        const int valid = defs[i].owner == owners[i] && UI_ScreenCheck(&defs[i], why, sizeof why) == MOTECH_OK;
        const MwuiNode *root = valid ? defs[i].build(defs[i].state, &focus) : nullptr;
        check(valid && root && focus > 0 && walk(&defs[i], root, &rows) && rows > 0, line);
    }
}

/* The input notice sits over the live match and the other pages stand on the rock. The mission tree and Badges
   are black around their steel and show the rock in their glass alone. */
static void backdrops(void) {
    for (int i = 0; i < def_count; ++i) {
        const int owner = defs[i].owner;
        const bool black = owner == TRIALS_OWNER_CATALOG || owner == TRIALS_OWNER_OPTIONS || owner == BADGES_OWNER;
        const bool over = owner == TRIALS_OWNER_NOTICE || owner == TRIALS_OWNER_QUIT;
        const int want = over ? UI_BACKDROP_LIVE : black ? UI_BACKDROP_BLACK : UI_BACKDROP_ROCK;
        char line[96];
        (void)snprintf(line, sizeof line, "screen %d backdrop is %s", defs[i].owner,
                       want == UI_BACKDROP_LIVE ? "live" : want == UI_BACKDROP_BLACK ? "black" : "rock");
        check(defs[i].backdrop == want, line);
    }
}

/* Back on a map asks whether to leave. NO and back keep the map, YES opens the main menu and nothing else. */
static void quit_question(int map, int mode) {
    stand_on(map, mode);
    selections = 0;
    check(act(map, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_OWNER_QUIT && open_count == 2 && selections == 0,
          "back on the map asks over it whether to leave");
    check(act(TRIALS_OWNER_QUIT, MWUI_ACT_ACTIVATE, TRIALS_ID_NO, 0) == MOTECH_OK && top() == map && open_count == 1,
          "NO stays on the map");
    check(act(map, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && act(TRIALS_OWNER_QUIT, MWUI_ACT_BACK, 0, 0) == MOTECH_OK &&
              top() == map && open_count == 1,
          "back on the question stays on the map");
    check(act(map, MWUI_ACT_BACK, 0, 0) == MOTECH_OK &&
              act(TRIALS_OWNER_QUIT, MWUI_ACT_ACTIVATE, TRIALS_ID_YES, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN &&
              open_count == 1 && selections == 0,
          "YES goes to the main menu");
    stand_on(map, mode);
    check(act(map, MWUI_ACT_BACK, 0, 0) == MOTECH_OK &&
              act(TRIALS_OWNER_QUIT, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND,
          "the question refuses an id it does not own");
}

static void moves(void) {
    stand_on(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 3, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              open_count == 2 && stage_level == 3 && stage_kind == 103,
          "catalog trial opens screen 25 over the map with the level and the match kind of the trial selected");
    quit_question(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND, "catalog refuses an id it does not own");

    stand_on(TRIALS_OWNER_OPTIONS, 2);
    stage_kind = stage_level = -1;
    check(act(15, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 35, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              g_gameSettings.controllerMode == 2 && stage_level == 35 && stage_kind == 135,
          "the map of two players starts the last trial in the two player play mode");
    quit_question(TRIALS_OWNER_OPTIONS, 2);
    stand_on(TRIALS_OWNER_CATALOG, 0);
    check(act(10, MWUI_ACT_ACTIVATE, 16, 0) == MOTECH_ERR_NOT_FOUND, "the catalog does not own node 16");
    check(act(30, MWUI_ACT_BACK, 0, 0) == MOTECH_ERR_NOT_FOUND, "no Trials action answers the profile reset screen 30");

    check(sounds == 0, "no Trials move plays an audio event");
}

/* The words a page gives for a key. */
static const char *words(int owner, const char *key) {
    for (int i = 0; i < def_count; ++i)
        if (defs[i].owner == owner) return defs[i].text(defs[i].state, key);
    return nullptr;
}

/* The titles of the list in one line. */
static const char *titles(void) {
    static char line[256];
    TrialsList list;
    size_t used = 0;
    assert(G_TrialsList(true, &list) == MOTECH_OK);
    line[0] = '\0';
    for (int i = 0; i < list.count; ++i)
        used += (size_t)snprintf(line + used, sizeof line - used, "%s%s", i ? "," : "", G_TrialsListTitle(i));
    return line;
}

/* The tree of a page as it would open or refresh now. */
static const MwuiNode *page_of(int owner, int *focus) {
    for (int i = 0; i < def_count; ++i)
        if (defs[i].owner == owner) return defs[i].build(defs[i].state, focus);
    return nullptr;
}

/* Chooses an entry of the list, which stands alone. */
static void choose_place(int place) {
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    assert(act(TRIALS_OWNER_SUBMENU, MWUI_ACT_ACTIVATE, TRIALS_ID_LIST_FIRST + place, 0) == MOTECH_OK);
}

/* Chooses an entry and its local players. */
static void choose(int place, int humans) {
    choose_place(place);
    assert(top() == TRIALS_OWNER_LOCAL && act(TRIALS_OWNER_LOCAL, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL + humans, 0) == MOTECH_OK);
}

/* The list of the Trials, who plays and where each choice leads. */
static void choices(void) {
    const UI_SelectTrial *trial = &select_state.trial;
    enum { ARENA, LOST_LAND, SEEDS, OBLIVION, CATACOMBS };
    installed = 0;
    select_state.trial = (UI_SelectTrial){0};
    check(strcmp(titles(), "THE ARENA,LOST LAND,SEEDS OF EVIL,OBLIVION,THE CATACOMBS") == 0, "the list names the five Trials");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_LIST_FIRST + 5, 0) == MOTECH_ERR_NOT_FOUND, "the list refuses a row past its end");
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_LIST_FIRST + LOST_LAND, 0) == MOTECH_OK && top() == TRIALS_OWNER_NOTICE &&
              open_count == 2 && strcmp(words(20021, "trials.notice.head"), "LOST LAND") == 0 &&
              strcmp(words(20021, "trials.notice.body"), "NEEDS ITS GAME PACK") == 0,
          "a campaign with no pack says what it needs");
    check(act(20021, MWUI_ACT_ACTIVATE, TRIALS_ID_OK, 0) == MOTECH_OK && top() == TRIALS_OWNER_SUBMENU && open_count == 1,
          "notice ok returns to the list");

    /* The list leads to the players, who start the Trial. */
    choose_place(ARENA);
    check(top() == TRIALS_OWNER_LOCAL && open_count == 1 && strcmp(words(20052, "headcount.local"), "LOCAL PLAYERS") == 0,
          "a Trial asks for its local players first");
    check(act(20052, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL, 0) == MOTECH_ERR_NOT_FOUND &&
              act(20052, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_LOCAL + 3, 0) == MOTECH_ERR_NOT_FOUND && top() == TRIALS_OWNER_LOCAL,
          "a Trial has one player at least and two at most");
    check(act(20052, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_OWNER_SUBMENU && open_count == 1, "and back to the list");
    choose(ARENA, 1);
    check(top() == TRIALS_OWNER_PLAYERS && open_count == 1 && strcmp(words(20045, "trials.chosen"), "THE ARENA") == 0 &&
              strcmp(words(20045, "headcount.humans.value"), "1") == 0 && strcmp(words(20045, "headcount.bots.value"), "0") == 0,
          "one leads to the page of the humans and bots, which names the Trial");
    check(act(20045, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_OWNER_LOCAL && open_count == 1, "and back to the number");
    choose(ARENA, 1);
    picking = 0;
    check(act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK && top() == PLAYER_SELECT && open_count == 1 &&
              g_gameSettings.controllerMode == 1 && trial->count.humans == 1 && trial->count.bots == 0 && picking == 1 &&
              picking_slot == 0,
          "The Arena starts with one player, who picks who to play as");

    choose(ARENA, 1);
    check(act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, 1) == MOTECH_OK && trial->count.humans == 1 && trial->count.bots == 1 &&
              act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, 1) == MOTECH_OK && trial->count.bots == 1,
          "one bot joins a human and no second one");
    check(act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, 1) == MOTECH_OK && trial->count.humans == 2 && trial->count.bots == 0 &&
              act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, 1) == MOTECH_OK && trial->count.humans == 2,
          "a second human takes the place of the bot");
    check(act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, 1) == MOTECH_OK && trial->count.humans == 1 && trial->count.bots == 1 &&
              act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, -1) == MOTECH_OK &&
              act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, -1) == MOTECH_OK && trial->count.humans == 1 && trial->count.bots == 0,
          "and a bot the place of the human, who never leaves a Trial empty");
    check(act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_START, 1) == MOTECH_OK && top() == TRIALS_OWNER_PLAYERS &&
              act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START + 1, 0) == MOTECH_ERR_NOT_FOUND,
          "the start row does not turn and a stranger is no row");
    pads = 1;
    choose(ARENA, 2);
    pads = 1;
    check(act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK && top() == TRIALS_OWNER_NOTICE && open_count == 2 &&
              g_gameSettings.controllerMode == 0 && strcmp(words(20021, "trials.notice.body"), "NO CONTROLLER") == 0,
          "two humans with one controller raise the notice");
    check(act(20021, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_OWNER_PLAYERS, "and back returns to the humans and bots");
    selections = 0;
    check(act(20045, MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, 1) == MOTECH_OK && trial->count.bots == 1 &&
              act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK && top() == PLAYER_SELECT &&
              g_gameSettings.controllerMode == 2 && picking == 1 && selections == 0,
          "a bot needs no controller and picks nobody");
    choose(ARENA, 2);
    check(trial->count.bots == 0 && act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK &&
              top() == PLAYER_SELECT && g_gameSettings.controllerMode == 2 && picking == 2,
          "two humans both pick who to play as");

    choose(CATACOMBS, 1);
    picking = 0;
    check(act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK && top() == PLAYER_SELECT && picking == 1 &&
              trial->campaign.roster == TRIALS_ROSTER_ANY && strcmp(trial->campaign.graph, "catacombs") == 0 &&
              g_gameSettings.controllerMode == 5,
          "The Catacombs ask for the player that keeps the run, in the play mode of a run");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    check(act(20020, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN, "back from the list opens the main menu");

    installed = 2;
    check(strcmp(titles(), "THE ARENA,LOST LAND,SEEDS OF EVIL,OBLIVION,THE ATTIC,THE CELLAR,THE CATACOMBS") == 0,
          "each map of a pack is an entry");
    choose(LOST_LAND, 1);
    check(act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK && top() == TRIALS_OWNER_NOTICE &&
              trial->campaign.roster == TRIALS_ROSTER_PACK && strcmp(trial->campaign.pack, "turok1") == 0 &&
              strcmp(words(20021, "trials.notice.body"), "IS NOT IN THIS VERSION YET") == 0,
          "an installed pack with no map of its campaign says so");
    choose(4, 1);
    check(act(20045, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_START, 0) == MOTECH_OK &&
              trial->campaign.roster == TRIALS_ROSTER_CARTRIDGE && strcmp(trial->campaign.graph, "yard:attic") == 0 && top() == PLAYER_SELECT,
          "a map of a pack with no fighter is played with those of the cartridge");

    /* A count nobody chose stands for one player, and each page keeps the cursor over a refresh. */
    select_state.trial.count = (Headcount){0};
    int focus = 0;
    const MwuiNode *root = page_of(TRIALS_OWNER_PLAYERS, &focus);
    check(root && root->child_count == 5 && focus == HEADCOUNT_ID_START && root->children[1].id == HEADCOUNT_ID_HUMANS &&
              root->children[2].id == HEADCOUNT_ID_BOTS && strcmp(words(20045, "headcount.humans.value"), "1") == 0,
          "the title, HUMANS, BOTS, Start Game and Go Back, on Start Game");
    focus = HEADCOUNT_ID_BOTS;
    root = page_of(TRIALS_OWNER_PLAYERS, &focus);
    check(root && focus == HEADCOUNT_ID_BOTS, "a refresh keeps the cursor");
    focus = 0;
    root = page_of(TRIALS_OWNER_LOCAL, &focus);
    check(root && root->child_count == 4 && focus == HEADCOUNT_ID_LOCAL + 1, "the first page has one and two");

    /* Seven entries are one more than the page holds, so the rows follow the cursor. */
    focus = TRIALS_ID_LIST_FIRST;
    root = page_of(TRIALS_OWNER_SUBMENU, &focus);
    check(root && root->child_count == TRIALS_LIST_ROWS + 1 && root->children[0].id == TRIALS_ID_LIST_FIRST,
          "a long list opens at its top and holds its entries and Go Back alone");
    focus = TRIALS_ID_LIST_FIRST + 6;
    root = page_of(TRIALS_OWNER_SUBMENU, &focus);
    check(root && root->children[0].id == TRIALS_ID_LIST_FIRST + 1 && root->children[TRIALS_LIST_ROWS - 1].id == focus &&
              root->children[TRIALS_LIST_ROWS].id == TRIALS_ID_BACK,
          "and shows its last entry over Go Back");
    installed = 0;
    check(titles()[0] != '\0' && G_TrialsList(false, nullptr) == MOTECH_ERR_INVALID &&
              G_TrialsSeats(nullptr) == MOTECH_ERR_INVALID, "a missing destination is refused");
    check(sounds == 0, "no choice plays an audio event");
}

/* Who stands on character select: the three rules of the rosters. */
static void rosters(void) {
    check(TrialsRoster_Show(TRIALS_ROSTER_CARTRIDGE, "", "", true) == TRIALS_SHOW_OPEN &&
              TrialsRoster_Show(TRIALS_ROSTER_CARTRIDGE, "", "yard", true) == TRIALS_SHOW_FADED,
          "The Arena fades the fighters of the packs");
    check(TrialsRoster_Show(TRIALS_ROSTER_PACK, "yard", "yard", true) == TRIALS_SHOW_OPEN &&
              TrialsRoster_Show(TRIALS_ROSTER_PACK, "yard", "yard", false) == TRIALS_SHOW_FADED &&
              TrialsRoster_Show(TRIALS_ROSTER_PACK, "yard", "turok1", true) == TRIALS_SHOW_HIDDEN &&
              TrialsRoster_Show(TRIALS_ROSTER_PACK, "yard", "", true) == TRIALS_SHOW_HIDDEN,
          "the campaign of a pack shows its own fighters alone");
    check(TrialsRoster_Show(TRIALS_ROSTER_ANY, "", "yard", true) == TRIALS_SHOW_OPEN &&
              TrialsRoster_Show(TRIALS_ROSTER_ANY, "", "", true) == TRIALS_SHOW_OPEN &&
              TrialsRoster_Show(TRIALS_ROSTER_ANY, "", "yard", false) == TRIALS_SHOW_HIDDEN,
          "The Catacombs show everyone who is unlocked");
}

/* The trials of a map as text, a digit for every open one and a dot for a locked one: the last digit of its number. */
static const char *open_trials(const TrialsCatalog *catalog) {
    static char text[TRIALS_LEVEL_COUNT + 1];
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i)
        text[i] = (char)(catalog->stage[i] >= TRIAL_STAGE_PENDING ? '0' + i % 10 : '.');
    return text;
}

/* The nodes of a tree of one kind with an id at or above a first one, none for a tree that did not build. */
static int count_nodes(const MwuiNode *node, MwuiKind kind, int first) {
    if (!node) return 0;
    int count = node->kind == kind && node->id >= first;
    for (int i = 0; i < node->child_count; ++i) count += count_nodes(&node->children[i], kind, first);
    return count;
}

/* The mission tree with every stage open: its boxes, its links and the way the cursor walks. */
static void mission_tree(void) {
    static MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    static MwuiNode pages[TRIAL_TREE_PAGES];
    const UI_ScreenDef *def = &defs[0];
    TrialsCatalog catalog = {.fighters = 1};
    int focus = 0, distinct = 1, inside = 1;

    g_gameSettings.controllerMode = 1;
    all_unlocks = 1;
    const MwuiNode *root = def->build(def->state, &focus);
    const int count =
        root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1280, 960}, 4.0f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    check(root && count_nodes(root, MWUI_MARK, TRIALS_ID_LEVEL_FIRST) == TRIALS_LEVEL_COUNT, "every open stage has its mark");
    check(count > 0 && count_nodes(root, MWUI_BUTTON, TRIALS_ID_LEVEL_FIRST) == TRIALS_LEVEL_COUNT,
          "the whole tree is laid out with a row for each of the 36 stages");
    for (int i = 0; i < count; ++i) {
        const MwuiBox *box = &boxes[i];
        if (!box->focusable || box->node->id < TRIALS_ID_LEVEL_FIRST) continue;
        const float x = (box->rect.x0 + box->rect.x1) * 0.5f, y = (box->rect.y0 + box->rect.y1) * 0.5f;
        distinct = distinct && mwui_hit(boxes, count, x, y) == box->node->id;
        inside = inside && box->rect.x0 >= 0 && box->rect.y0 >= 0 && box->rect.x1 <= 1280 && box->rect.y1 <= 960;
    }
    check(distinct && inside, "each stage is on the page and takes the pointer at its own place");
    check(count_nodes(root, MWUI_VIEWPORT, 1) == 2, "one player has a fighter in one bay and the arena in the other");
    check(strcmp(def->text(def->state, "trials.heading"), "TRIAL OF BASTILLE") == 0, "the tree is headed by the character");

    /* A trial for two: both fighters on the left, the arena in the bar and every stage clear under it. */
    g_gameSettings.controllerMode = 2;
    root = def->build(def->state, &focus);
    const int pair =
        root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1920, 1080}, 4.5f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    MwuiRect bar = {0}, fighter[2] = {{0}};
    float highest = INFINITY;
    for (int i = 0; i < pair; ++i) {
        const int id = boxes[i].node->id;
        if (id == TRIALS_ID_VIEW_BAR) bar = boxes[i].rect;
        if (id == TRIALS_ID_VIEW_UPPER || id == TRIALS_ID_VIEW_LOWER) fighter[id - TRIALS_ID_VIEW_UPPER] = boxes[i].rect;
        if (boxes[i].focusable && id >= TRIALS_ID_LEVEL_FIRST) highest = fminf(highest, boxes[i].rect.y0);
    }
    check(pair > 0 && count_nodes(root, MWUI_VIEWPORT, 1) == 3 && bar.x1 - bar.x0 > 400.0f && bar.y1 - bar.y0 > 200.0f,
          "a trial for two shows both fighters and a wide arena");
    check(fighter[0].y1 < fighter[1].y0 && fighter[0].x0 == fighter[1].x0 && bar.x0 > fighter[0].x1 && bar.x0 > fighter[1].x1 &&
              highest > bar.y1 + 20.0f,
          "the fighters stand one over the other and nothing of the bar or the tree lies over them");
    check(strcmp(def->text(def->state, "trials.goal"), "GOAL 100 OF 0 IN 2") == 0, "the bar tells the goal in capitals");
    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_LEVEL_FIRST + 7, 0) == MOTECH_OK &&
              strcmp(def->text(def->state, "trials.goal"), "GOAL 107 OF 7 IN 2") == 0,
          "and follows the picked trial");
    g_gameSettings.controllerMode = 1;

    /* The cursor follows the neighbours the stage names, and a way that leads nowhere keeps it where it is. */
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        catalog.stage[i] = TRIAL_STAGE_PENDING;
        catalog.next[i] = (TrialNeighbours){-1, -1, i + 1 < TRIALS_LEVEL_COUNT ? i + 1 : -1, i - 1};
    }
    TrialTree_Build(&catalog, pages);
    int framed = 0;
    for (int i = 0; i < pages[3].child_count; ++i)
        framed += pages[3].children[i].mark == MWUI_MARK_FRAME && pages[3].children[i].cells.h > 30.0f;
    check(framed == 4, "the four bosses keep their portraits under their marks");
    const MwuiNode tree = {.kind = MWUI_PAGE, MWUI_CHILDREN(pages)};
    const int all = mwui_layout(&tree, mwui_theme_shared(), (MwuiRect){0, 0, 1280, 960}, 4.0f, boxes, MWUI_HIT_MAX_BOXES);
    int at = TRIALS_ID_LEVEL_FIRST;
    for (int i = 0; i < TRIALS_LEVEL_COUNT + 3; ++i) at = mwui_focus_step(boxes, all, at, MWUI_DIR_UP);
    check(at == TRIALS_ID_LEVEL_FIRST + 35 && mwui_focus_step(boxes, all, at, MWUI_DIR_LEFT) == at &&
              mwui_focus_step(boxes, all, at, MWUI_DIR_DOWN) == at - 1,
          "the cursor walks the links of the tree and stops at its end");

    /* Three stages in a row: the last two shut or hidden, with the link as dim as the dimmer end. */
    catalog = (TrialsCatalog){.stage = {TRIAL_STAGE_FINISHED, TRIAL_STAGE_SHUT}};
    TrialTree_Build(&catalog, pages);
    check(pages[0].child_count == 1 && pages[0].children[0].alpha == TRIAL_TREE_ALPHA_SHUT,
          "a link is drawn only between two stages the character meets, as dim as the dimmer");
    check(pages[1].children[0].alpha == TRIAL_TREE_ALPHA_FINISHED && pages[2].child_count == 1,
          "a finished stage is bright and a shut one takes no cursor");
    check(pages[3].child_count == 1 && pages[3].children[0].done && pages[3].children[0].id == pages[2].children[0].id &&
              pages[2].children[0].press == MWUI_PRESS_PICKS && !(pages[2].children[0].snap < 12.0f),
          "the mark of a finished stage is solid, and its row is picked from 12 units away");
    static_assert(TRIAL_TREE_ALPHA_SHUT < TRIAL_TREE_ALPHA_PENDING && TRIAL_TREE_ALPHA_PENDING < TRIAL_TREE_ALPHA_FINISHED);
}

/* The pictures of a tree with an image key. */
static int count_pictures(const MwuiNode *node, const char *key) {
    if (!node) return 0;
    int count = node->kind == MWUI_IMAGE && node->text_key && strcmp(node->text_key, key) == 0;
    for (int i = 0; i < node->child_count; ++i) count += count_pictures(&node->children[i], key);
    return count;
}

/* The options input presses the strap of the tree, which draws no C-up medallion under its keycap. */
static void tree_strap(void) {
    static MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    const UI_ScreenDef *tree = &defs[0];
    int focus = 0;
    g_gameSettings.controllerMode = 1;
    all_unlocks = 1;
    const MwuiNode *root = tree->build(tree->state, &focus);
    const int count =
        root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1280, 960}, 4.0f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    MwuiNav nav = {.focus = focus};
    const MwuiAction pressed = mwui_nav_input(&nav, boxes, count, MWUI_IN_OPTIONS, 0.0f, 0.0f);
    check(count > 0 && pressed.kind == MWUI_ACT_ACTIVATE && pressed.id == TRIALS_ID_OPTIONS,
          "the options input presses the strap of the tree");
    check(root && count_pictures(root, "0100") == 0 && count_pictures(root, "0101") == 0, "the tree draws no C-up medallion");
}

/* Finds the row of a room of a run. */
static const MwuiNode *room_row(const MwuiNode pages[TRIAL_MAP_PAGES], int number) {
    for (int i = 0; i < pages[2].child_count; ++i)
        if (pages[2].children[i].id == TRIALS_ID_ROOM_FIRST + number) return &pages[2].children[i];
    return nullptr;
}

/* Lets the map glide until it stands and counts the ticks. */
static int glide(TrialMap *map, MwuiNode pages[TRIAL_MAP_PAGES], float *y, int number, int *back) {
    int ticks = 0;
    for (; ticks < 200; ++ticks) {
        const float before = room_row(pages, number)->cells.y;
        const bool shown = room_row(pages, number)->cells.w > 0.0f;
        settled = true;
        g_ticked = 0;
        assert(TrialMap_Step(MENU_STEP) == MOTECH_OK);
        if (!g_ticked) break;
        (void)TrialMap_Build(map, pages);
        const MwuiNode *row = room_row(pages, number);
        *back += shown && row->cells.w > 0.0f && row->cells.y < before; /* the strip comes down as the camera rises */
    }
    *y = room_row(pages, number)->cells.y;
    return ticks;
}

/* The map of a run: a strip of floors whose camera and fog glide up with the climb. */
static void run_map(void) {
    static MwuiNode pages[TRIAL_MAP_PAGES];
    static TrialMap map;
    /* A room on each of eight floors, a boss on the sixth and a slanted link between neighbours. */
    map = (TrialMap){.climb = 7, .frontier = 0, .focus = 0, .rooms = 8, .links = 7};
    for (int i = 0; i < 8; ++i) {
        map.room[i] = (TrialMapRoom){.number = i, .floor = i, .column = i % 3 + 1, .stage = i > 2 ? TRIAL_STAGE_HIDDEN : TRIAL_STAGE_SHUT,
                                     .look = i == 1 ? TRIAL_MAP_MINI_BOSS : TRIAL_MAP_ROOM, .portrait = 35, .next = {-1, -1, -1, -1}};
        if (i < 7) map.link[i] = (TrialMapLink){(int16_t)i, (int16_t)(i + 1)};
    }
    map.room[0].stage = TRIAL_STAGE_PENDING;
    stand_on(TRIALS_OWNER_CATALOG, 0);
    check(TrialMap_Build(&map, pages) == TRIALS_ID_ROOM_FIRST && pages[1].child_count == 2 + 5 + 2,
          "three floors show: the open room, the framed mini-boss over it and one more room");
    check(pages[1].children[0].alpha == TRIAL_MAP_ALPHA_OPEN && pages[1].children[2].alpha == TRIAL_MAP_ALPHA_DIM &&
              strcmp(pages[1].children[2].text_key, "0035") == 0,
          "the open room is bright, and the boss ahead is dim behind its portrait");
    check(pages[0].child_count == 3 && pages[0].children[0].part.w > 0.0f && pages[0].children[0].alpha == TRIAL_MAP_ALPHA_DIM,
          "links run on a slant, and the one into the fog ends in it");
    check(pages[0].children[2].soft.top > 19.0f && pages[0].children[2].soft.rows > 0.0f, "the edge of the fog clears softly");
    g_ticked = 0;
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0, "a map that stands draws nothing anew");

    /* Up and down with no room that way peek. The camera stays between the ground and the fog. */
    const MwuiNode *row = room_row(pages, 0);
    check(row && row->step->up == TRIALS_ID_PEEK_UP && row->step->down == TRIALS_ID_PEEK_DOWN && row->step->left == 0,
          "a step past the last open room peeks");
    TrialMap_Peek(-1);
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0, "nothing lies under the ground");

    /* Four floors are won: the frontier rises, and the strip glides there in many small steps and never back. */
    for (int i = 0; i < 8; ++i) map.room[i].stage = i < 4 ? TRIAL_STAGE_FINISHED : i == 4 ? TRIAL_STAGE_PENDING : i < 7 ? TRIAL_STAGE_SHUT : TRIAL_STAGE_HIDDEN;
    map.frontier = map.focus = 4;
    (void)TrialMap_Build(&map, pages);
    const float start = room_row(pages, 4)->cells.y;
    g_ticked = 0;
    float end = 0.0f;
    int back = 0;
    settled = false;
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0, "the doors of the page shut before the strip moves");
    const int ticks = glide(&map, pages, &end, 4, &back);
    check(ticks > 10 && ticks < 60 && end > start + 40.0f && back == 0, "the strip glides up and stands");
    TrialMap_Peek(1);
    float peeked = 0.0f;
    (void)glide(&map, pages, &peeked, 4, &back);
    TrialMap_Peek(1);
    float same = 0.0f;
    (void)glide(&map, pages, &same, 4, &back);
    check(peeked > end + 20.0f && same == peeked, "a peek rises one floor and no farther than the fog lets it");
    TrialMap_EndPeek();
    (void)glide(&map, pages, &same, 4, &back);
    check(same == end, "and the camera comes back to the cursor");
    /* Under the bar of two fighters the strip stands on the lower pane. */
    map.barred = true;
    (void)TrialMap_Build(&map, pages);
    check(room_row(pages, 4)->cells.y == end + 12.0f && pages[1].children[0].soft.bottom == 213.0f, "a run for two stands lower");
    int cleared = 0, open = 0;
    for (int i = 0; i < pages[3].child_count; ++i) {
        const MwuiNode *mark = &pages[3].children[i];
        cleared += mark->done && mark->id == 0;
        open += !mark->done && mark->id == TRIALS_ID_ROOM_FIRST + 4;
    }
    check(cleared > 0 && open == 1, "a cleared room is marked solid and the open one takes its light from its row");
    map.barred = false;
    map.climb = 8;
    map.frontier = map.focus = 0;
    for (int i = 0; i < 8; ++i) map.room[i].stage = i == 0 ? TRIAL_STAGE_PENDING : i < 3 ? TRIAL_STAGE_SHUT : TRIAL_STAGE_HIDDEN;
    (void)TrialMap_Build(&map, pages);
    g_ticked = 0;
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0, "another run stands at once");
}

/* The strap opens the Options page over the tree in the steel console with the loadout of the seated player, and the cursor
 * is back on its trial when the page closes. The pages themselves and the way back run in trials_options_frame. */
static void tree_options(void) {
    const UI_ScreenDef *tree = &defs[0];
    int focus = 0;
    all_unlocks = 1;
    g_selectedLevelId = 0;
    stand_on(TRIALS_OWNER_CATALOG, 1);
    g_gameSettings.playerSettings[0].enabled = 1;
    ConsoleFrame_Set(nullptr);
    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_LEVEL_FIRST + 7, 0) == MOTECH_OK &&
              act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_OPTIONS, 0) == MOTECH_OK && top() == TRIALS_NEXT_OPTIONS && open_count == 2,
          "the strap opens the Options page over the tree");
    const ConsoleFrame *frame = ConsoleFrame_Get();
    check(frame->up && frame->fighters == 1 && frame->loadout[0].badges == 2 && frame->loadout[0].badge[0] == 205 &&
              frame->loadout[0].badge[1] == 206,
          "in the steel console with the loadout of the seated player");
    check(UI_ScreenClose(TRIALS_NEXT_OPTIONS) == MOTECH_OK && tree->build(tree->state, &focus) &&
              focus == TRIALS_ID_LEVEL_FIRST + 7,
          "the cursor is on the trial it was on");
    check(tree->build(tree->state, &focus) && focus == TRIALS_ID_LEVEL_FIRST, "a tree built anew suggests a trial again");

    ConsoleFrame_Set(nullptr);
    open_refusal = MOTECH_ERR_CONTRACT;
    check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_OPTIONS, 0) == MOTECH_ERR_CONTRACT && !ConsoleFrame_Get()->up && open_count == 1,
          "a refused Options page leaves no console behind");
    open_refusal = MOTECH_OK;

    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_LEVEL_FIRST + 7, 0) == MOTECH_OK &&
              act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_OPTIONS, 0) == MOTECH_OK,
          "the options open again");
    all_unlocks = 0;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    check(UI_ScreenClose(TRIALS_NEXT_OPTIONS) == MOTECH_OK && tree->build(tree->state, &focus) && focus == TRIALS_ID_LEVEL_FIRST,
          "a player loaded meanwhile who does not own the trial starts on the first one");
    ConsoleFrame_Set(nullptr);
    check(sounds == 0, "the strap plays no audio event of its own");
}

/* All 36 trials are on the map. The first is always open, then the finished ones and the ones they lead to. */
static void trial_map(void) {
    const UI_ScreenDef *def = &defs[0];
    TrialsCatalog catalog;
    int focus = 0;

    all_unlocks = 0;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.playerSettings[1].enabled = 1; /* the trial is played from the second seat */
    g_gameSettings.playerSettings[1].character = 7;
    g_gameSettings.controllerMode = 1;
    g_selectedLevelId = 0;
    const MwuiNode *root = def->build(def->state, &focus);
    check(root && focus == TRIALS_ID_LEVEL_FIRST && count_nodes(root, MWUI_BUTTON, TRIALS_ID_LEVEL_FIRST) == 1,
          "a new player has the cursor on the first trial, the only one that is open");
    /* The presets lead to trials 2 and 5 alone, so one player sees no more of the tree than those. */
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.stage[0] == TRIAL_STAGE_PENDING &&
              catalog.stage[2] == TRIAL_STAGE_SHUT && catalog.stage[5] == TRIAL_STAGE_SHUT &&
              catalog.stage[1] == TRIAL_STAGE_HIDDEN && catalog.stage[35] == TRIAL_STAGE_HIDDEN,
          "the tree holds only the trials the character meets");
    check(strcmp(def->text(def->state, "trials.name"), "LEVEL 0") == 0, "the map names the trial under the cursor");

    g_localPlayerProfiles[1].levelFlags[0][0] = 1;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && strcmp(open_trials(&catalog), "0.2..5..............................") == 0,
          "a finished trial opens the two it leads to");
    check(preset_row == 0 && preset_column == 7, "one player reads the preset of the character");
    check(catalog.focus == 0, "the cursor stays on the trial played last");
    g_gameSettings.counters.humanWon = 1;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.focus == 2, "a win moves the cursor to the trial it leads to");
    g_gameSettings.counters.humanWon = 0;

    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_LEVEL_FIRST + 5, 0) == MOTECH_OK &&
              strcmp(def->text(def->state, "trials.name"), "LEVEL 5") == 0,
          "moving the cursor changes the name");
    check(catalog.stage[0] == TRIAL_STAGE_FINISHED && catalog.stage[2] == TRIAL_STAGE_PENDING, "a finished trial is marked so");
    stage_level = -1;
    check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 1, 0) == MOTECH_ERR_INVALID && stage_level == -1,
          "a locked trial does not start");

    g_localPlayerProfiles[1].levelFlags[0][0] = 0;
    g_localPlayerProfiles[1].levelFlags[0][4] = 8; /* trial 35 */
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && strcmp(open_trials(&catalog), "0..................................5") == 0,
          "a link past the last trial opens nothing");
    g_selectedLevelId = 20; /* the level of a match played before */
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.focus == 0, "a locked level never holds the cursor");
    g_selectedLevelId = 99;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.focus == 0, "a level that is no trial never holds the cursor");

    g_gameSettings.controllerMode = 2;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && strcmp(open_trials(&catalog), "0...................................") == 0,
          "two players have their own finished trials");
    g_localPlayerProfiles[1].levelFlags[1][0] = 1;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.stage[2] == TRIAL_STAGE_PENDING && preset_row == 1 &&
              preset_column == 0 && catalog.stage[1] == TRIAL_STAGE_SHUT && catalog.fighters == 2,
          "two players read the two player preset and see the whole tree");

    all_unlocks = 1;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && !strchr(open_trials(&catalog), '.'), "Enable All Unlocks opens every trial");
    all_unlocks = 0;
    presets_missing = 1;
    check(G_TrialsCatalog(&catalog) == MOTECH_ERR_NOT_FOUND && def->build(def->state, &focus) == nullptr,
          "a pack without the presets is refused");
    presets_missing = 0;
    g_gameSettings.controllerMode = 0;
    check(G_TrialsCatalog(&catalog) == MOTECH_ERR_INVALID && G_TrialsCatalog(nullptr) == MOTECH_ERR_INVALID,
          "a play mode with no trials has no map");
    all_unlocks = 1;
}

static const UI_ScreenDef *def_of(int owner) {
    for (int i = 0; i < def_count; ++i)
        if (defs[i].owner == owner) return &defs[i];
    return nullptr;
}

/* The panes of rock in a tree, none for a tree that did not build. */
static int count_rock(const MwuiNode *node) {
    if (!node) return 0;
    int count = node->kind == MWUI_FILL && node->rock;
    for (int i = 0; i < node->child_count; ++i) count += count_rock(&node->children[i]);
    return count;
}

/* The words of one key of the Badges screen, empty when the screen or the key is missing. */
static const char *badge_words(const char *key) {
    const UI_ScreenDef *def = def_of(BADGES_OWNER);
    const char *words = def ? def->text(def->state, key) : nullptr;
    return words ? words : "";
}

/* Screen 16 is the cartridge's Badges screen: never blank, never an invented panel, every label a ROM string. */
static void badges(void) {
    static const char *const keys[] = {"badges.strap", "badges.name", "badges.kills", "badges.deaths", "badges.wins",
                                       "badges.medals", "badges.icons", "badges.rank"};
    static MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    const UI_ScreenDef *def = def_of(BADGES_OWNER);
    int focus = 0;
    const MwuiNode *root = def ? def->build(def->state, &focus) : nullptr;
    check(root && focus == BADGES_ID_MEDAL_FIRST && count_nodes(root, MWUI_BUTTON, BADGES_ID_MEDAL_FIRST) == BADGES_MEDAL_TOTAL,
          "Badges opens on the first of its 50 medals");
    check(def && def->backdrop == UI_BACKDROP_BLACK && count_rock(root) == 1 && strcmp(def->name, "Badges") == 0,
          "Badges is a black page with one pane of rock, named Badges");
    const int count =
        root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1280, 960}, 4.0f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    check(count > 0 && mwui_focus_step(boxes, count, focus, MWUI_DIR_RIGHT) == BADGES_ID_MEDAL_FIRST + 1 &&
              mwui_focus_step(boxes, count, focus, MWUI_DIR_DOWN) == BADGES_ID_MEDAL_FIRST + 6 &&
              mwui_focus_step(boxes, count, BADGES_ID_MEDAL_FIRST + 44, MWUI_DIR_DOWN) == BADGES_ID_MEDAL_FIRST + 48,
          "the cursor walks the grid of six columns down to the two medals of its last row");

    stand_on(BADGES_OWNER, 0);
    for (int player = -1; G_BadgesChoices(&player) == MOTECH_OK && player != 0;)
        (void)act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_PLAYER, 0);
    check(strcmp(badge_words("badges.strap"), "PLAYERS") == 0 && strcmp(badge_words("badges.name"), "SEAT 0") == 0,
          "the strap reads the cartridge PLAYERS over the first player");
    check(strcmp(badge_words("badges.kills"), "KILLS") == 0 && strcmp(badge_words("badges.kills.value"), "1") == 0 &&
              strcmp(badge_words("badges.deaths.value"), "2") == 0 && strcmp(badge_words("badges.wins.value"), "3") == 0 &&
              strcmp(badge_words("badges.medals.value"), "4/50") == 0 &&
              strcmp(badge_words("badges.icons.value"), "5/36") == 0,
          "player 1 shows the KILLS, DEATHS, WINS, MEDALS out of 50 and ICONS out of 36 of the cartridge");
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        const char *words = badge_words(keys[i]);
        int lower = 0;
        for (const char *c = words; *c; ++c) lower += *c >= 'a' && *c <= 'z';
        check(words[0] && !lower, "a Badges word is present and drawn in capitals");
    }
    check(def_of(BADGES_OWNER)->text(nullptr, "badges.kills.today") == nullptr &&
              def_of(BADGES_OWNER)->text(nullptr, "badges.shots") == nullptr,
          "an invented Badges key resolves to no word");

    check(act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_PLAYER, 0) == MOTECH_OK &&
              strcmp(badge_words("badges.name"), "SEAT 1") == 0 && strcmp(badge_words("badges.kills.value"), "101") == 0,
          "the strap steps to player 2 and their kills");
    focus = BADGES_ID_MEDAL_FIRST;
    check(def->build(def->state, &focus) && strcmp(badge_words("badges.medal"), "FIRST BLOOD") == 0,
          "a medal the player holds says what it is for");
    focus = BADGES_ID_MEDAL_FIRST + 7;
    check(def->build(def->state, &focus) && focus == BADGES_ID_MEDAL_FIRST + 7 && badge_words("badges.medal")[0] == '\0' &&
              def->text(def->state, "badges.medal"),
          "a medal the player lacks keeps the cursor and stays unnamed");
    check(act(BADGES_OWNER, MWUI_ACT_FOCUS, BADGES_ID_MEDAL_FIRST + 7, 0) == MOTECH_OK &&
              act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_MEDAL_FIRST + 7, 0) == MOTECH_OK && top() == BADGES_OWNER,
          "the cursor moves over the medals and none of them leaves the page");
    for (int i = 0; i < 3; ++i) (void)act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_PLAYER, 0);
    check(strcmp(badge_words("badges.name"), "SEAT 0") == 0, "the strap comes round to player 1");
    check(act(BADGES_OWNER, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND, "Badges refuses an id it does not own");
    check(act(BADGES_OWNER, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN && open_count == 1,
          "Badges back opens the main menu");
    check(sounds == 0, "no Badges move plays an audio event");
}

static void refusals(void) {
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = TRIALS_ID_BACK};
    check(G_MenuTrialsAction(TRIALS_OWNER_CATALOG, nullptr) == MOTECH_ERR_INVALID, "a missing action is invalid");
    check(G_MenuTrialsAction(1, &action) == MOTECH_ERR_NOT_FOUND, "an owner of another slice is not found");
    open_count = 0;
    check(act(TRIALS_OWNER_QUIT, MWUI_ACT_BACK, 0, 0) == MOTECH_ERR_NOT_FOUND, "closing a screen that is not up is an error");
}

int main(void) {
    trees();
    backdrops();
    moves();
    choices();
    rosters();
    mission_tree();
    tree_strap();
    run_map();
    tree_options();
    trial_map();
    badges();
    refusals();
    if (failures) {
        (void)fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}

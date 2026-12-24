/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Trials screens never whoosh. The four Trials screens (map 10 and 15, submenu 20020 and notice 20021) are UI_Scene trees and G_MenuTrialsAction answers their actions. Every move between them is a plain
 * open and close of the screen registry with no audio event. Only screen 25, which belongs to another slice, starts the
 * match and whooshes.
 *
 * The game's own G_MenuTrialsAction and the real trial trees run. Only what surrounds them is faked: the screen registry
 * is a recording stack, the audio events count their calls, and the controllers are a bit mask. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

enum { MAX_DEFS = 16, MAX_OPEN = 8, PAK_PROFILE = 19 };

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
static int stage_kind, stage_level, selections, selection_status, pak_trials;
void Random_SetSelectedStage(s32 kind, s32 level);
void Random_SetSelectedStage(s32 kind, s32 level) {
    stage_kind = kind;
    stage_level = level;
}
void Pak_BeginTrials(void) { ++pak_trials; }

/* The option g_enableAllUnlocks, the only one these screens read. */
MoTechEngine *Sys_Engine(void) { return nullptr; }
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    assert(strcmp(name, "g_enableAllUnlocks") == 0);
    *value = all_unlocks;
    return MOTECH_OK;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    abort();
}

s32 Defs_TestBit(void *bits, s32 index);
s32 Defs_TestBit(void *bits, s32 index) { return ((const u8 *)bits)[index / 8] >> (index % 8) & 1; }
void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
void Defs_SetBitValue(u8 *bits, s32 index, s32 value) {
    const u8 mask = (u8)(1 << (index % 8));
    bits[index / 8] = (u8)(value ? bits[index / 8] | mask : bits[index / 8] & ~mask);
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

/* The one opener of character select, which creates the state its rows act on. */
int G_MenuOpenCharacterSelect(void) {
    ++selections;
    return selection_status == MOTECH_OK ? UI_ScreenOpen(TRIALS_NEXT_CHARACTER) : selection_status;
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
int UI_ScreenRefresh(int owner) {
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

/* The Badges counts: player p reads kills 100 p + 1, deaths 100 p + 2, wins 100 p + 3, medals 10 p + 4. */
int G_BadgesStat(int player, int stat, int *value) {
    if (!value || player < 0 || player >= BADGES_PLAYERS || stat < BADGES_STAT_KILLS || stat > BADGES_STAT_MEDALS)
        return MOTECH_ERR_INVALID;
    *value = stat == BADGES_STAT_MEDALS ? 10 * player + 4 : 100 * player + 1 + stat;
    return MOTECH_OK;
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
    if (node->text_key && node->text_key[0] != MWUI_LITERAL_PREFIX && !def->text(def->state, node->text_key)) ok = 0;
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
                                 TRIALS_OWNER_NOTICE};
    char why[96] = "";
    all_unlocks = 1;
    g_gameSettings.controllerMode = 1;
    UI_ScreensTrials();
    check(def_count == 5, "four Trials screens and the Badges screen register, and no profile reset screen");
    for (int i = 0; i < def_count; ++i) {
        int focus = 0, rows = 0;
        char line[160];
        snprintf(line, sizeof line, "screen %d is registered, valid and answers every row", owners[i]);
        const int valid = defs[i].owner == owners[i] && UI_ScreenCheck(&defs[i], why, sizeof why) == MOTECH_OK;
        const MwuiNode *root = valid ? defs[i].build(defs[i].state, &focus) : nullptr;
        check(valid && root && focus > 0 && walk(&defs[i], root, &rows) && rows > 0, line);
    }
}

/* The input notice sits over the live match, the trial catalog and the trial map wear the Machine Console Frame, the
 * other pages are solid rock. */
static void backdrops(void) {
    for (int i = 0; i < def_count; ++i) {
        const int over = defs[i].owner == TRIALS_OWNER_NOTICE;
        const int console = defs[i].owner == TRIALS_OWNER_CATALOG || defs[i].owner == TRIALS_OWNER_OPTIONS;
        char line[96];
        snprintf(line, sizeof line, "screen %d backdrop is %s", defs[i].owner,
                 over ? "live" : console ? "console" : "rock");
        check(defs[i].backdrop == (over ? UI_BACKDROP_LIVE : console ? UI_BACKDROP_CONSOLE : UI_BACKDROP_ROCK), line);
    }
}

static void moves(void) {
    stand_on(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 3, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              open_count == 2 && stage_level == 3 && stage_kind == 103,
          "catalog trial opens screen 25 over the map with the level and the match kind of the trial selected");
    stand_on(TRIALS_OWNER_CATALOG, 1);
    selections = 0;
    check(act(10, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER && open_count == 1 && selections == 1,
          "catalog back opens character select with its state");
    stand_on(TRIALS_OWNER_CATALOG, 1);
    selection_status = MOTECH_ERR_NOT_FOUND;
    check(act(10, MWUI_ACT_BACK, 0, 0) == MOTECH_ERR_NOT_FOUND && top() == TRIALS_OWNER_CATALOG && open_count == 1,
          "a refused character select is reported and leaves the catalog up");
    selection_status = MOTECH_OK;
    check(act(10, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND, "catalog refuses an id it does not own");

    stand_on(TRIALS_OWNER_OPTIONS, 2);
    stage_kind = stage_level = -1;
    check(act(15, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 35, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              g_gameSettings.controllerMode == 2 && stage_level == 35 && stage_kind == 135,
          "the map of two players starts the last trial in the two player play mode");
    stand_on(TRIALS_OWNER_OPTIONS, 2);
    selections = 0;
    check(act(15, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER && selections == 1,
          "back from the map of two players opens character select with its state");
    stand_on(TRIALS_OWNER_CATALOG, 0);
    check(act(10, MWUI_ACT_ACTIVATE, 16, 0) == MOTECH_ERR_NOT_FOUND, "the catalog does not own node 16");
    check(act(30, MWUI_ACT_BACK, 0, 0) == MOTECH_ERR_NOT_FOUND, "no Trials action answers the profile reset screen 30");

    stand_on(TRIALS_OWNER_SUBMENU, 0);
    pak_trials = 0;
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_ONE_PLAYER, 0) == MOTECH_OK && top() == PAK_PROFILE &&
              g_gameSettings.controllerMode == 1 && pak_trials == 1,
          "submenu one player opens the Controller Pak profile that leads on to character select");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    selections = 0;
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_TWO_PLAYER, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER &&
              g_gameSettings.controllerMode == 2 && selections == 1,
          "submenu two players opens character select with its state");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    pads = 1;
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_TWO_PLAYER, 0) == MOTECH_OK && top() == TRIALS_OWNER_NOTICE &&
              open_count == 2 && g_gameSettings.controllerMode == 0,
          "submenu two players with one controller raises the notice");
    check(act(20021, MWUI_ACT_ACTIVATE, TRIALS_ID_OK, 0) == MOTECH_OK && top() == TRIALS_OWNER_SUBMENU && open_count == 1,
          "notice ok returns to the submenu");
    check(act(20020, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN, "submenu back opens the main menu");
    check(sounds == 0, "no Trials move plays an audio event");
}

/* The trials of a map as text, a digit for every open one and a dot for a locked one: the last digit of its number. */
static const char *open_trials(const TrialsCatalog *catalog) {
    static char text[TRIALS_LEVEL_COUNT + 1];
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) text[i] = (char)(catalog->open[i] ? '0' + i % 10 : '.');
    return text;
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
    const MwuiNode *grid = root ? &root->children[0].children[1] : nullptr;
    check(grid && grid->kind == MWUI_GRID && grid->child_count == 36 && focus == TRIALS_ID_LEVEL_FIRST,
          "a new player sees all 36 trials with the cursor on the first");
    int cells = 0, locked = 0;
    for (int i = 0; grid && i < grid->child_count; ++i) {
        char number[8];
        snprintf(number, sizeof number, "=%d", i + 1);
        cells += grid->children[i].id == TRIALS_ID_LEVEL_FIRST + i && strcmp(grid->children[i].text_key, number) == 0;
        locked += grid->children[i].disabled;
    }
    check(cells == 36 && locked == 35 && !grid->children[0].disabled, "every cell has its number and only the first is open");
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
    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_BACK, 0) == MOTECH_OK, "the back row takes the cursor");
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
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.open[2] && preset_row == 1 && preset_column == 0,
          "two players read the two player preset");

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

/* The words of one key of the Badges screen, empty when the screen or the key is missing. */
static const char *badge_words(const char *key) {
    const UI_ScreenDef *def = def_of(BADGES_OWNER);
    const char *words = def ? def->text(def->state, key) : nullptr;
    return words ? words : "";
}

/* Screen 16 is the cartridge's Badges screen: never blank, never an invented panel, every label a ROM string. */
static void badges(void) {
    static const char *const keys[] = {"badges.players", "badges.player", "badges.kills", "badges.deaths", "badges.wins",
                                       "badges.medals"};
    const UI_ScreenDef *def = def_of(BADGES_OWNER);
    int focus = 0;
    const MwuiNode *root = def ? def->build(def->state, &focus) : nullptr;
    check(root && root->child_count == 6 && focus == BADGES_ID_PLAYER, "Badges opens a tree of six rows on the player row");
    check(def && def->backdrop == UI_BACKDROP_ROCK && strcmp(def->name, "Badges") == 0, "Badges is a rock page named Badges");

    stand_on(BADGES_OWNER, 0);
    for (int player = -1; G_BadgesChoices(&player) == MOTECH_OK && player != 0;)
        (void)act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_PLAYER, 0);
    check(strcmp(badge_words("badges.players"), "PLAYERS =") == 0 && strcmp(badge_words("badges.player"), "1") == 0,
          "the player row reads the cartridge PLAYERS = and player 1");
    check(strcmp(badge_words("badges.kills"), "KILLS 1") == 0 && strcmp(badge_words("badges.deaths"), "DEATHS 2") == 0 &&
              strcmp(badge_words("badges.wins"), "WINS 3") == 0 && strcmp(badge_words("badges.medals"), "MEDALS 4/50") == 0,
          "player 1 shows the KILLS, DEATHS, WINS and MEDALS out of 50 of the cartridge");
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        const char *words = badge_words(keys[i]);
        int lower = 0;
        for (const char *c = words; *c; ++c) lower += *c >= 'a' && *c <= 'z';
        check(words[0] && !lower, "a Badges word is present and drawn in capitals");
    }
    check(def_of(BADGES_OWNER)->text(nullptr, "badges.kills.today") == nullptr &&
              def_of(BADGES_OWNER)->text(nullptr, "badges.icons") == nullptr,
          "an invented Badges key resolves to no word");

    check(act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_PLAYER, 0) == MOTECH_OK &&
              strcmp(badge_words("badges.player"), "2") == 0 && strcmp(badge_words("badges.kills"), "KILLS 101") == 0,
          "the player row steps to player 2 and their kills");
    check(act(BADGES_OWNER, MWUI_ACT_ADJUST, BADGES_ID_PLAYER, -1) == MOTECH_OK &&
              strcmp(badge_words("badges.player"), "1") == 0,
          "adjusting down steps back to player 1");
    check(act(BADGES_OWNER, MWUI_ACT_ADJUST, BADGES_ID_PLAYER, -1) == MOTECH_OK &&
              strcmp(badge_words("badges.player"), "4") == 0 && strcmp(badge_words("badges.medals"), "MEDALS 34/50") == 0,
          "adjusting down from player 1 wraps to player 4");
    for (int i = 0; i < 4; ++i) (void)act(BADGES_OWNER, MWUI_ACT_ACTIVATE, BADGES_ID_PLAYER, 0);
    check(act(BADGES_OWNER, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND, "Badges refuses an id it does not own");
    check(act(BADGES_OWNER, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN && open_count == 1,
          "Badges back opens the main menu");
    stand_on(BADGES_OWNER, 0);
    check(act(BADGES_OWNER, MWUI_ACT_ACTIVATE, TRIALS_ID_BACK, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN,
          "the Badges back row opens the main menu");
    check(sounds == 0, "no Badges move plays an audio event");
}

static void refusals(void) {
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = TRIALS_ID_BACK};
    check(G_MenuTrialsAction(TRIALS_OWNER_CATALOG, nullptr) == MOTECH_ERR_INVALID, "a missing action is invalid");
    check(G_MenuTrialsAction(1, &action) == MOTECH_ERR_NOT_FOUND, "an owner of another slice is not found");
    stand_on(TRIALS_OWNER_CATALOG, 0);
    open_count = 0;
    check(act(10, MWUI_ACT_BACK, 0, 0) == MOTECH_ERR_NOT_FOUND, "closing a screen that is not up is an error");
}

int main(void) {
    trees();
    backdrops();
    moves();
    trial_map();
    badges();
    refusals();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}

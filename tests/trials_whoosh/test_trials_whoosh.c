/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Trials screens never whoosh. The four Trials screens (catalog 10, options 15, submenu 20020 and notice 20021) are UI_Scene trees and G_MenuTrialsAction answers their actions. Every move between them is a plain
 * open and close of the screen registry with no audio event. Only screen 25, which belongs to another slice, starts the
 * match and whooshes.
 *
 * The game's own G_MenuTrialsAction and the real trial trees run. Only what surrounds them is faked: the screen registry
 * is a recording stack, the audio events count their calls, and the controllers are a bit mask. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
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
struct ResultsOptionEntry g_trialCatalogueStages[] = {STAGE(0), STAGE(1), STAGE(2), STAGE(3), STAGE(4), STAGE(5),
                                                      STAGE(6), STAGE(7), STAGE(8), STAGE(9), STAGE(10)};
static int stage_kind, stage_level, selections, selection_status, pak_trials;
void Random_SetSelectedStage(s32 kind, s32 level);
void Random_SetSelectedStage(s32 kind, s32 level) {
    stage_kind = kind;
    stage_level = level;
}
void Pak_BeginTrials(void) { ++pak_trials; }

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
}
static int act(int owner, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuTrialsAction(owner, &action);
}
static int top(void) { return open_count ? open_stack[open_count - 1] : -1; }

/* Every node of a tree: its words come back, and each focusable row is answered. */
static int walk(const UI_ScreenDef *def, const MwuiNode *node, int *rows) {
    int ok = 1;
    if (node->text_key && !def->text(def->state, node->text_key)) ok = 0;
    if (node->value_key && !def->text(def->state, node->value_key)) ok = 0;
    if (node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE || node->kind == MWUI_TABS) {
        ++*rows;
        stand_on(def->owner, 0);
        ok = ok && act(def->owner, MWUI_ACT_ACTIVATE, node->id, 0) == MOTECH_OK && sounds == 0;
    }
    for (int i = 0; i < node->child_count; ++i) ok = walk(def, &node->children[i], rows) && ok;
    return ok;
}

static void trees(void) {
    static const int owners[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS, BADGES_OWNER, TRIALS_OWNER_SUBMENU,
                                 TRIALS_OWNER_NOTICE};
    char why[96] = "";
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
              open_count == 1 && stage_level == 3 && stage_kind == 103,
          "catalog trial opens screen 25 with the level and the match kind of the trial selected");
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
    check(act(15, MWUI_ACT_ACTIVATE, TRIALS_ID_START, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              g_gameSettings.controllerMode == 2 && stage_level == 3 && stage_kind == 103,
          "options start keeps the two player trial, selects the trial it shows and opens screen 25");
    stand_on(TRIALS_OWNER_OPTIONS, 2);
    selections = 0;
    check(act(15, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER && selections == 1,
          "options back opens character select with its state");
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
    badges();
    refusals();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}

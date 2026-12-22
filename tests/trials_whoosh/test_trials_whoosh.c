/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Trials screens never whoosh. The six Trials screens (catalog 10, options 15, stats 16, reset 30, submenu 20020 and
 * notice 20021) are UI_Scene trees and G_MenuTrialsAction answers their actions. Every move between them is a plain
 * open and close of the screen registry with no audio event. Only screen 25, which belongs to another slice, starts the
 * match and whooshes.
 *
 * The game's own G_MenuTrialsAction and the real trial trees run. Only what surrounds them is faked: the screen registry
 * is a recording stack, the audio events count their calls, the controllers are a bit mask and the profile storage is a
 * counter. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

enum { MAX_DEFS = 16, MAX_OPEN = 8, PAK_PROFILE = 19, PRESET_BYTE = 13 };

static int failures;
static void check(int ok, const char *what) {
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++failures;
}

/* The game data G_MenuTrialsAction reads. */
Shared_Game g_gameSettings;
s32 g_selectedLevelId;

/* The recording screen registry. */
static UI_ScreenDef defs[MAX_DEFS];
static int def_count;
static int open_stack[MAX_OPEN];
static int open_count;
static int refreshed;
static int sounds, profile_resets, pads;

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
        if (open_stack[i] == owner) return ++refreshed, MOTECH_OK;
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
void Player_InitializeProfileSlot(s32 slot) { (void)slot; ++profile_resets; }
int G_TrialsStat(int player, int stat, int *value) {
    if (player < 0 || player >= 4 || !value) return MOTECH_ERR_INVALID;
    *value = stat == TRIALS_STAT_KILLS ? 100 + player : 200 + player;
    return MOTECH_OK;
}

/* A fresh world with exactly one screen up. */
static void stand_on(int owner, int mode) {
    open_count = 0;
    refreshed = sounds = profile_resets = 0;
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
    static const int owners[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS, TRIALS_OWNER_STATS,
                                 TRIALS_OWNER_RESET,   TRIALS_OWNER_SUBMENU, TRIALS_OWNER_NOTICE};
    char why[96] = "";
    UI_ScreensTrials();
    check(def_count == 6, "six Trials screens register");
    for (int i = 0; i < def_count; ++i) {
        int focus = 0, rows = 0;
        char line[160];
        snprintf(line, sizeof line, "screen %d is registered, valid and answers every row", owners[i]);
        const int valid = defs[i].owner == owners[i] && UI_ScreenCheck(&defs[i], why, sizeof why) == MOTECH_OK;
        const MwuiNode *root = valid ? defs[i].build(defs[i].state, &focus) : nullptr;
        check(valid && root && focus > 0 && walk(&defs[i], root, &rows) && rows > 0, line);
    }
}

/* The reset confirmation and the input notice sit over the live match, the other four are solid rock. */
static void backdrops(void) {
    for (int i = 0; i < def_count; ++i) {
        const int over = defs[i].owner == TRIALS_OWNER_RESET || defs[i].owner == TRIALS_OWNER_NOTICE;
        char line[96];
        snprintf(line, sizeof line, "screen %d backdrop is %s", defs[i].owner, over ? "live" : "rock");
        check(defs[i].backdrop == (over ? UI_BACKDROP_LIVE : UI_BACKDROP_ROCK), line);
    }
}

static void moves(void) {
    stand_on(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 3, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              open_count == 1 && g_selectedLevelId == 3,
          "catalog trial opens screen 25 with the trial selected");
    stand_on(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER && open_count == 1,
          "catalog back opens character select");
    check(act(10, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND, "catalog refuses an id it does not own");

    int rules = -1, level = -1, player = -1;
    stand_on(TRIALS_OWNER_OPTIONS, 2);
    G_TrialsChoices(&rules, &level, &player);
    act(15, MWUI_ACT_ADJUST, TRIALS_ID_RULES, -rules); /* the tree walk left the choice anywhere: back to zero */
    check(act(15, MWUI_ACT_ADJUST, TRIALS_ID_RULES, -1) == MOTECH_OK, "options rules turn left");
    G_TrialsChoices(&rules, &level, &player);
    check(rules == TRIALS_RULES_COUNT - 1, "options rules wrap below zero to the last rule set");
    check(act(15, MWUI_ACT_ACTIVATE, TRIALS_ID_START, 0) == MOTECH_OK && top() == TRIALS_NEXT_MATCH_START &&
              ((unsigned char *)&g_gameSettings)[PRESET_BYTE] == TRIALS_RULES_COUNT,
          "options start sets the preset and opens screen 25");
    stand_on(TRIALS_OWNER_OPTIONS, 2);
    check(act(15, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER, "options back opens character select");

    stand_on(TRIALS_OWNER_STATS, 0);
    G_TrialsChoices(&rules, &level, &player);
    act(16, MWUI_ACT_ADJUST, TRIALS_ID_PLAYER, -player); /* back to player one */
    stand_on(TRIALS_OWNER_STATS, 0);
    check(act(16, MWUI_ACT_ADJUST, TRIALS_ID_PLAYER, -1) == MOTECH_OK && refreshed == 1, "stats player tab refreshes");
    G_TrialsChoices(&rules, &level, &player);
    check(player == 3, "stats player tab wraps below zero to player four");
    check(act(16, MWUI_ACT_ACTIVATE, TRIALS_ID_RESET, 0) == MOTECH_OK && top() == TRIALS_OWNER_RESET && open_count == 2,
          "stats reset raises the confirmation over the stats");
    check(act(30, MWUI_ACT_ACTIVATE, TRIALS_ID_NO, 0) == MOTECH_OK && top() == TRIALS_OWNER_STATS && open_count == 1 &&
              profile_resets == 0,
          "reset no returns to the stats and clears nothing");
    act(16, MWUI_ACT_ACTIVATE, TRIALS_ID_RESET, 0);
    check(act(30, MWUI_ACT_ACTIVATE, TRIALS_ID_YES, 0) == MOTECH_OK && profile_resets == 4 && top() == TRIALS_NEXT_MAIN &&
              open_count == 1,
          "reset yes clears four profiles and opens the main menu");
    stand_on(TRIALS_OWNER_STATS, 0);
    check(act(16, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN, "stats back opens the main menu");

    stand_on(TRIALS_OWNER_SUBMENU, 0);
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_ONE_PLAYER, 0) == MOTECH_OK && top() == PAK_PROFILE &&
              g_gameSettings.controllerMode == 1,
          "submenu one player opens the Controller Pak profile");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_TWO_PLAYER, 0) == MOTECH_OK && top() == TRIALS_NEXT_CHARACTER &&
              g_gameSettings.controllerMode == 2,
          "submenu two players opens character select");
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
    refusals();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}

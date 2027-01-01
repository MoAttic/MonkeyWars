/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Trials screens never whoosh. The Trials screens (map 10 and 15, list 20020, notice 20021 and quit 20047) are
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
#include "FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "audio/s_events.h"
#include "input/in_pad.h"
#include "motech/status.h"
#include "ui/mwui_input.h"
#include "ui/prompt_line.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/map_graph.h"
#include "ui/screens/select_state.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trial_tree.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

enum { MAX_DEFS = 16, MAX_OPEN = 8 };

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
struct Profile g_localPlayerProfiles[IN_PLAYERS];
Shared_World g_world;
s32 g_selectedLevelId;
static int all_unlocks;
static int stage_kind, stage_level, selections, selection_status, open_refusal;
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
    Com_Text(name, (size_t)capacity, "level %d", (int)level);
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

/* The one way to the match of a trial. */
int G_PauseOpenMatchup(void) {
    return UI_ScreenOpen(TRIALS_OWNER_MATCHUP);
}

/* The start of the match of a trial for two, from its map. */
static int map_starts;
int G_PauseStartTrial(void) {
    ++map_starts;
    return MOTECH_OK;
}

/* The one opener of the screens that choose the players. */
int G_PlayerFlowOpen(PlayerFlowMode mode) {
    assert(mode == PLAYER_FLOW_TRIAL);
    return UI_ScreenOpen(HEADCOUNT_SCREEN);
}

/* Time Trial and Frag Fest stay locked here, so nothing enters them. */
int Frontend_UnlockedTrialModes(void) {
    return 0;
}
void Frontend_SeatOnePlayer(void) {
    assert(false);
}
void Frontend_SeatCatalogPlayer(void) {
    assert(false);
}
void *Scene_GetBlLevelData(Shared_World *world, s32 level);
void *Scene_GetBlLevelData(Shared_World *world, s32 level) {
    (void)world;
    (void)level;
    assert(false);
    return nullptr;
}
void Fighter_Seat(Shared_PlayerSettingsRecord *record, int number) {
    (void)record;
    (void)number;
    assert(false);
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
s32 Fighter_RosterRow(s32 key) {
    (void)key;
    return 0;
}

/* The state the Trial chosen goes to. */
static UI_SelectState select_state;
UI_SelectState *UI_SelectStateGet(void) { return &select_state; }
static bool settled = true;
bool UI_SceneSettled(int layer) {
    (void)layer;
    return settled;
}

/* A fresh world with exactly one screen up. */
static void stand_on(int owner, int mode) {
    G_TrialsMapClosed(); /* as the router says when a map closes */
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

/* Every node of a tree: its words come back, each focusable row is answered and a disabled one is refused. */
static int walk(const UI_ScreenDef *def, const MwuiNode *node, int *rows) {
    int ok = 1;
    if (node->kind != MWUI_IMAGE && node->text_key && node->text_key[0] != MWUI_LITERAL_PREFIX && !def->text(def->state, node->text_key)) ok = 0;
    if (node->value_key && !def->text(def->state, node->value_key)) ok = 0;
    if (node->kind == MWUI_BUTTON || node->kind == MWUI_CHOICE || node->kind == MWUI_TABS) {
        ++*rows;
        stand_on(def->owner, 1);
        ok = ok && act(def->owner, MWUI_ACT_ACTIVATE, node->id, 0) == (node->disabled ? MOTECH_ERR_UNSUPPORTED : MOTECH_OK) &&
             sounds == 0;
    }
    for (int i = 0; i < node->child_count; ++i) ok = walk(def, &node->children[i], rows) && ok;
    return ok;
}

static void trees(void) {
    static const int owners[] = {TRIALS_OWNER_CATALOG, TRIALS_OWNER_OPTIONS, TRIALS_OWNER_SUBMENU,
                                 TRIALS_OWNER_NOTICE, TRIALS_OWNER_QUIT, TRIALS_OWNER_INTRO};
    char why[96] = "";
    all_unlocks = 1;
    g_gameSettings.controllerMode = 1;
    UI_ScreensTrials();
    check(def_count == 6, "six Trials screens register, and no page of their own for the players");
    select_state.trial = (UI_SelectTrial){.campaign = {.title = "THE ARENA", .seats = 2}, .count = {1, 1}};
    for (int i = 0; i < def_count; ++i) {
        int focus = 0, rows = 0;
        char line[160];
        Com_Text(line, sizeof line, "screen %d is registered, valid and answers every row", owners[i]);
        const int valid = defs[i].owner == owners[i] && UI_ScreenCheck(&defs[i], why, sizeof why) == MOTECH_OK;
        const MwuiNode *root = valid ? defs[i].build(defs[i].state, &focus) : nullptr;
        check(valid && root && focus > 0 && walk(&defs[i], root, &rows) && rows > 0, line);
    }
}

/* The input notice sits over the live match and the other pages stand on the rock. The mission tree
   is black around its steel and shows the rock in its glass alone. */
static void backdrops(void) {
    for (int i = 0; i < def_count; ++i) {
        const int owner = defs[i].owner;
        const bool black = owner == TRIALS_OWNER_CATALOG || owner == TRIALS_OWNER_OPTIONS || owner == TRIALS_OWNER_INTRO;
        const bool over = owner == TRIALS_OWNER_NOTICE || owner == TRIALS_OWNER_QUIT;
        const int want = over ? UI_BACKDROP_LIVE : black ? UI_BACKDROP_BLACK : UI_BACKDROP_ROCK;
        char line[96];
        Com_Text(line, sizeof line, "screen %d backdrop is %s", defs[i].owner,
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

/* The rule of the owner on the mission tree of one: a step and the pointer choose a stage, which the preview shows at once, one tap on any stage goes on to
 * its matchup, and no drawer ever comes out. The chosen stage stays however often the page is built. */
static void taps(int map, int mode) {
    const UI_ScreenDef *page = map == TRIALS_OWNER_CATALOG ? &defs[0] : &defs[1];
    const int stage = TRIALS_ID_LEVEL_FIRST + 7, other = TRIALS_ID_LEVEL_FIRST + 20;
    int focus = 0;
    all_unlocks = 1;
    stand_on(map, mode);
    stage_level = -1;
    g_ticked = 0;
    check(act(map, MWUI_ACT_FOCUS, stage, 0) == MOTECH_OK && g_ticked == 1 && strcmp(G_TrialsName(), "LEVEL 7") == 0 && page->build(page->state, &focus) && focus == stage,
          "a step moves the cursor and builds the page, whose preview has the stage at once");
    const MwuiAction hover = {.kind = MWUI_ACT_FOCUS, .id = other, .hovers = true};
    check(G_MenuTrialsAction(map, &hover) == MOTECH_OK && g_ticked == 2 && strcmp(G_TrialsName(), "LEVEL 20") == 0 && top() == map && stage_level == -1,
          "the pointer does the same and starts nothing");
    check(act(map, MWUI_ACT_ACTIVATE, stage, 0) == MOTECH_OK && top() == TRIALS_OWNER_MATCHUP && open_count == 2 && stage_level == 7 && stage_kind == 107,
          "one tap on a stage goes on to its matchup");
    check(!TrialDrawer_Shows(), "with no drawer");
    check(UI_ScreenClose(TRIALS_OWNER_MATCHUP) == MOTECH_OK && page->build(page->state, &focus) && focus == stage, "back from it the cursor is on that stage");
    stand_on(map, mode);
    check(page->build(page->state, &focus) && focus == TRIALS_ID_LEVEL_FIRST, "a map that opens suggests a trial");
    check(act(map, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_OWNER_QUIT, "and back asks whether to leave");
    check(sounds == 0, "no tap plays an audio event of its own");
}

/* The map of two laid out in a window. */
typedef struct PairPage {
    MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    int count, focus;
    MwuiRect fighter[2], arena;
    int fighters, arenas, colons;
    const MwuiBox *enter, *back, *name;
} PairPage;

/* The words of a node, nullptr for a picture and for a node with none. */
static const char *said_by(const UI_ScreenDef *def, const MwuiNode *node) {
    if (node->kind == MWUI_IMAGE || node->text_key == nullptr) return nullptr;
    return node->text_key[0] == MWUI_LITERAL_PREFIX ? node->text_key + 1 : def->text(def->state, node->text_key);
}

/* Builds the map with the cursor where it was and lays it out. */
static void lay_pair(const UI_ScreenDef *def, float w, float h, PairPage *page) {
    const MwuiNode *root = def->build(def->state, &page->focus);
    page->count = root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, w, h}, h / 240.0f, page->boxes, MWUI_HIT_MAX_BOXES) : 0;
    page->fighters = page->arenas = page->colons = 0;
    page->enter = page->back = page->name = nullptr;
    for (int i = 0; i < page->count; ++i) {
        const MwuiBox *box = &page->boxes[i];
        const MwuiNode *node = box->node;
        const char *text = said_by(def, node);
        if (node->kind == MWUI_VIEWPORT && node->window == MWUI_WINDOW_ARENA) {
            page->arena = box->rect;
            ++page->arenas;
        } else if (node->kind == MWUI_VIEWPORT && page->fighters < 2) {
            page->fighter[page->fighters++] = box->rect;
        }
        if (!text) continue;
        page->colons += strchr(text, ':') != nullptr;
        if (strcmp(text, "ENTER MATCH") == 0) page->enter = box;
        if (strcmp(text, "GO BACK") == 0) page->back = box;
        if (strcmp(text, G_TrialsName()) == 0) page->name = box;
    }
}

/* Tells whether a box covers some cells of the page to a pixel, held to a side of a page as wide as the window. */
static bool on_cells(MwuiRect box, MwuiCells cells, bool right, float w, float h) {
    const float cell = h / (float)MWUI_PAGE_ROWS, left = right ? w - ((float)MWUI_PAGE_COLUMNS - cells.x) * cell : cells.x * cell;
    return fabsf(box.x0 - left) <= 1.5f && fabsf(box.x1 - left - cells.w * cell) <= 1.5f && fabsf(box.y0 - cells.y * cell) <= 1.5f &&
           fabsf(box.y1 - (cells.y + cells.h) * cell) <= 1.5f;
}

/* Tells whether the middle of a row is in some cells of the right console. */
static bool in_right(const MwuiBox *row, float top, float foot, float w, float h) {
    const float cell = h / (float)MWUI_PAGE_ROWS, y = 0.5f * (row->rect.y0 + row->rect.y1);
    return row->rect.x0 >= w - 84.0f * cell - 1.0f && row->rect.x1 <= w - 18.0f * cell + 1.0f && y > top * cell && y < foot * cell;
}

/* Steps the drawer until it rests. The two fighters keep their boxes at every step. */
static int slide_pair(const UI_ScreenDef *def, float w, float h, PairPage *page) {
    static const MwuiWiden every = {0};
    int ticks = 0, still = 1;
    for (bool moved = true; moved && ticks < 300; ++ticks) {
        const MwuiRect before[2] = {page->fighter[0], page->fighter[1]};
        moved = TrialDrawer_Step(1.0 / 60.0, mwui_square_columns(w, h, &every)).moved;
        lay_pair(def, w, h, page);
        still = still && page->fighters == 2 && memcmp(before, page->fighter, sizeof before) == 0;
    }
    check(still && ticks < 300, "both fighters stand still while the drawer slides");
    return ticks;
}

/* The rule of the owner on a map of two: each fighter has a whole window at all times. Moving the cursor leaves the drawer away, and a tap on a stage
 * slides it out with ENTER MATCH and GO BACK over the preview of the stage. GO BACK and back lead to the map, and ENTER MATCH alone starts. */
static void pair_map(int map, float w, float h) {
    static PairPage page;
    const UI_ScreenDef *def = map == TRIALS_OWNER_CATALOG ? &defs[0] : &defs[1];
    const int stage = TRIALS_ID_LEVEL_FIRST + 7, other = TRIALS_ID_LEVEL_FIRST + 20;
    static const MwuiCells upper = {18, 15, 66, 79}, lower = {18, 128, 66, 79}, preview = {200, 128, 66, 44};
    all_unlocks = 1;
    stand_on(map, 2);
    map_starts = 0;
    stage_level = -1;
    page.focus = 0;
    check(act(map, MWUI_ACT_FOCUS, stage, 0) == MOTECH_OK, "a step moves the cursor on a map of two");
    lay_pair(def, w, h, &page);
    (void)slide_pair(def, w, h, &page);
    check(!TrialDrawer_Shows() && !page.enter && !page.back && page.arenas == 0 && page.focus == stage, "and leaves the drawer away");
    const MwuiAction hover = {.kind = MWUI_ACT_FOCUS, .id = other, .hovers = true};
    check(G_MenuTrialsAction(map, &hover) == MOTECH_OK && !TrialDrawer_Shows() && strcmp(G_TrialsName(), "LEVEL 20") == 0, "so does the pointer");
    check(page.fighters == 2 && on_cells(page.fighter[0], upper, false, w, h) && on_cells(page.fighter[1], lower, false, w, h),
          "one fighter fills the upper left window and the other one the lower left");

    for (int way = 0; way < 2; ++way) {
        check(act(map, MWUI_ACT_ACTIVATE, stage, 0) == MOTECH_OK && TrialDrawer_IsOut() && top() == map && open_count == 1 && map_starts == 0,
              "a tap on a stage slides the drawer out over the map and opens no page");
        check(slide_pair(def, w, h, &page) > 5, "in more than one step");
        check(page.enter && page.back && page.enter->focusable && page.back->focusable && in_right(page.enter, 15, 95, w, h) && in_right(page.back, 15, 95, w, h) &&
                  page.enter->rect.y1 <= page.back->rect.y0 + 1.0f,
              "ENTER MATCH stands over GO BACK in the upper right window");
        check(page.arenas == 1 && on_cells(page.arena, preview, true, w, h) && page.name && in_right(page.name, 172, 207, w, h),
              "and the arena over the name of the stage in the lower right one");
        check(page.colons == 0, "no words of the page have a colon");
        check(page.fighters == 2 && on_cells(page.fighter[0], upper, false, w, h) && on_cells(page.fighter[1], lower, false, w, h), "the fighters have their windows still");
        if (!page.enter || !page.back) return;
        const int enter = page.enter->node->id, back = page.back->node->id;
        check(page.focus == enter, "the cursor is on ENTER MATCH");
        MwuiNav nav = {.focus = enter};
        const MwuiAction down = mwui_nav_input(&nav, page.boxes, page.count, MWUI_IN_DOWN, 0, 0), up = mwui_nav_input(&nav, page.boxes, page.count, MWUI_IN_UP, 0, 0);
        check(down.id == back && up.id == enter && mwui_nav_input(&nav, page.boxes, page.count, MWUI_IN_LEFT, 0, 0).kind == MWUI_ACT_NONE,
              "a step down leads to GO BACK, one up back, and none out of the drawer");

        check(G_MenuTrialsAction(map, &hover) == MOTECH_OK && strcmp(G_TrialsName(), "LEVEL 7") == 0, "the pointer over another stage chooses none");
        lay_pair(def, w, h, &page);
        check(page.focus == enter, "and the cursor stays in the drawer");
        page.focus = back;
        lay_pair(def, w, h, &page);
        check(page.focus == back, "a page built anew leaves it on GO BACK");
        check(act(map, MWUI_ACT_FOCUS, back, 0) == MOTECH_OK && TrialDrawer_IsOut(), "where the cursor alone does nothing");
        check(act(map, MWUI_ACT_ACTIVATE, other, 0) == MOTECH_OK && TrialDrawer_IsOut() && strcmp(G_TrialsName(), "LEVEL 20") == 0, "a tap on another stage shows that one");
        lay_pair(def, w, h, &page);
        check(page.focus == enter, "with the cursor on ENTER MATCH");

        check((way == 0 ? act(map, MWUI_ACT_ACTIVATE, back, 0) : act(map, MWUI_ACT_BACK, 0, 0)) == MOTECH_OK && !TrialDrawer_IsOut() && top() == map && open_count == 1,
              way == 0 ? "GO BACK slides the drawer in and stays on the map" : "and so does back");
        (void)slide_pair(def, w, h, &page);
        check(!TrialDrawer_Shows() && !page.enter && !page.back && page.focus == other && map_starts == 0 && stage_level == -1, "no match starts, and the cursor is on the stage again");
    }

    check(act(map, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 35, 0) == MOTECH_OK && stage_level == -1, "a stage is chosen");
    lay_pair(def, w, h, &page);
    check(page.enter && act(map, MWUI_ACT_ACTIVATE, page.enter->node->id, 0) == MOTECH_OK && map_starts == 1 && stage_level == 35 && stage_kind == 135 && open_count == 1 &&
              g_gameSettings.controllerMode == 2,
          "ENTER MATCH starts its match in the play mode of two with no page between");
    check(sounds == 0, "none of it plays an audio event of its own");
    G_TrialsMapClosed();
}

static void moves(void) {
    stand_on(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_LEVEL_FIRST + 3, 0) == MOTECH_OK && top() == TRIALS_OWNER_MATCHUP &&
              open_count == 2 && stage_level == 3 && stage_kind == 103,
          "catalog trial starts its match over the map with the level and the match kind of the trial selected");
    quit_question(TRIALS_OWNER_CATALOG, 1);
    check(act(10, MWUI_ACT_ACTIVATE, 9999, 0) == MOTECH_ERR_NOT_FOUND, "catalog refuses an id it does not own");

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
    assert(G_TrialsList(&list) == MOTECH_OK);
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

/* Chooses an entry of the list, which stands alone. A disabled one is taken behind its row. */
static void choose_place(int place) {
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    const int chosen = G_TrialsListDisabled(place) ? G_TrialsChoose(place)
                                                   : act(TRIALS_OWNER_SUBMENU, MWUI_ACT_ACTIVATE, TRIALS_ID_LIST_FIRST + place, 0);
    assert(chosen == MOTECH_OK);
}

/* Chooses an entry and sets the game to it for its players. The page that asked for them stays under a notice. */
static bool prepare(int place, int humans, int bots) {
    bool ready = false;
    choose_place(place);
    assert(top() == HEADCOUNT_SCREEN && open_count == 1);
    return G_TrialsPrepare((Headcount){humans, bots}, &ready) == MOTECH_OK && ready;
}

/* The list of the Trials, who plays and where each choice leads. */
static void choices(void) {
    const UI_SelectTrial *trial = &select_state.trial;
    enum { ARENA, NETHERSCAPE, TRIALS };
    select_state.trial = (UI_SelectTrial){0};
    check(strcmp(titles(), "THE ARENA,THE NETHERSCAPE") == 0, "the list names The Arena and The Netherscape alone");
    choose_place(ARENA); /* the page opens on the Trial chosen last */
    int focus = 0;
    const MwuiNode *root = page_of(TRIALS_OWNER_SUBMENU, &focus);
    check(root && focus == TRIALS_ID_LIST_FIRST && root->child_count == TRIALS + 2 &&
              root->children[ARENA].id == TRIALS_ID_LIST_FIRST && root->children[NETHERSCAPE].id == TRIALS_ID_LIST_FIRST + NETHERSCAPE &&
              root->children[TRIALS].kind == MWUI_SPACER && root->children[TRIALS + 1].id == TRIALS_ID_BACK,
          "the page opens on The Arena and holds the two Trials and, apart from them, Go Back alone");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    check(act(20020, MWUI_ACT_ACTIVATE, TRIALS_ID_LIST_FIRST + TRIALS, 0) == MOTECH_ERR_NOT_FOUND && top() == TRIALS_OWNER_SUBMENU &&
              open_count == 1,
          "the list refuses a row past its end and opens nothing");

    /* The list leads to the players, who start the Trial. */
    HeadcountChoice choice;
    choose_place(ARENA);
    check(top() == HEADCOUNT_SCREEN && open_count == 1, "a Trial asks how many play first");
    check(G_TrialsSeats(&choice) == MOTECH_OK && choice.limits.min_total == 1 && choice.limits.max_total == 2 &&
              choice.limits.min_humans == 1 && choice.count.humans == 1 && choice.count.bots == 0,
          "one or two with a human among them, and a count nobody chose stands for one player");
    check(prepare(ARENA, 1, 0) && open_count == 1 && g_gameSettings.controllerMode == 1 && trial->count.humans == 1 &&
              trial->count.bots == 0,
          "The Arena is set for one player");
    check(prepare(ARENA, 1, 1) && g_gameSettings.controllerMode == 2 && trial->count.bots == 1, "a human and a bot play it as two");
    check(G_TrialsSeats(&choice) == MOTECH_OK && choice.count.humans == 1 && choice.count.bots == 1, "and are there next time");
    bool ready = true;
    choose_place(ARENA);
    pads = 1;
    check(G_TrialsPrepare((Headcount){2, 0}, &ready) == MOTECH_OK && !ready && top() == TRIALS_OWNER_NOTICE && open_count == 2 &&
              g_gameSettings.controllerMode == 0 && strcmp(words(20021, "trials.notice.body"), "NO CONTROLLER") == 0,
          "two humans with one controller raise the notice");
    check(act(20021, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == HEADCOUNT_SCREEN, "and back returns to the page under it");
    check(G_TrialsPrepare((Headcount){1, 1}, &ready) == MOTECH_OK && ready && g_gameSettings.controllerMode == 2,
          "a bot needs no controller");
    check(prepare(ARENA, 2, 0) && g_gameSettings.controllerMode == 2 && trial->count.humans == 2, "two humans play with two");

    check(prepare(NETHERSCAPE, 1, 0) && trial->campaign.roster == TRIALS_ROSTER_ANY &&
              strcmp(trial->campaign.graph, "netherscape") == 0 && g_gameSettings.controllerMode == 5,
          "The Netherscape is set in the play mode of a run");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    check(act(20020, MWUI_ACT_BACK, 0, 0) == MOTECH_OK && top() == TRIALS_NEXT_MAIN, "back from the list opens the main menu");

    focus = 0;
    root = page_of(TRIALS_OWNER_SUBMENU, &focus);
    check(root && focus == TRIALS_ID_LIST_FIRST + ARENA, "after a disabled Trial the page opens on the first one that can be chosen");
    check(G_TrialsList(nullptr) == MOTECH_ERR_INVALID && G_TrialsSeats(nullptr) == MOTECH_ERR_INVALID,
          "a missing destination is refused");
    check(sounds == 0, "no choice plays an audio event");
}

/* Sends a pointer event to the middle of a row. */
static MwuiAction point(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiBox *row, MoTechPointerEventKind kind) {
    static uint64_t serial;
    const MoTechPointerEvent event = {.serial = ++serial, .kind = kind, .button = MOTECH_POINTER_PRIMARY,
                                      .point = {(row->rect.x0 + row->rect.x1) * 0.5f, (row->rect.y0 + row->rect.y1) * 0.5f},
                                      .wheel = kind == MOTECH_POINTER_WHEEL};
    MwuiAction action;
    check(mwui_nav_pointer(nav, boxes, count, mwui_theme_shared(), 2.0f, &event, &action) == MOTECH_OK, "the list takes the pointer");
    return action;
}

/* The Netherscape stands greyed in the list: no key, button or pointer focuses or starts it, and The Arena starts as before. */
static void disabled_trial(void) {
    static MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    enum { ARENA_ID = TRIALS_ID_LIST_FIRST, NETHERSCAPE_ID };
    static const MoTechPointerEventKind clicks[] = {MOTECH_POINTER_MOVE, MOTECH_POINTER_PRESS, MOTECH_POINTER_RELEASE, MOTECH_POINTER_WHEEL};
    choose_place(0);
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    int focus = 0;
    const MwuiNode *root = page_of(TRIALS_OWNER_SUBMENU, &focus);
    const int count = root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1280, 960}, 2.0f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    const MwuiBox *arena = nullptr, *netherscape = nullptr;
    for (int i = 0; i < count; ++i) {
        arena = boxes[i].node->id == ARENA_ID ? &boxes[i] : arena;
        netherscape = boxes[i].node->id == NETHERSCAPE_ID ? &boxes[i] : netherscape;
    }
    assert(arena && netherscape);
    check(focus == ARENA_ID && arena->focusable && !arena->node->disabled && netherscape->node->disabled && !netherscape->focusable &&
              strcmp(netherscape->node->text_key + 1, "THE NETHERSCAPE") == 0 && netherscape->rect.y1 > netherscape->rect.y0,
          "The Netherscape is in view as a disabled row under The Arena");

    MwuiNav nav = {.focus = focus};
    MwuiAction action = mwui_nav_input(&nav, boxes, count, MWUI_IN_DOWN, 0.0f, 0.0f);
    check(action.kind == MWUI_ACT_FOCUS && nav.focus == TRIALS_ID_BACK, "a step down from The Arena passes them to Go Back");
    action = mwui_nav_input(&nav, boxes, count, MWUI_IN_UP, 0.0f, 0.0f);
    check(action.kind == MWUI_ACT_FOCUS && nav.focus == ARENA_ID, "and a step up from Go Back passes them to The Arena");
    static const int from[] = {ARENA_ID, NETHERSCAPE_ID, TRIALS_ID_BACK};
    const float x = (netherscape->rect.x0 + netherscape->rect.x1) * 0.5f, y = (netherscape->rect.y0 + netherscape->rect.y1) * 0.5f;
    bool passed = true;
    for (size_t i = 0; i < sizeof from / sizeof from[0]; ++i) {
        for (int in = MWUI_IN_UP; in <= MWUI_IN_NEXT_PAGE; ++in) {
            nav = (MwuiNav){.focus = from[i]};
            action = mwui_nav_input(&nav, boxes, count, (MwuiInput)in, x, y);
            passed = passed && nav.focus != NETHERSCAPE_ID && action.id != NETHERSCAPE_ID;
        }
    }
    check(passed, "no input of a keyboard or a gamepad reaches them, even from a cursor that stood there");

    nav = (MwuiNav){.focus = ARENA_ID};
    passed = true;
    for (size_t i = 0; i < sizeof clicks / sizeof clicks[0]; ++i)
        passed = point(&nav, boxes, count, netherscape, clicks[i]).kind == MWUI_ACT_NONE && nav.focus == ARENA_ID && passed;
    check(passed, "a mouse over them, a click and a wheel do nothing and leave the cursor on The Arena");

    TrialsList list;
    check(act(TRIALS_OWNER_SUBMENU, MWUI_ACT_ACTIVATE, NETHERSCAPE_ID, 0) == MOTECH_ERR_UNSUPPORTED && top() == TRIALS_OWNER_SUBMENU &&
              open_count == 1 && G_TrialsList(&list) == MOTECH_OK && list.place == 0,
          "the list refuses to start them, stays open and keeps the Trial chosen last");

    nav = (MwuiNav){.focus = TRIALS_ID_BACK};
    action = point(&nav, boxes, count, arena, MOTECH_POINTER_MOVE);
    check(action.kind == MWUI_ACT_FOCUS && nav.focus == ARENA_ID, "a mouse over The Arena focuses it");
    (void)point(&nav, boxes, count, arena, MOTECH_POINTER_PRESS);
    action = point(&nav, boxes, count, arena, MOTECH_POINTER_RELEASE);
    check(action.kind == MWUI_ACT_ACTIVATE && action.id == ARENA_ID && G_MenuTrialsAction(TRIALS_OWNER_SUBMENU, &action) == MOTECH_OK &&
              top() == HEADCOUNT_SCREEN && open_count == 1,
          "a click on The Arena asks who plays it");
    stand_on(TRIALS_OWNER_SUBMENU, 0);
    action = mwui_nav_input(&nav, boxes, count, MWUI_IN_ACCEPT, 0.0f, 0.0f);
    bool ready = false;
    check(action.kind == MWUI_ACT_ACTIVATE && action.id == ARENA_ID && G_MenuTrialsAction(TRIALS_OWNER_SUBMENU, &action) == MOTECH_OK &&
              top() == HEADCOUNT_SCREEN && G_TrialsPrepare((Headcount){1, 0}, &ready) == MOTECH_OK && ready &&
              g_gameSettings.controllerMode == 1 && select_state.trial.campaign.graph[0] == '\0',
          "and accept on it sets the game to the campaign of the cartridge");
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
          "The Netherscape shows everyone who is unlocked");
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
    MwuiRect alone[TRIALS_LEVEL_COUNT] = {0};

    g_gameSettings.controllerMode = 1;
    all_unlocks = 1;
    const MwuiNode *root = def->build(def->state, &focus);
    const int count =
        root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1280, 960}, 4.0f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    check(root && count_nodes(root, MWUI_MARK, TRIALS_ID_LEVEL_FIRST) == TRIALS_LEVEL_COUNT - 4 &&
              count_nodes(root, MWUI_FILL, TRIALS_ID_LEVEL_FIRST) == 2 * 4,
          "every open stage has its mark, and the four bosses a light for the cursor and one for the pointer");
    check(count > 0 && count_nodes(root, MWUI_BUTTON, TRIALS_ID_LEVEL_FIRST) == TRIALS_LEVEL_COUNT,
          "the whole tree is laid out with a row for each of the 36 stages");
    for (int i = 0; i < count; ++i) {
        const MwuiBox *box = &boxes[i];
        if (!box->focusable || box->node->id < TRIALS_ID_LEVEL_FIRST) continue;
        const float x = (box->rect.x0 + box->rect.x1) * 0.5f, y = (box->rect.y0 + box->rect.y1) * 0.5f;
        distinct = distinct && mwui_hit(boxes, count, x, y) == box->node->id;
        alone[box->node->id - TRIALS_ID_LEVEL_FIRST] = box->rect;
        inside = inside && box->rect.x0 >= 0 && box->rect.y0 >= 0 && box->rect.x1 <= 1280 && box->rect.y1 <= 960;
    }
    check(distinct && inside, "each stage is on the page and takes the pointer at its own place");
    check(count_nodes(root, MWUI_VIEWPORT, 1) == 2, "one player has a fighter in one bay and the arena of the stage in the other");
    check(strcmp(def->text(def->state, "trials.heading"), "TRIAL OF BASTILLE") == 0, "the tree is headed by the character");

    /* A trial for two: a fighter in each window on the left, and the tree as large as that of one. */
    g_gameSettings.controllerMode = 2;
    G_TrialsMapClosed();
    root = def->build(def->state, &focus);
    const int pair =
        root ? mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 1920, 1080}, 4.5f, boxes, MWUI_HIT_MAX_BOXES) : -1;
    MwuiRect fighter[2] = {{0}};
    int full = 0;
    for (int i = 0; i < pair; ++i) {
        const int id = boxes[i].node->id;
        if (id == TRIALS_ID_VIEW_UPPER || id == TRIALS_ID_VIEW_SECOND) fighter[id == TRIALS_ID_VIEW_SECOND] = boxes[i].rect;
        if (!boxes[i].focusable || id < TRIALS_ID_LEVEL_FIRST) continue;
        const MwuiRect at = boxes[i].rect, one = alone[id - TRIALS_ID_LEVEL_FIRST];
        full += fabsf(at.y0 / 1080.0f - one.y0 / 960.0f) < 0.002f && fabsf(at.y1 / 1080.0f - one.y1 / 960.0f) < 0.002f &&
                fabsf((at.x1 - at.x0) / 1080.0f - (one.x1 - one.x0) / 960.0f) < 0.002f;
    }
    check(full == TRIALS_LEVEL_COUNT, "the tree of two fighters is as large as the one of a lone fighter, stage by stage");
    check(pair > 0 && count_nodes(root, MWUI_VIEWPORT, 1) == 2 && fighter[0].x0 == fighter[1].x0 && fighter[0].x1 == fighter[1].x1 &&
              fighter[1].y0 > fighter[0].y1,
          "the fighters stand one over the other, each in a window of its own");
    check(strcmp(G_TrialsGoal(), "GOAL 100 OF 0 IN 2") == 0, "the game says the goal in capitals");
    stand_on(TRIALS_OWNER_CATALOG, 2); /* a step builds the page that stands */
    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_LEVEL_FIRST + 7, 0) == MOTECH_OK && strcmp(G_TrialsGoal(), "GOAL 107 OF 7 IN 2") == 0,
          "and follows the picked trial");
    G_TrialsMapClosed();
    g_gameSettings.controllerMode = 1;

    /* The cursor follows the neighbours the stage names, and a way that leads nowhere keeps it where it is. */
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        catalog.stage[i] = TRIAL_STAGE_PENDING;
        catalog.next[i] = (TrialNeighbours){-1, -1, i + 1 < TRIALS_LEVEL_COUNT ? i + 1 : -1, i - 1};
    }
    TrialTree_Build(&catalog, pages);
    int lit = 0, marked = 0;
    for (int i = 0; i < pages[1].child_count; ++i)
        lit += pages[1].children[i].glow > 0.0f && pages[1].children[i].lights == MWUI_LIGHTS_CHOSEN;
    for (int i = 0; i < pages[3].child_count; ++i)
        marked += pages[3].children[i].cells.h > 30.0f;
    check(lit == 4 && marked == 0, "the four bosses have a light behind their portraits and no mark over them");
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
    check(pages[0].child_count == 1 && pages[0].children[0].alpha == MAP_ALPHA_SHUT,
          "a link is drawn only between two stages the character meets, as dim as the dimmer");
    check(pages[1].children[0].alpha == MAP_ALPHA_DONE && pages[2].child_count == 1,
          "a finished stage is bright and a shut one takes no cursor");
    check(pages[3].child_count == 1 && pages[3].children[0].done && pages[3].children[0].id == pages[2].children[0].id &&
              pages[2].children[0].press == MWUI_PRESS_FOCUSES,
          "the mark of a finished stage is solid, and the pointer moves the cursor to its row");
    static_assert(MAP_ALPHA_SHUT < MAP_ALPHA_OPEN && MAP_ALPHA_OPEN < MAP_ALPHA_DONE);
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

/* The highest cell a way reaches with its root, which comes last in its strands. */
static float last_row(const MwuiNode *way) {
    const MwuiTrail *trail = way->trail;
    return way->cells.y + trail->point[trail->points - 1].y;
}

/* The row of a room with the camera on the lowest floor. A room stands off it by 4 cells at most. */
static float room_y(const TrialMap *map, int room) {
    return 186.0f - 30.0f * (float)map->room[room].floor;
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
    check(pages[1].children[0].alpha == MAP_ALPHA_OPEN && pages[1].children[2].alpha == MAP_ALPHA_SHUT &&
              strcmp(pages[1].children[2].text_key, "0035") == 0,
          "the open room is bright, and the boss ahead is dim behind its portrait");
    check(pages[0].child_count == 3 && pages[0].children[0].trail && pages[0].children[2].trail, "links wind, and one leads into the fog");
    const float fogged = last_row(&pages[0].children[2]), whole = last_row(&pages[0].children[1]);
    check(fogged > room_y(&map, 3) + 4.0f && whole < room_y(&map, 2) + 11.0f, "it gives out before the room it hides, and the others meet theirs");
    check(pages[0].children[2].soft.top > 19.0f && pages[0].children[2].soft.rows > 0.0f, "the edge of the fog clears softly");
    g_ticked = 0;
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0, "a map that stands draws nothing anew");

    /* Up with no room that way peeks, and right and down go to the list in the drawer. The camera stays between the ground and the fog. */
    const MwuiNode *row = room_row(pages, 0);
    check(row && row->step->up == TRIALS_ID_PEEK_UP && row->step->down == TRIALS_ID_INVENTORY && row->step->right == TRIALS_ID_INVENTORY &&
              row->step->left == 0,
          "a step up past the last open room peeks, and one down or right leaves the map for the list");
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
    check(room_row(pages, 4)->step->down == TRIALS_ID_PEEK_DOWN, "a step down brings the camera back first");
    TrialMap_EndPeek();
    (void)glide(&map, pages, &same, 4, &back);
    check(same == end, "and the camera comes back to the cursor");
    /* Under the pointer the map stands still, however far the cursor goes, and a step brings the camera after it. */
    TrialMap_Hold(true);
    map.focus = 1;
    (void)TrialMap_Build(&map, pages);
    g_ticked = 0;
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0 && room_row(pages, 4)->cells.y == end, "a room the pointer chooses moves no map");
    TrialMap_Hold(false);
    (void)TrialMap_Build(&map, pages);
    (void)glide(&map, pages, &same, 4, &back);
    check(same < end - 20.0f, "a step does");
    map.focus = 4;
    (void)TrialMap_Build(&map, pages);
    (void)glide(&map, pages, &same, 4, &back);
    check(same == end, "and back");
    int cleared = 0, open = 0;
    for (int i = 0; i < pages[3].child_count; ++i) {
        const MwuiNode *mark = &pages[3].children[i];
        cleared += mark->done && mark->id == 0;
        open += !mark->done && mark->id == TRIALS_ID_ROOM_FIRST + 4;
    }
    check(cleared > 0 && open == 1, "a cleared room is marked solid and the open one takes its light from its row");
    /* With the cursor two floors under the frontier the fog lies over the pane, whose ends are then those of the glass. */
    map.focus = 2;
    (void)TrialMap_Build(&map, pages);
    for (int i = 0; i < 200; ++i) (void)TrialMap_Step(MENU_STEP);
    (void)TrialMap_Build(&map, pages);
    check(pages[1].child_count > 0 && pages[1].children[0].soft.top == 19.0f && pages[1].children[0].soft.bottom == 201.0f,
          "the strip has the whole glass, for one fighter and for two");
    /* A room left behind breaks each way that touches it, and no other one. */
    map.room[1].stage = TRIAL_STAGE_LOST;
    (void)TrialMap_Build(&map, pages);
    int torn = 0, sound = 0;
    for (int i = 0; i < pages[0].child_count; ++i) {
        const MwuiTrail *trail = pages[0].children[i].trail;
        bool gap = false; /* a splinter starts where the way breaks off */
        for (int k = 1; k < trail->points; ++k) {
            const MwuiTrailPoint *at = &trail->point[k];
            gap = gap || (at->starts && at->x == at[-1].x && at->y == at[-1].y);
        }
        torn += gap;
        sound += !gap;
    }
    check(torn == 2 && sound == pages[0].child_count - 2, "both links of a lost room are broken");
    map.climb = 8;
    map.frontier = map.focus = 0;
    for (int i = 0; i < 8; ++i) map.room[i].stage = i == 0 ? TRIAL_STAGE_PENDING : i < 3 ? TRIAL_STAGE_SHUT : TRIAL_STAGE_HIDDEN;
    (void)TrialMap_Build(&map, pages);
    g_ticked = 0;
    check(TrialMap_Step(MENU_STEP) == MOTECH_OK && g_ticked == 0, "another run stands at once");
}

/* The foot of a climb: the start node is bright and alone takes the cursor, and one link leads to each of its one to three branches. A
 * win hands the cursor to the branches. */
static void run_start(void) {
    static MwuiNode pages[TRIAL_MAP_PAGES];
    static TrialMap map;
    static const int columns[] = {1, 3, 5};
    enum { PEEKS = 2, HALVES = 2 }; /* the rows of a peek, and the pictures of a ring */
    stand_on(TRIALS_OWNER_CATALOG, 0);
    for (int branches = 1; branches <= 3; ++branches) {
        map = (TrialMap){.climb = 20 + (uint64_t)branches, .rooms = 1 + branches, .links = branches};
        map.room[0] = (TrialMapRoom){.number = 0, .column = 3, .stage = TRIAL_STAGE_PENDING, .look = TRIAL_MAP_ROOM, .next = {-1, -1, -1, -1}};
        for (int i = 1; i <= branches; ++i) {
            map.room[i] = (TrialMapRoom){.number = i, .floor = 1, .column = columns[i - 1], .stage = TRIAL_STAGE_SHUT,
                                         .look = TRIAL_MAP_ROOM, .next = {i < branches ? i + 1 : -1, i > 1 ? i - 1 : -1, -1, -1}};
            map.link[i - 1] = (TrialMapLink){0, (int16_t)i};
        }
        check(TrialMap_Build(&map, pages) == TRIALS_ID_ROOM_FIRST && pages[2].child_count == 1 + PEEKS && room_row(pages, 0) &&
                  room_row(pages, 0)->cells.w > 0.0f,
              "the start node is in view and alone takes the cursor");
        check(pages[0].child_count == branches && pages[1].child_count == HALVES * (1 + branches) &&
                  pages[1].children[0].alpha == MAP_ALPHA_OPEN && pages[1].children[HALVES].alpha == MAP_ALPHA_SHUT,
              "it is bright, and a link leads to each dim branch");
        map.room[0].stage = TRIAL_STAGE_FINISHED;
        for (int i = 1; i <= branches; ++i) map.room[i].stage = TRIAL_STAGE_PENDING;
        map.frontier = map.focus = 1;
        check(TrialMap_Build(&map, pages) == TRIALS_ID_ROOM_FIRST + 1 && pages[2].child_count == branches + PEEKS && !room_row(pages, 0),
              "a win hands the cursor to the branches");
        for (int i = 1; i <= branches; ++i) {
            const MwuiNode *row = room_row(pages, i);
            check(row && row->cells.w > 0.0f && row->step->right == (i < branches ? TRIALS_ID_ROOM_FIRST + i + 1 : TRIALS_ID_INVENTORY) &&
                      row->step->left == (i > 1 ? TRIALS_ID_ROOM_FIRST + i - 1 : 0),
                  "and it steps from one to the next, and from the last one to the list of the drawer");
        }
    }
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
    check(frame->up && frame->narrow && frame->fighters == 1 && frame->loadout.badges == 2 && frame->loadout.badge[0] == 205 &&
              frame->loadout.badge[1] == 206,
          "in the steel console with the loadout of the seated player");
    check(UI_ScreenClose(TRIALS_NEXT_OPTIONS) == MOTECH_OK && tree->build(tree->state, &focus) &&
              focus == TRIALS_ID_LEVEL_FIRST + 7,
          "the cursor is on the trial it was on");
    check(tree->build(tree->state, &focus) && focus == TRIALS_ID_LEVEL_FIRST + 7, "and stays there however often the tree is built");
    G_TrialsMapClosed();
    check(tree->build(tree->state, &focus) && focus == TRIALS_ID_LEVEL_FIRST, "a tree that opens again suggests a trial");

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
    /* The bays under the options are as wide as those of the map they open over. */
    static const int modes[] = {2, PLAY_MODE_TRIALS_GRAPH};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        ConsoleFrame_Set(nullptr);
        g_gameSettings.controllerMode = (u8)modes[i];
        check(act(10, MWUI_ACT_ACTIVATE, TRIALS_ID_OPTIONS, 0) == MOTECH_OK && frame->up && frame->narrow &&
                  frame->wide == (modes[i] == PLAY_MODE_TRIALS_GRAPH) && frame->fighters == (modes[i] == 2 ? 2 : 1) && UI_ScreenClose(TRIALS_NEXT_OPTIONS) == MOTECH_OK,
              "and so do those over the other maps, for two and for a run of one");
    }
    g_gameSettings.controllerMode = 1;
    check(tree->build(tree->state, &focus) != nullptr, "the tree of one is back");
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
    check(strcmp(G_TrialsName(), "LEVEL 0") == 0, "the map names the trial under the cursor");

    g_localPlayerProfiles[1].levelFlags[0][0] = 1;
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && strcmp(open_trials(&catalog), "0.2..5..............................") == 0,
          "a finished trial opens the two it leads to");
    check(preset_row == 0 && preset_column == 7, "one player reads the preset of the character");
    check(catalog.focus == 0, "the cursor stays on the trial played last");
    g_gameSettings.counters.humanWon = 1;
    G_TrialsMapClosed(); /* for the match */
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.focus == 2, "a win moves the cursor to the trial it leads to");
    g_gameSettings.counters.humanWon = 0;

    check(act(10, MWUI_ACT_FOCUS, TRIALS_ID_LEVEL_FIRST + 5, 0) == MOTECH_OK &&
              strcmp(G_TrialsName(), "LEVEL 5") == 0,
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
    G_TrialsMapClosed();
    check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.focus == 0, "a locked level never holds the cursor");
    g_selectedLevelId = 99;
    G_TrialsMapClosed();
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
    taps(TRIALS_OWNER_CATALOG, 1);
    pair_map(TRIALS_OWNER_CATALOG, 1440, 1080);
    pair_map(TRIALS_OWNER_OPTIONS, 1920, 1080);
    moves();
    choices();
    disabled_trial();
    rosters();
    mission_tree();
    tree_strap();
    run_map();
    run_start();
    tree_options();
    trial_map();
    refusals();
    if (failures) {
        (void)fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}

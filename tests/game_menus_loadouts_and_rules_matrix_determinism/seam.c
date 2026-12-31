/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file seam.c
 * @brief The screen stack, audio, heap, world, models, profiles seating and random draws the game
 * units call, and the poisoned fresh start.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/cover_screens.h"
#include "../test_menu_steps.h"
#include "../test_text.h"
#include "harness.h"
#include "qcommon/com_seat.h"
#include "sys/sys_engine.h"
#include "ui/screens/headcount.h"
#include <math.h>


enum { STACK_DEPTH = 8, WEAPON_BASE = 1219 };

Seen g_seen;

static int s_stack[STACK_DEPTH];
static int s_fill;
static uint32_t s_draw;
static bool s_counting;
static MatchState s_match;
static UI_SelectState s_select;

_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "fatal: %s\n", format);
    abort();
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU && g_seen.stack_depth > 0 ? s_stack[g_seen.stack_depth - 1] : -1;
}

/** The screen on top that opens again stays the one it is. */
int UI_ScreenOpen(int owner) {
    if (UI_ScreenTop(UI_LAYER_MENU) == owner) {
        return MOTECH_OK;
    }
    Test_Check(g_seen.stack_depth < STACK_DEPTH, "the screen stack does not grow without end");
    s_stack[g_seen.stack_depth++] = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    /* The wipe is a cover of its own layer, which this stack does not hold. */
    if (owner == COVER_OWNER_MATCH) {
        return MOTECH_OK;
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == owner, "a page closes only itself");
    g_seen.stack_depth--;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)owner;
    (void)how;
    return MOTECH_OK;
}

void UI_FadeBuilt(uint8_t alpha) {
    (void)alpha;
}

UI_SelectState *UI_SelectStateGet(void) {
    return &s_select;
}

MatchState *Match_StateGet(void) {
    return &s_match;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    (void)voice;
    g_seen.cues++;
    return MOTECH_OK;
}

MoTechEngine *Sys_Engine(void) {
    return nullptr;
}

MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}

int Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    /* The start notice is on, so a match starts from its accept. */
    *value = strcmp(name, HEADCOUNT_MOST_CVAR) == 0 ? COM_SEAT_MAX : strcmp(name, "g_rumbleNotice") == 0;
    return MOTECH_OK;
}

int motech_engine_reset_rng(MoTechEngine *engine) {
    (void)engine;
    return MOTECH_OK;
}

s32 Graphu64_NextRandom(void) {
    if (s_counting) {
        return (s32)(s_draw++ & 0x7FFFFFFFu);
    }
    s_draw = s_draw * 1664525u + 1013904223u;
    return (s32)(s_draw >> 8u);
}

void *Cache_AllocateMemory(s32 size) {
    void *block = malloc((size_t)size);
    Test_Check(block != nullptr, "the test has memory");
    memset(block, s_fill, (size_t)size);
    g_seen.blocks++;
    return block;
}

void Cache_FreeMemory(void *allocation) {
    Test_Check(allocation != nullptr, "only a live block is released");
    g_seen.blocks--;
    free(allocation);
}

/** Every character holds the war hammer, two items of the first column, one of the last and two
 * weapons. */
void *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    static struct Model model;
    static const s32 slots[8] = {WEAPON_BASE,      WEAPON_BASE + 5, WEAPON_BASE + 3,  0,
                                 WEAPON_BASE + 10, WEAPON_BASE + 1, WEAPON_BASE + 13, 0};
    (void)world;
    (void)kind;
    (void)character;
    memcpy(model.slots, slots, sizeof slots);
    return &model;
}

void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Test_Text(name, (size_t)capacity, "level %d", (int)level);
}

/* Only the model kind is kept, so the other parameters go unnamed. */
void *Preview_InitModelPreview(ModelPreview *self, s32, s32 modelKind, s32, s32, CVector3, CVector3,
                               f32, s32) {
    self->actorKind = modelKind;
    return self;
}

s32 Model_SetPreviewModel(void *record, s32 count) {
    (void)record;
    return count;
}

void Menu_PlaceLoadoutItem(struct MenuModelItem *item, s32 player) {
    (void)item;
    (void)player;
}

void G_FrontendSetModeOne(int flag) {
    (void)flag;
}

void Player_InitializeProfileSlot(s32 slot) {
    g_localPlayerProfiles[slot].player = (s8)slot;
}

void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}

void Stage_StartConfiguredMatch(void) {
    g_seen.starts++;
}

void CL_QuickMatch_ClearIntroOverlay(void) {}

void Menu_CloseArenaView(void) {}

void Control_SetControllerMode(s32 mode) {
    (void)mode;
}

/** Every trial leads to the next one. */
Preset *Achieve_CopyPreset(s32 trial, s32 row, s32 column) {
    static Preset preset;
    (void)row;
    (void)column;
    preset = (Preset){.header = {(u8)(trial + 2)}};
    return &preset;
}

void Harness_Fresh(int fill, uint32_t seed) {
    /* Let go of what the run before held: the loadouts, a wipe in flight and its black screen. */
    if (g_equipmentAndResultsScreen != nullptr) {
        Cache_FreeMemory(g_equipmentAndResultsScreen);
        g_equipmentAndResultsScreen = nullptr;
    }
    Test_Check(menu_sweep_stage(MENU_COVER_MATCH) != MENU_SWEEP_RUNS, "no run ends in the middle of a wipe");
    g_gameSession.mode = TRANSITION_MODE;
    G_PauseStartTick(MENU_STEP);

    s_fill = fill;
    s_draw = seed;
    s_counting = false;
    memset(&g_seen, 0, sizeof g_seen);
    memset(s_stack, fill, sizeof s_stack);
    memset(&s_select, fill, sizeof s_select);
    memset(&s_match, fill, sizeof s_match);
    memset(&g_gameSettings, fill, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, fill, sizeof g_localPlayerProfiles);
    memset(g_joinRequestEntries, fill, sizeof g_joinRequestEntries);
    memset(&g_currentResultMode, fill, sizeof g_currentResultMode);
    memset(&g_trialCatalogue, fill, sizeof g_trialCatalogue);
    g_selectedLevelId = 0;

    /* The inputs a new game starts from. Everything else stays poisoned until a unit writes it. */
    g_gameSettings.flags = 0;
    g_gameSettings.language = 0;
    g_gameSettings.controllerMode = 0;
    g_gameSettings.players = g_gameSettings.laps = g_gameSettings.trialScore =
        g_gameSettings.trialOther = 10;
    g_gameSettings.multiplayerRuleBytes[0] = 1;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
        g_gameSettings.playerSettings[i].locked = 0;
    }
    Player_InitializeProfiles();
    Join_ResetJoinRequestEntries();
    s_match.mode_count = 0;
    s_match.mode.sides = false;
    s_match.count = (Headcount){1, 0};
    g_trialCatalogue.player = 0;
    g_trialCatalogue.selection = 0;
    memset(g_trialCatalogue.owned, 0, sizeof g_trialCatalogue.owned);
    memset(g_trialCatalogue.pending, 0, sizeof g_trialCatalogue.pending);
    g_gameSession.mode = MENU_MODE;
}

void Harness_CountingDraws(void) {
    s_counting = true;
    s_draw = 0;
}

int Harness_Match(int owner, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuMatchAction(owner, &action);
}

void Harness_SeatHumans(int humans) {
    s_match.count = (Headcount){humans, 0};
    for (int i = 0; i < HUMANS_MAX; i++) {
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        seat->enabled = i < humans;
        seat->locked = 0;
        seat->slot = i;
        seat->character = (s8)i;
    }
}

void Harness_OpenRacks(void) {
    Harness_OpenOptions(MODES_KIND_BLOOD_LUST, MATCH_ENTRY_ARENA);
    Test_Check(UI_ScreenClose(MATCH_SCREEN_OPTIONS) == MOTECH_OK && UI_ScreenOpen(UI_SELECT_OWNER_EQUIPMENT) == MOTECH_OK &&
                   Equip_BeginSelection() == MOTECH_OK,
               "the loadout page opens");
}

void Harness_OpenOptions(int type, int entry) {
    Test_Check(Setup_Prepare() == MOTECH_OK && UI_ScreenOpen(MATCH_SCREEN_MODE) == MOTECH_OK, "the mode page is up");
    if (s_match.mode.sides != (type == MODES_KIND_TEAM_BLOOD_LUST)) {
        Test_Check(Harness_Match(MATCH_SCREEN_MODE, MWUI_ACT_ADJUST, MATCH_ROW_SIDES, 1) == MOTECH_OK, "the teams turn");
    }
    for (int turn = 0; turn < s_match.mode_count && s_match.mode.type != type; turn++) {
        Test_Check(Harness_Match(MATCH_SCREEN_MODE, MWUI_ACT_ADJUST, MATCH_ROW_MODE, 1) == MOTECH_OK, "the mode turns");
    }
    Test_Check(s_match.mode.type == type && UI_ScreenClose(MATCH_SCREEN_MODE) == MOTECH_OK && UI_ScreenOpen(MATCH_SCREEN_MAPS) == MOTECH_OK,
               "to the match type, whose arenas follow");
    /* Nobody chooses a fighter here, so the match options follow the arena at once. */
    Test_Check(Harness_Match(MATCH_SCREEN_MAPS, MWUI_ACT_FOCUS, MATCH_ROW_ENTRY + entry, 0) == MOTECH_OK &&
                   Setup_Confirm() == MOTECH_OK && UI_ScreenClose(MATCH_SCREEN_MAPS) == MOTECH_OK &&
                   G_MenuOpenMatchOptions() == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
               "an arena entry sets the match the options show");
}

void Harness_ChooseBots(int bots, int skill) {
    MatchOptions *options = &s_match.options;
    Join_ResetJoinRequestEntries();
    Join_RandomizeJoinRequestEntries(bots, skill);
    options->bots = bots;
    options->skill = skill;
}

int Harness_BotSeats(void) {
    int bots = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        bots += g_gameSettings.playerSettings[i].enabled == 1 &&
                g_gameSettings.playerSettings[i].locked == 1;
    }
    return bots;
}

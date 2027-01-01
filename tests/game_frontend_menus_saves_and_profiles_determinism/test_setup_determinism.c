/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_setup_determinism.c
 * @brief Create Match over the real game units: player count, the character bays with costumes,
 * ready and unready, the loadouts, the arena page, the match options, the match start, the team
 * confirm and the way back to the main menu. The screen stack, the audio, the heap, the world and
 * the model previews are stand ins.
 */
#include <stdarg.h>
#include <string.h>

#include "../test_text.h"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/CONTROL.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "FRONTEND/SCREEN.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "audio/s_events.h"
#include "det.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "sys/sys_engine.h"
#include "ui/screens/player_select.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

enum { STACK_DEPTH = 8, WEAPON_BASE = 1219, SEATS = 8 };

extern void Join_ResetJoinRequestEntries(void);
extern void Player_InitializeProfiles(void);

static UI_SelectState s_select;
static MatchState s_match;
static int s_stack[STACK_DEPTH];
static int s_depth;
static int s_random;
static int s_fill;
static Det *s_det;

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU && s_depth > 0 ? s_stack[s_depth - 1] : -1;
}

int UI_ScreenOpen(int owner) {
    Test_Check(s_depth < STACK_DEPTH, "the screen stack does not grow without end");
    s_stack[s_depth++] = owner;
    det_int(s_det, owner);
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == owner, "a page closes only itself");
    s_depth--;
    det_int(s_det, -owner);
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    return UI_ScreenTop(UI_LAYER_MENU) == owner ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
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
    det_int(s_det, cue);
    return MOTECH_OK;
}

void *Cache_AllocateMemory(s32 size) {
    void *block = malloc((size_t)size);
    Test_Check(block != nullptr, "the test has memory");
    memset(block, s_fill, (size_t)size);
    return block;
}

void Cache_FreeMemory(void *allocation) {
    free(allocation);
}

void *Scene_FindActorDefinition(void *world, s32 kind, s32 character);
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

void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId,
                               s32 extra, CVector3 position, CVector3 facing, f32 scale,
                               s32 pitchDegrees) {
    const s32 request[] = {id, modelKind, previewModelId, extra};
    (void)position;
    (void)facing;
    (void)scale;
    (void)pitchDegrees;
    self->actorKind = modelKind;
    det_bytes(s_det, request, sizeof request);
    return self;
}

s32 Model_SetPreviewModel(void *record, s32 count);
s32 Model_SetPreviewModel(void *record, s32 count) {
    (void)record;
    det_int(s_det, count);
    return count;
}

void Menu_PlaceLoadoutItem(struct MenuModelItem *item, s32 player) {
    (void)item;
    det_int(s_det, player);
}

void Runner_NoteStageOpponent(int kind, int control, int shield);
void Runner_NoteStageOpponent(int kind, int control, int shield) {
    (void)kind;
    (void)control;
    (void)shield;
}

void Frontend_PrepareCustomGame(void);
void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}

void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity);
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Test_Text(name, (size_t)capacity, "level %d", (int)level);
}

s32 Graphu64_NextRandom(void);
s32 Graphu64_NextRandom(void) {
    return s_random++;
}

uint8_t IN_PadPresence(void);
uint8_t IN_PadPresence(void) {
    return 3;
}

int G_PauseOpenMatchStart(void) {
    det_text(s_det, "match start");
    return MOTECH_OK;
}
int G_PauseStartTrial(void) {
    det_text(s_det, "match start");
    return MOTECH_OK;
}
int G_PauseOpenMatchup(void) {
    det_text(s_det, "match start");
    return MOTECH_OK;
}

/* No engine runs, a match may seat a warrior in every seat, and every other option the pages read is off. */
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}

MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}

int motech_engine_reset_rng(MoTechEngine *engine) {
    (void)engine;
    return MOTECH_OK;
}

int Sys_CvarInt(const void *registry, const char *name, int *value);
int Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    *value = strcmp(name, HEADCOUNT_MOST_CVAR) == 0 ? COM_SEAT_MAX : 0;
    return MOTECH_OK;
}

/** Sends one action of a seat to the page on top and records the answer. */
static void act(int seat, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta, .seat = seat};
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    det_poison_stack(s_fill);
    const bool select = top == UI_SELECT_OWNER_CHARACTER || top == UI_SELECT_OWNER_EQUIPMENT;
    const bool count = top == HEADCOUNT_SCREEN;
    int status = MOTECH_OK;
    if (select) {
        status = G_MenuSelectAction(top, &action);
        det_int(s_det, G_MenuReadyStep(MENU_READY_SECONDS));
        det_int(s_det, G_EquipReadyStep(MENU_READY_SECONDS));
    } else if (count) {
        status = G_MenuPlayerFlowAction(top, &action);
    } else {
        status = top == PLAYER_SELECT_OWNER ? G_MenuPakAction(top, &action) : G_MenuMatchAction(top, &action);
    }
    det_int(s_det, status);
}

/** Records the page on top as its tree would show it, read into poisoned memory. */
static void record_page(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    UI_SelectState view;
    det_int(s_det, top);
    if (top != UI_SELECT_OWNER_CHARACTER && top != UI_SELECT_OWNER_EQUIPMENT) {
        return;
    }
    memset(&view, s_fill, sizeof view);
    G_SelectSnapshot(top, &view);
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        if (top == UI_SELECT_OWNER_CHARACTER) {
            const UI_SelectSeat *seat = &view.seat[player];
            det_int(s_det, seat->seated);
            det_int(s_det, seat->choosing);
            det_int(s_det, seat->cell);
            det_int(s_det, seat->costume);
            det_int(s_det, seat->costumes);
        } else {
            const UI_SelectLoadout *rack = &view.loadout[player];
            det_int(s_det, rack->seated);
            det_int(s_det, rack->choosing);
            det_int(s_det, rack->fixed);
            det_int(s_det, rack->column);
            det_bytes(s_det, rack->badge, sizeof rack->badge);
            det_text(s_det, rack->item);
        }
    }
    for (int row = 0; top == UI_SELECT_OWNER_CHARACTER && row < UI_SELECT_ROSTER; row++) {
        det_int(s_det, view.open[row]);
    }
}

/** Records the seats and the limits of the match. */
static void record_settings(void) {
    for (int i = 0; i < SEATS; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        det_int(s_det, seat->enabled);
        det_int(s_det, seat->locked);
        det_int(s_det, seat->character);
        det_int(s_det, seat->slot);
        det_bytes(s_det, seat->weapons, sizeof seat->weapons);
        det_bytes(s_det, seat->loadout, sizeof seat->loadout);
    }
    det_int(s_det, g_gameSettings.players);
    det_int(s_det, g_gameSettings.laps);
    det_int(s_det, g_gameSettings.trialScore);
    det_int(s_det, g_gameSettings.trialOther);
    det_int(s_det, g_gameSettings.controllerMode);
    det_int(s_det, g_gameSettings.multiplayerRuleBytes[0]);
    det_int(s_det, g_selectedLevelId);
    det_int(s_det, g_currentResultMode.kind);
}

/** Plays one match setup for the seed's number of players and characters, then walks back to the
 * main menu. */
static void scenario(const DetInput *input, Det *det) {
    static const int rows[DET_SEEDS][UI_SELECT_PLAYERS] = {{0, 5, 7, 0}, {7, 0, 5, 5}};
    const int players = input->seed == 0 ? 2 : 4;
    s_det = det;
    s_fill = input->fill;
    s_random = input->seed;
    g_frameElapsedTime = 1.0f / (f32)input->hz;

    memset(g_localPlayerProfiles, input->fill, sizeof g_localPlayerProfiles);
    Player_InitializeProfiles();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Join_ResetJoinRequestEntries();

    /* The main menu lies under the whole walk. */
    (void)UI_ScreenOpen(TRIALS_NEXT_MAIN);
    (void)UI_ScreenOpen(MATCH_SCREEN_MULTIPLAYER);
    act(0, MWUI_ACT_ACTIVATE, MATCH_ROW_VERSUS, 0);
    for (int human = 1; human < players; human++) {
        act(0, MWUI_ACT_ADJUST, HEADCOUNT_ID_HUMANS, 1);
    }
    act(0, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_HUMANS, 0);
    act(0, MWUI_ACT_ADJUST, HEADCOUNT_ID_BOTS, players < SELECT_CORNERS ? 1 : -1); /* four fighters in all */
    act(0, MWUI_ACT_ACTIVATE, HEADCOUNT_ID_CONTINUE, 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PLAYER_SELECT_OWNER, "the humans and bots open Player Select");
    for (int seat = 0; seat < players; seat++) {
        /* No player has a pak here, so each goes on as a guest. */
        const MwuiAction guest = {.kind = MWUI_ACT_ACTIVATE, .id = PlayerSelect_Id(seat, PLAYER_ROW_GUEST), .seat = seat};
        Test_Check(G_MenuPakAction(PLAYER_SELECT_OWNER, &guest) == MOTECH_OK, "a guest is ready");
    }
    act(players - 1, MWUI_ACT_ACTIVATE, PlayerSelect_Id(players - 1, PLAYER_ROW_CONTINUE), 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MODE && Setup_Prepare() == MOTECH_OK, "CONTINUE opens the mode page");
    act(0, MWUI_ACT_ACTIVATE, MATCH_ROW_CONTINUE, 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_MAPS, "and the next one the map page");
    act(0, MWUI_ACT_FOCUS, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + input->seed, 0);
    det_text(det, s_match.arena);
    act(0, MWUI_ACT_ACTIVATE, MATCH_ROW_ENTRY + MATCH_ENTRY_ARENA + input->seed, 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER, "the map opens the character bays");
    record_page();

    for (int seat = 0; seat < players; seat++) {
        act(seat, MWUI_ACT_FOCUS, UI_SELECT_ID_CHARACTER_CELL + rows[input->seed][seat], 0);
    }
    act(0, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_RANDOM, 0);
    record_page();
    act(0, MWUI_ACT_BACK, 0, 0);
    /* Ready, unready and ready again, the last player first. */
    const int last = players - 1;
    act(last, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + rows[input->seed][last], 0);
    record_page();
    act(last, MWUI_ACT_BACK, 0, 0);
    record_page();
    for (int seat = last; seat >= 0; seat--) {
        act(seat, MWUI_ACT_ACTIVATE, UI_SELECT_ID_CHARACTER_CELL + rows[input->seed][seat], 0);
    }
    record_page();
    /* The bots of the match, each on the first character and the level after the one it was dealt. */
    for (int press = 0; press < 4 * COM_SEAT_MAX && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER; press++) {
        for (int player = 0; player < players && UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER; player++) {
            const int seat = Menu_DrivenSeat(player);
            if (seat == SELECT_NOBODY || !Menu_PlayerIsChoosing(Menu_FirstOnShow() + seat)) {
                continue;
            }
            const bool fighter = Menu_FighterStep(Menu_FirstOnShow() + seat) == SELECT_STEP_FIGHTER;
            if (!fighter) {
                act(seat, MWUI_ACT_ADJUST, UI_SELECT_ID_CHARACTER_ROW + seat, 1);
            }
            act(seat, MWUI_ACT_ACTIVATE, fighter ? UI_SELECT_ID_CHARACTER_CELL + rows[input->seed][0] : UI_SELECT_ID_CHARACTER_ROW + seat, 0);
        }
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "the last ready opens the loadouts");
    record_page();
    record_settings();

    /* One after another: every player turns a column, and all but the last confirm. */
    for (int seat = 0; seat < players; seat++) {
        act(seat, MWUI_ACT_FOCUS,
            UI_SelectEquipRow(seat, (seat + input->seed) % UI_SELECT_EQUIP_COLUMNS), 0);
        act(seat, MWUI_ACT_ADJUST,
            UI_SelectEquipRow(seat, (seat + input->seed) % UI_SELECT_EQUIP_COLUMNS), 1);
        if (seat < players - 1) {
            act(seat, MWUI_ACT_ACTIVATE, UI_SelectEquipRow(seat, UI_SELECT_EQUIP_COLUMNS), 0);
        }
    }
    record_page();
    act(0, MWUI_ACT_BACK, 0, 0);
    record_page();
    act(0, MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT, 0);
    record_page();
    act(0, MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, UI_SELECT_EQUIP_COLUMNS), 0);
    act(players - 1, MWUI_ACT_ACTIVATE, UI_SelectEquipRow(players - 1, UI_SELECT_EQUIP_COLUMNS), 0);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
               "the last loadout opens the options");
    record_settings();
    for (int limit = 0; limit < MATCH_LIMIT_COUNT; limit++) {
        for (int step = 0; step <= limit + input->seed; step++) {
            act(0, MWUI_ACT_ADJUST, MATCH_ROW_LIMIT + limit, input->seed == 0 ? -1 : 1);
        }
        det_int(det, s_match.options.limit[limit]);
        det_int(det, s_match.options.limit_off[limit]);
    }
    act(0, MWUI_ACT_ACTIVATE, MATCH_ROW_KILL_FRIEND, 0);
    det_int(det, s_match.options.bots);
    det_int(det, s_match.options.skill);
    det_int(det, s_match.options.kill_friend);
    act(0, MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0);
    record_settings();

    for (int step = 0; step < 2 * STACK_DEPTH && UI_ScreenTop(UI_LAYER_MENU) != TRIALS_NEXT_MAIN;
         step++) {
        act(0, MWUI_ACT_BACK, 0, 0);
        record_page();
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TRIALS_NEXT_MAIN, "back walks to the main menu");
    record_settings();
}

/**
 * Runs the match setup over the determinism matrix.
 * @return 0 when every check passed
 */
int main(int argc, char **argv) {
    det_matrix(argc, argv, "setup", scenario, (DetReads){.size = false, .rate = false});
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menus of a climb. A room of the map leads straight to the start of its match. The weapon chooser and the items open from the
 * steel bar alone, by pointer, keys and pad, and both come back to the map whatever the racks hold. The run, the chooser, the map
 * page and its navigation are the game's. The stack of the screens, the heap and the world are the test's own. */
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_STORE.H"
#include "PORT/QUICKMATCH.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/weapon_icon.h"
#include "ui/mwui_input.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_drawer.h"
#include "ui/screens/trials_screens.h"
#include "ui/screens/map_preview.h"
#include "ui/ui_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STACK = 8, DEFS = 64, OK_ROW = UI_SELECT_EQUIP_COLUMNS, SEEDS = 24, FIGHTER = 5, FIGHTER_FIXED = 14 };

static int s_stack[STACK], s_depth, s_opens[STACK * 4], s_opened, s_blocks;
static int s_open_status, s_close_status, s_starts;
static const UI_ScreenDef *s_defs[DEFS];
static int s_def_count;
static MoTechEngine *s_engine;

/* ---- the seams ---------------------------------------------------------------------------------------------------------- */

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(s_def_count < DEFS, "the test has room for every screen");
    s_defs[s_def_count++] = def;
    return MOTECH_OK;
}
int UI_ScreenOpen(int owner) {
    if (s_open_status != MOTECH_OK) {
        return s_open_status;
    }
    Test_Check(s_depth < STACK && s_opened < STACK * 4, "the stack has room");
    s_opens[s_opened++] = owner;
    s_stack[s_depth++] = owner;
    return MOTECH_OK;
}
int UI_ScreenTop(int layer) { return (void)layer, s_depth > 0 ? s_stack[s_depth - 1] : -1; }
int UI_ScreenClose(int owner) {
    if (s_close_status != MOTECH_OK) {
        return s_close_status;
    }
    if (UI_ScreenTop(0) != owner) {
        return MOTECH_ERR_NOT_FOUND;
    }
    s_depth--;
    return MOTECH_OK;
}
int G_PauseOpenMatchup(void) {
    s_starts++;
    return MOTECH_OK;
}
int G_PauseStartTrial(void) {
    s_starts++;
    return MOTECH_OK;
}
int UI_ScreenRefresh(int owner) { return UI_ScreenTop(0) == owner ? MOTECH_OK : MOTECH_ERR_NOT_FOUND; }

void *Cache_AllocateMemory(s32 size) {
    s_blocks++;
    return calloc(1, (size_t)size);
}
void Cache_FreeMemory(void *allocation) {
    s_blocks--;
    free(allocation);
}

/** Every fighter owns the war hammer, the Mag 60, the Grenades and the Boomerang. */
struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    static struct Model model;
    static const s32 slots[8] = {WEAPON_MODEL_ID_BASE, WEAPON_MODEL_ID_BASE + 3, WEAPON_MODEL_ID_BASE + 10, WEAPON_MODEL_ID_BASE + 1};
    (void)world, (void)kind, (void)character;
    memcpy(model.slots, slots, sizeof slots);
    return &model;
}
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Com_Text(name, (size_t)capacity, "level %d", (int)level);
}
s32 Model_SetPreviewModel(void *record, s32 count) { return (void)record, count; }
void Menu_PlaceLoadoutItem(struct MenuModelItem *item, s32 player) { (void)item, (void)player; }
int Menu_LoadLoadoutPreview(struct ModelPreview *model, s32 character, s32 player) {
    return (void)model, (void)character, (void)player, MOTECH_OK;
}
bool Menu_BayWaits(int seat) { return (void)seat, false; }
void G_FrontendSetModeOne(int flag) { (void)flag; }
void Random_SetSelectedStage(s32 kind, s32 level) { (void)kind, (void)level; }

/* ---- the helpers --------------------------------------------------------------------------------------------------------- */

static int top(void) { return UI_ScreenTop(0); }

/** Tells whether a page was opened since the climb started. */
static bool was_opened(int owner) {
    bool found = false;
    for (int i = 0; i < s_opened; i++) {
        found = found || s_opens[i] == owner;
    }
    return found;
}

/** Sends an action of a player to the page on top. */
static int act(MwuiActionKind kind, int id, int seat) {
    const MwuiAction action = {.kind = kind, .id = id, .seat = seat};
    if (top() != UI_SELECT_OWNER_EQUIPMENT) {
        return G_MenuTrialsAction(top(), &action);
    }
    const int status = G_MenuSelectAction(top(), &action);
    return status == MOTECH_OK ? G_EquipReadyStep(MENU_READY_SECONDS) : status;
}

/** Starts a climb with one or two fighters and stands on its map. */
static TrialsRun *climb(unsigned seed, int seats, s8 character) {
    char text[16];
    Com_Text(text, sizeof text, "%u", seed);
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), "g_rngSeed", text) == MOTECH_OK, "the seed is pinned");
    Equip_EndSelection();
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < seats; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].character = character;
    }
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Com_Text(UI_SelectStateGet()->trial.campaign.graph, TRIALS_KEY_BYTES, "%s", TRIALS_ENDLESS_KEY);
    s_open_status = s_close_status = MOTECH_OK;
    s_depth = s_opened = s_starts = 0;
    G_TrialsMapClosed();
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "the climb starts");
    s_stack[s_depth++] = TRIALS_OWNER_CATALOG;
    return TrialsFlow_Run();
}

/** Reads the open weapon chooser as its page does. */
static const UI_SelectLoadout *racks(void) {
    G_SelectSnapshot(UI_SELECT_OWNER_EQUIPMENT, UI_SelectStateGet());
    return UI_SelectStateGet()->loadout;
}

/** Tells whether the map stands alone again and nothing of the chooser is left. */
static bool on_the_map(void) {
    return s_depth == 1 && top() == TRIALS_OWNER_CATALOG && g_equipmentAndResultsScreen == nullptr && s_blocks == 0 &&
           TrialsFlow_Run()->phase == TRIALS_PHASE_MAP && s_starts == 0;
}

/** Finds the first empty gun column of a rack. */
static int empty_column(const TrialsRun *run, int seat) {
    int column = EQUIP_FIRST_GUN;
    while (column < EQUIP_ITEM_COLUMNS && run->seat[seat].weapon[column] != TRIALS_NO_WEAPON) {
        column++;
    }
    return column;
}

/* ---- a room -------------------------------------------------------------------------------------------------------------- */

/** Taps a room. One fighter goes on at once and never touches the drawer, and two are asked in it. */
static void tap_once(const TrialsRun *run, int starts) {
    const int room = TRIALS_ID_ROOM_FIRST + run->at;
    if (run->seats == 2) {
        Test_Check(act(MWUI_ACT_ACTIVATE, room, 0) == MOTECH_OK && s_starts == starts && s_opened == 0 && TrialDrawer_Asks(), "a tap on a room of two asks in the drawer");
        Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_ENTER, 0) == MOTECH_OK && s_starts == starts + 1 && s_opened == 0, "and ENTER MATCH goes on to its match");
        return;
    }
    Test_Check(act(MWUI_ACT_ACTIVATE, room, 0) == MOTECH_OK && s_starts == starts + 1 && s_opened == 0 && !TrialDrawer_IsOut(), "one tap on a room goes on to its match");
}

/** Brings the pointer onto a row. */
static int hover(int id) {
    const MwuiAction action = {.kind = MWUI_ACT_FOCUS, .id = id, .hovers = true};
    return G_MenuTrialsAction(top(), &action);
}

/** Starts a climb whose start opens two branches or more, and wins that start, so there are two rooms to choose from. */
static TrialsRun *climb_to_branches(TrialsRoom *won_start) {
    TrialsRun *run = nullptr;
    for (unsigned seed = 1; seed <= SEEDS && (run == nullptr || run->page.rooms == 0 || TrialsPage_Room(&run->page, run->at)->opens < 2); seed++) {
        run = climb(seed, 1, FIGHTER);
    }
    *won_start = *TrialsPage_Room(&run->page, run->at);
    const TrialsResult won = {.won = true};
    Test_Check(won_start->opens >= 2 && TrialsRun_Enter(run) == MOTECH_OK && TrialsRun_Finish(run, &won) == MOTECH_OK, "a start with two branches is won");
    return run;
}

/** A step and the pointer choose a room, and a tap on any open room goes on to that one, with the drawer out and away. */
static void every_room_is_one_tap_away(void) {
    TrialsRoom start;
    const TrialsRun *run = climb_to_branches(&start);
    const int first = TRIALS_ID_ROOM_FIRST + start.open[0], second = TRIALS_ID_ROOM_FIRST + start.open[1];
    Test_Check(act(MWUI_ACT_FOCUS, first, 0) == MOTECH_OK && run->at == start.open[0], "a step chooses a room");
    Test_Check(hover(second) == MOTECH_OK && run->at == start.open[1] && s_starts == 0 && !TrialDrawer_IsOut(), "the pointer does too, and opens nothing");
    Test_Check(act(MWUI_ACT_ACTIVATE, first, 0) == MOTECH_OK && run->at == start.open[0] && s_starts == 1, "a tap on another room goes on to that one");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && TrialDrawer_IsOut(), "the strap pulls the drawer out");
    Test_Check(hover(second) == MOTECH_OK && TrialDrawer_IsOut() && run->at == start.open[1], "it stays out for the pointer");
    Test_Check(act(MWUI_ACT_ACTIVATE, second, 0) == MOTECH_OK && s_starts == 2 && TrialDrawer_IsOut(), "and a tap goes on with it out as well");
    Test_Check(act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && !TrialDrawer_IsOut() && top() == TRIALS_OWNER_CATALOG, "back puts it away and stays on the map");
}

/** On the map of a run of two the drawer holds the list or the match. A tap on a room brings the match, also over the list, and GO BACK and the strap slide
 * it in. Neither the pointer nor a step chooses another room meanwhile. */
static void a_run_of_two_is_asked(void) {
    const TrialsRun *run = climb(13, 2, FIGHTER);
    const int room = TRIALS_ID_ROOM_FIRST + run->at;
    Test_Check(act(MWUI_ACT_FOCUS, room, 0) == MOTECH_OK && hover(room) == MOTECH_OK && !TrialDrawer_IsOut(), "the cursor leaves the drawer away");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && TrialDrawer_IsOut() && !TrialDrawer_Asks(), "the strap brings the list");
    Test_Check(act(MWUI_ACT_ACTIVATE, room, 0) == MOTECH_OK && TrialDrawer_Asks() && s_starts == 0, "a tap on the room brings its match in place of the list");
    Test_Check(hover(room) == MOTECH_OK && TrialDrawer_Asks(), "and the pointer leaves that alone");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_GO_BACK, 0) == MOTECH_OK && !TrialDrawer_IsOut() && on_the_map(), "GO BACK leads to the map");
    Test_Check(act(MWUI_ACT_ACTIVATE, room, 0) == MOTECH_OK && act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && !TrialDrawer_IsOut() && on_the_map(), "so does the strap");
    Test_Check(act(MWUI_ACT_ACTIVATE, room, 0) == MOTECH_OK && act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && !TrialDrawer_IsOut() && on_the_map(), "and back");
    TrialDrawer_Shut();
}

/** A room goes on to its match with nothing before it, on the first level and with a full bag and arsenal on the second one. */
static void rooms_start_at_once(void) {
    for (int seats = 1; seats <= 2; seats++) {
        TrialsRun *run = climb(7, seats, FIGHTER);
        Test_Check(run->arsenal != 0, "the start is in the arsenal");
        Test_Check(act(MWUI_ACT_FOCUS, TRIALS_ID_ROOM_FIRST + run->at, 0) == MOTECH_OK && s_opened == 0, "the cursor opens nothing");
        tap_once(run, 0);
        G_TrialsMapClosed(); /* the match begins */
        const TrialsResult won = {.won = true};
        Test_Check(TrialsRun_Enter(run) == MOTECH_OK && TrialsRun_Finish(run, &won) == MOTECH_OK, "the first level is won");
        run->arsenal = 0xFFFE;
        memset(run->bag, 1, sizeof run->bag);
        tap_once(run, 1);
        Test_Check(!was_opened(UI_SELECT_OWNER_EQUIPMENT) && !was_opened(UI_SELECT_OWNER_BAG), "with no way round");
    }
}

/* ---- the weapon chooser -------------------------------------------------------------------------------------------------- */

/** The chooser opens from the first level on, shows the start and keeps it over a confirm and over back. */
static void loadout_comes_back(void) {
    TrialsRun *run = climb(11, 1, FIGHTER);
    TrialsSeat before = run->seat[0];
    Test_Check(act(MWUI_ACT_FOCUS, TRIALS_ID_LOADOUT, 0) == MOTECH_OK && s_opened == 0, "the cursor on the button opens nothing");
    for (int way = 0; way < 2; way++) {
        Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK && top() == UI_SELECT_OWNER_EQUIPMENT, "it opens");
        const UI_SelectLoadout *rack = racks();
        Test_Check(rack->badge[EQUIP_MELEE_COLUMN] == WEAPON_ICON_WARHAMMER, "the melee slot shows the Warhammer");
        for (int column = EQUIP_FIRST_GUN; column < EQUIP_ITEM_COLUMNS; column++) {
            const bool free = run->seat[0].weapon[column] == TRIALS_NO_WEAPON;
            Test_Check(free ? rack->badge[column] == -1 : rack->badge[column] > 0, "an empty slot shows empty and a weapon its badge");
            Test_Check((g_equipmentAndResultsScreen->panels[0].values[column] < 0) == free, "and drawing the page fills none");
        }
        const int left = way == 0 ? act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, OK_ROW), 0) : act(MWUI_ACT_BACK, 0, 0);
        Test_Check(left == MOTECH_OK && on_the_map(), "the map stands again");
        Test_Check(memcmp(before.weapon, run->seat[0].weapon, sizeof before.weapon) == 0, "with the same weapons");
    }

    /* A won weapon goes into an empty slot, and the run in the save has it. */
    const int column = empty_column(run, 0);
    run->arsenal = 0xFFFE;
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK &&
                   act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, column), 0) == MOTECH_OK && racks()->badge[column] > 0,
               "an empty slot turns to a weapon");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, OK_ROW), 0) == MOTECH_OK && on_the_map(), "it is confirmed");
    TrialsRun kept;
    Test_Check(run->seat[0].weapon[column] > 0 &&
                   PlayerSave_GetRun(PlayerStore_Save(0), Trials_Endless(), &kept) == MOTECH_OK &&
                   memcmp(kept.seat[0].weapon, run->seat[0].weapon, sizeof kept.seat[0].weapon) == 0,
               "the run and its save carry it");
}

/** Tells whether a seat of a run owns a weapon that fits a slot and that no slot of it carries. */
static bool could_fill(const TrialsRun *run, int seat, int slot) {
    for (int weapon = 1; weapon < TRIALS_WEAPONS; weapon++) {
        const bool carried = memchr(run->seat[seat].weapon, weapon, sizeof run->seat[seat].weapon) != nullptr;
        if (!carried && TrialsRun_Owns(run, seat, weapon) && TrialsRun_Fits(slot, weapon)) {
            return true;
        }
    }
    return false;
}

/** The chooser of a climb is packed. An empty column is spare when the player owns a weapon for it, as the two of a climb own the start
 * of each other, and any other one stays empty whatever is pressed. The run of an authored map keeps the slots of the cartridge. */
static void racks_of_a_climb_are_packed(void) {
    int spares = 0, shut = 0;
    for (unsigned seed = 1; seed <= SEEDS; seed++) {
        const int seats = 1 + (int)(seed % 2);
        TrialsRun *run = climb(seed, seats, FIGHTER);
        Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK, "the chooser opens");
        for (int seat = 0; seat < seats; seat++) {
            Test_Check(racks()[seat].packed, "a rack of The Netherscape is packed");
            for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
                const bool empty = run->seat[seat].weapon[column] == TRIALS_NO_WEAPON;
                const bool spare = empty && could_fill(run, seat, column);
                Test_Check(racks()[seat].spare[column] == spare, "a column is spare when an owned weapon could fill it");
                spares += spare;
                shut += empty && !spare;
            }
        }
        for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
            const UI_SelectLoadout before = racks()[0];
            Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, column), 0) == MOTECH_OK, "a column is pressed");
            Test_Check((racks()[0].badge[column] >= 0) == (before.badge[column] >= 0 || before.spare[column]), "a spare column fills and a shut one never does");
        }
        TrialsProvider authored = *run->provider;
        authored.endless = false;
        const TrialsProvider *endless = run->provider;
        run->provider = &authored;
        for (int seat = 0; seat < seats; seat++) {
            Test_Check(!racks()[seat].packed, "a rack of any other run keeps its slots");
        }
        run->provider = endless;
    }
    Test_Check(spares > 0 && shut > 0, "the climbs had both kinds of empty columns");

    (void)climb(3, 1, FIGHTER_FIXED);
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK && racks()->fixed && !racks()->packed, "fixed weapons have nothing to pack");
}

/** Whatever a climb drew and wherever the cursor turns, a confirm leads back to the map. */
static void confirm_never_sticks(void) {
    for (unsigned seed = 1; seed <= SEEDS; seed++) {
        const int seats = 1 + (int)(seed % 2);
        TrialsRun *run = climb(seed, seats, FIGHTER);
        const TrialsResult won = {.won = true};
        if (seed % 3 == 0) {
            Test_Check(TrialsRun_Enter(run) == MOTECH_OK && TrialsRun_Finish(run, &won) == MOTECH_OK, "a level is won");
        }
        Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK, "the chooser opens");
        for (int seat = 0; seat < seats; seat++) {
            for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
                (void)racks();
                Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(seat, column), seat) == MOTECH_OK, "a slot turns");
            }
            (void)racks();
            Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(seat, OK_ROW), seat) == MOTECH_OK, "a player confirms");
        }
        Test_Check(on_the_map(), "the last confirm leads back to the map");
        for (int seat = 0; seat < seats; seat++) {
            int carried = 0;
            for (int slot = 1; slot < TRIALS_WEAPON_SLOTS; slot++) {
                const int8_t weapon = run->seat[seat].weapon[slot];
                carried += weapon != TRIALS_NO_WEAPON;
                Test_Check(weapon == TRIALS_NO_WEAPON || TrialsRun_Owns(run, seat, weapon), "only owned weapons are carried");
            }
            Test_Check(carried > 0, "and nobody goes on with none");
            Test_Check(run->seat[seat].weapon[0] == 0, "the melee weapon of a run stays, whatever is turned");
        }
    }
}

/** A refused confirm, by the run or by the page, lets every player choose again. */
static void refusal_opens_the_racks(void) {
    TrialsRun *run = climb(5, 2, FIGHTER);
    const int column = empty_column(run, 0);
    int shut = 0;
    EquipItem item;
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK, "the chooser opens");
    while (Equip_ItemAt(column, shut, &item) && TrialsRun_Owns(run, 0, item.weapon)) {
        shut++;
    }
    g_equipmentAndResultsScreen->panels[0].values[column] = shut; /* a weapon the run has not */
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT, 0) == MOTECH_OK &&
                   g_equipmentAndResultsScreen->panels[0].values[column] == -1,
               "DEFAULT gives the rack of the run back, with its empty column");
    g_equipmentAndResultsScreen->panels[0].values[column] = shut;
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, OK_ROW), 0) == MOTECH_OK && !Equip_PlayerIsChoosing(0), "the first confirms");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(1, OK_ROW), 1) == MOTECH_ERR_INVALID, "the run refuses the rack");
    Test_Check(top() == UI_SELECT_OWNER_EQUIPMENT && Equip_PlayerIsChoosing(0) && Equip_PlayerIsChoosing(1), "both choose again");
    g_equipmentAndResultsScreen->panels[0].values[column] = -1;

    s_close_status = MOTECH_ERR_CONTRACT;
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, OK_ROW), 0) == MOTECH_OK &&
                   act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(1, OK_ROW), 1) == MOTECH_ERR_CONTRACT &&
                   Equip_PlayerIsChoosing(0) && Equip_PlayerIsChoosing(1),
               "a page that does not close opens the racks too");
    s_close_status = MOTECH_OK;
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, OK_ROW), 0) == MOTECH_OK &&
                   act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(1, OK_ROW), 1) == MOTECH_OK && on_the_map(),
               "and the next confirm goes back to the map");

    s_open_status = MOTECH_ERR_CONTRACT;
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_ERR_CONTRACT && on_the_map(), "a page that does not open leaves nothing");
    s_open_status = MOTECH_OK;
}

/** A fighter with fixed weapons keeps them and looks at the chooser as anyone else. */
static void fixed_weapons_show(void) {
    TrialsRun *run = climb(3, 1, FIGHTER_FIXED);
    Test_Check(run->seat[0].kit.fixed && run->arsenal == 0, "the climb draws nothing for fixed weapons");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_LOADOUT, 0) == MOTECH_OK && racks()->fixed && racks()->item[0] != '\0', "the chooser opens");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_EQUIP_DEFAULT, 0) == MOTECH_OK && racks()->choosing, "DEFAULT leaves a fixed kit");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SelectEquipRow(0, OK_ROW), 0) == MOTECH_OK && on_the_map(), "and closes");
}

/* ---- the items ----------------------------------------------------------------------------------------------------------- */

/** The items open with an empty bag too, and neither the strap nor back starts a match. */
static void items_come_back(void) {
    TrialsRun *run = climb(9, 1, FIGHTER);
    memset(run->bag, 0, sizeof run->bag); /* the item of the start would move the cursor */
    for (int full = 0; full < 2; full++) {
        run->bag[TRIALS_ITEM_BULLETS] = (uint8_t)full;
        for (int way = 0; way < 2; way++) {
            Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_INVENTORY, 0) == MOTECH_OK && top() == UI_SELECT_OWNER_BAG, "the items open");
            Test_Check(UI_SelectStateGet()->bag.cursor == (full ? TRIALS_ITEM_BULLETS : 0), "the cursor finds what the bag holds");
            const int left = way == 0 ? act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_BAG_GO, 0) : act(MWUI_ACT_BACK, 0, 0);
            Test_Check(left == MOTECH_OK && on_the_map(), "the map stands again");
        }
    }
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_INVENTORY, 0) == MOTECH_OK &&
                   act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_BAG_CELL + TRIALS_ITEM_BULLETS, 0) == MOTECH_OK &&
                   run->brought[TRIALS_ITEM_BULLETS] == 1 && top() == UI_SELECT_OWNER_BAG,
               "an item is brought along");
    Test_Check(act(MWUI_ACT_ACTIVATE, UI_SELECT_ID_BAG_GO, 0) == MOTECH_OK && on_the_map() && run->brought[TRIALS_ITEM_BULLETS] == 1,
               "and waits on the map for its match");
}

/* ---- the strap and the list of the drawer -------------------------------------------------------------------------------- */

/** The map page laid out in a window, with the cursor on a row. */
typedef struct Page {
    MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    int count;
    MwuiNav nav;
} Page;

/** Lays the map page out. */
static void lay_out(Page *page, float w, float h, int focus) {
    const UI_ScreenDef *def = nullptr;
    for (int i = 0; i < s_def_count; i++) {
        def = s_defs[i]->owner == TRIALS_OWNER_CATALOG ? s_defs[i] : def;
    }
    Test_Check(def != nullptr, "the map page is registered");
    const MwuiNode *root = def->build(def->state, &focus);
    Test_Check(root != nullptr, "the map page builds");
    page->count = mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, w, h}, h / 240.0f, page->boxes, MWUI_HIT_MAX_BOXES);
    Test_Check(page->count > 0, "and is laid out");
    page->nav = (MwuiNav){.focus = focus};
}

/** Finds the solved row of an id. */
static const MwuiBox *row_of(const Page *page, int id) {
    const MwuiBox *found = nullptr;
    for (int i = 0; i < page->count; i++) {
        found = page->boxes[i].focusable && page->boxes[i].node->id == id ? &page->boxes[i] : found;
    }
    Test_Check(found != nullptr, "the row stands on the page");
    return found;
}

/** Tells whether the page has a window of an id. */
static bool has_view(const Page *page, int id) {
    bool found = false;
    for (int i = 0; i < page->count; i++) {
        found = found || (page->boxes[i].node->kind == MWUI_VIEWPORT && page->boxes[i].node->id == id);
    }
    return found;
}

/** Presses a key or a pad button on the page. */
static MwuiAction key(Page *page, MwuiInput input) { return mwui_nav_input(&page->nav, page->boxes, page->count, input, 0.0f, 0.0f); }

/** Counts the rooms that take the cursor on the page. */
static int open_rooms(const Page *page) {
    int count = 0;
    for (int i = 0; i < page->count; i++) {
        count += page->boxes[i].focusable && page->boxes[i].node->id >= TRIALS_ID_ROOM_FIRST;
    }
    return count;
}

/** The map of a new climb has one row, its start node, under the cursor. A win there gives one to three rows, one for each branch. */
static void map_starts_at_one_node(void) {
    static Page page;
    for (unsigned seed = 1; seed <= SEEDS; seed++) {
        TrialsRun *run = climb(seed, 1 + (int)(seed % 2), FIGHTER);
        const TrialsRoom start = *TrialsPage_Room(&run->page, run->at);
        lay_out(&page, 1280, 960, 0);
        Test_Check(open_rooms(&page) == 1 && page.nav.focus == TRIALS_ID_ROOM_FIRST + start.id, "the start node alone takes the cursor");
        for (int i = 0; i < start.opens; i++) {
            Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_ROOM_FIRST + start.open[i], 0) == MOTECH_ERR_INVALID && s_opened == 0,
                       "a branch is shut until the start node is won");
        }
        const TrialsResult won = {.won = true};
        Test_Check(TrialsRun_Enter(run) == MOTECH_OK && TrialsRun_Finish(run, &won) == MOTECH_OK, "the start node is won");
        lay_out(&page, 1280, 960, 0);
        Test_Check(open_rooms(&page) == start.opens && start.opens >= 1 && start.opens <= 3, "one, two or three branches take the cursor");
        for (int i = 0; i < start.opens; i++) {
            (void)row_of(&page, TRIALS_ID_ROOM_FIRST + start.open[i]);
        }
    }
}

/** The strap pulls the drawer out and hides it again, and never starts a match. A tap on a room leaves it away. */
static void strap_pulls_the_drawer(void) {
    TrialsRun *run = climb(13, 1, FIGHTER);
    const int room = TRIALS_ID_ROOM_FIRST + run->at, starts = s_starts;
    Test_Check(act(MWUI_ACT_FOCUS, TRIALS_ID_PULL, 0) == MOTECH_OK && !TrialDrawer_IsOut(), "the pointer on the strap pulls nothing");
    for (int i = 0; i < 2; i++) {
        Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && TrialDrawer_IsOut() && on_the_map(), "LOADOUT pulls the drawer out");
        Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && !TrialDrawer_IsOut() && on_the_map(), "HIDE puts it away");
    }
    Test_Check(act(MWUI_ACT_ACTIVATE, room, 0) == MOTECH_OK && !TrialDrawer_IsOut() && s_starts == starts + 1, "a tap on a room goes on and pulls nothing");
}

/** With the drawer out, keys and a pad walk from the room to every row of the list and back. With it away there is no list, and the options input
 * presses the strap. */
static void keys_reach_the_list(void) {
    static Page page;
    const TrialsRun *run = climb(13, 1, FIGHTER);
    const int room = TRIALS_ID_ROOM_FIRST + run->at;
    lay_out(&page, 1280, 960, 0);
    Test_Check(page.nav.focus == room && key(&page, MWUI_IN_DOWN).kind == MWUI_ACT_NONE && key(&page, MWUI_IN_RIGHT).kind == MWUI_ACT_NONE && page.nav.focus == room,
               "the cursor starts on the room, and with the drawer away no way leads off the map");
    const MwuiAction pull = key(&page, MWUI_IN_OPTIONS);
    Test_Check(pull.kind == MWUI_ACT_ACTIVATE && pull.id == TRIALS_ID_PULL && page.nav.focus == room, "the options input presses the strap");
    Test_Check(act(pull.kind, pull.id, 0) == MOTECH_OK && TrialDrawer_IsOut(), "which pulls the drawer out");
    lay_out(&page, 1280, 960, 0);
    Test_Check(page.nav.focus == room, "and leaves the cursor on its room");
    Test_Check(key(&page, MWUI_IN_RIGHT).id == TRIALS_ID_INVENTORY && key(&page, MWUI_IN_LEFT).id == room, "right leads to the list and left back");
    Test_Check(key(&page, MWUI_IN_DOWN).id == TRIALS_ID_INVENTORY && key(&page, MWUI_IN_DOWN).id == TRIALS_ID_LOADOUT &&
                   key(&page, MWUI_IN_DOWN).id == TRIALS_ID_OPTIONS && key(&page, MWUI_IN_DOWN).kind == MWUI_ACT_NONE,
               "down leads to it too and goes through it");
    Test_Check(key(&page, MWUI_IN_UP).id == TRIALS_ID_LOADOUT, "up comes back");
    lay_out(&page, 1280, 960, TRIALS_ID_LOADOUT);
    Test_Check(page.nav.focus == TRIALS_ID_LOADOUT, "a page built anew under the cursor leaves it in the list");
    const MwuiAction accept = key(&page, MWUI_IN_ACCEPT);
    Test_Check(accept.kind == MWUI_ACT_ACTIVATE && act(accept.kind, accept.id, 0) == MOTECH_OK && top() == UI_SELECT_OWNER_EQUIPMENT &&
                   act(MWUI_ACT_BACK, 0, 0) == MOTECH_OK && on_the_map() && TrialDrawer_IsOut(),
               "accept opens the chooser, and back returns to the map with the drawer out");
    Test_Check(key(&page, MWUI_IN_UP).id == TRIALS_ID_INVENTORY && key(&page, MWUI_IN_UP).id == room, "up from the first row goes back to the room");
    Test_Check(act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && !TrialDrawer_IsOut(), "the strap hides the drawer");
    lay_out(&page, 1280, 960, TRIALS_ID_OPTIONS);
    Test_Check(page.nav.focus == room, "and a cursor in the list goes back to its room");
    lay_out(&page, 1280, 960, TRIALS_ID_PEEK_UP);
    Test_Check(page.nav.focus == room, "a peek gives the cursor back to its room");
}

/** The first click presses a row of the list in every shape of window, for one fighter and for two, and leaves the cursor on the room. */
static void clicks_reach_the_list(void) {
    static const float sizes[][2] = {{640, 480}, {1080, 1920}, {1920, 1080}, {2560, 1080}, {3344, 2074}};
    static const int ids[] = {TRIALS_ID_INVENTORY, TRIALS_ID_LOADOUT, TRIALS_ID_OPTIONS, TRIALS_ID_PULL};
    static const MwuiWiden every = {0};
    static Page page;
    for (int seats = 1; seats <= 2; seats++) {
        const TrialsRun *run = climb(17, seats, FIGHTER);
        const int room = TRIALS_ID_ROOM_FIRST + run->at;
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
            const float w = sizes[s][0], h = sizes[s][1];
            TrialDrawer_Shut();
            lay_out(&page, w, h, 0);
            Test_Check(has_view(&page, MAP_PREVIEW_VIEW) == (seats == 1) && has_view(&page, TRIALS_ID_VIEW_SECOND) == (seats == 2),
                       "the lower window shows the arena of the room, or the second fighter");
            TrialDrawer_Show(TRIAL_DRAWER_LIST);
            for (int tick = 0; TrialDrawer_Step(1.0 / 60.0, mwui_square_columns(w, h, &every)).moved; tick++) {
                Test_Check(tick < 300, "the drawer comes to rest");
            }
            lay_out(&page, w, h, 0);
            Test_Check(has_view(&page, MAP_PREVIEW_VIEW) == (seats == 1), "and it still does with the drawer out");
            for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
                const MwuiRect at = row_of(&page, ids[i])->rect;
                Test_Check(at.x0 >= 0.0f && at.x1 <= w && at.y0 >= 0.0f && at.y1 <= h, "a row stands in the window");
                page.nav = (MwuiNav){.focus = room};
                const MwuiAction click = mwui_nav_input(&page.nav, page.boxes, page.count, MWUI_IN_POINTER_PRESS, (at.x0 + at.x1) * 0.5f,
                                                        (at.y0 + at.y1) * 0.5f);
                Test_Check(click.kind == MWUI_ACT_ACTIVATE && click.id == ids[i] && page.nav.focus == room, "a click presses it");
            }
        }
        TrialDrawer_Shut();
    }
}

/** The pointer on another room takes the cursor out of the list of the drawer, so the confirm after it starts that room and opens nothing. */
static void tap_takes_the_cursor_from_the_list(void) {
    static const int ids[] = {TRIALS_ID_INVENTORY, TRIALS_ID_LOADOUT, TRIALS_ID_OPTIONS};
    static Page page;
    TrialsRoom start;
    (void)climb_to_branches(&start);
    const int rooms[] = {TRIALS_ID_ROOM_FIRST + start.open[0], TRIALS_ID_ROOM_FIRST + start.open[1]};
    TrialDrawer_Shut();
    Test_Check(hover(rooms[0]) == MOTECH_OK && act(MWUI_ACT_ACTIVATE, TRIALS_ID_PULL, 0) == MOTECH_OK && TrialDrawer_IsOut(), "the drawer is out over a room");
    lay_out(&page, 1280, 960, 0);
    int shown = rooms[0];
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        lay_out(&page, 1280, 960, ids[i]);
        Test_Check(page.nav.focus == ids[i], "the cursor stays in the list over its room");
        shown = shown == rooms[0] ? rooms[1] : rooms[0];
        Test_Check(hover(shown) == MOTECH_OK && s_starts == 0, "the pointer chooses another room");
        lay_out(&page, 1280, 960, ids[i]); /* the page keeps the cursor it had when it is built anew */
        Test_Check(page.nav.focus == shown, "and the cursor goes to that room");
    }
    const MwuiAction accept = key(&page, MWUI_IN_ACCEPT);
    Test_Check(accept.kind == MWUI_ACT_ACTIVATE && accept.id == shown && act(accept.kind, accept.id, 0) == MOTECH_OK && s_starts == 1 && s_opened == 0,
               "so a confirm starts its match and opens no chooser");
    TrialDrawer_Shut();
}

/**
 * Runs the tests.
 * @return 0 when every test passes.
 */
int main(void) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(s_engine)) == MOTECH_OK, "the options a run reads");
    Sys_EngineBind(s_engine);
    g_localPlayerProfiles[0].player = -1; /* no card, so the save stays in memory */
    g_localPlayerProfiles[1].player = -1;
    UI_ScreensTrials();
    rooms_start_at_once();
    a_run_of_two_is_asked();
    every_room_is_one_tap_away();
    loadout_comes_back();
    racks_of_a_climb_are_packed();
    confirm_never_sticks();
    refusal_opens_the_racks();
    fixed_weapons_show();
    items_come_back();
    map_starts_at_one_node();
    strap_pulls_the_drawer();
    keys_reach_the_list();
    clicks_reach_the_list();
    tap_takes_the_cursor_from_the_list();
    TrialsFlow_Shutdown();
    motech_engine_destroy(s_engine);
    puts("trials_run_menu: ok");
    return 0;
}

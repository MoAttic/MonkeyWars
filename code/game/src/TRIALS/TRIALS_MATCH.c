/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Turns a room of a Trials run into a match of the cartridge: its preset, its seats and what the players bring.
 */
#include "TRIALS/TRIALS_MATCH.H"

#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/QUICKMATCH.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TYPES.H"
#include "assets/pack_cast.h"
#include "motech/rng.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "trials/trials_boss.h"

extern struct Model *Scene_FindActorDefinition(Shared_World *world, s32 kind, s32 character);
extern void Random_NameSeat(Shared_PlayerSettingsRecord *player);

/** The rows of opponents of a preset, and the sides of a room. */
enum { PRESET_ROWS = sizeof((Preset *)nullptr)->opponents / sizeof((Preset *)nullptr)->opponents[0] };
enum { SIDE_PLAYERS = 0, SIDE_OPPONENTS = 1 };
/** Definition class of a playable character in the world, and the weapon slots it lists. */
enum { CHARACTER_CLASS = 11, CHARACTER_SLOTS = 8 };
/** The fighters an ally is drawn from. */
enum { FIGHTERS = 13 };
/** The control mode of a champion, which is the one of the fighter beside a boss of the cartridge, and its health on top of that of
 * its character, in whole healths. */
enum { CONTROL_CHAMPION = 2, CHAMPION_STAMINA = 1 };
/** The health of a player who stands, in the fixed point of the game. */
enum { HEALTH_ONE = 256 };

/** The seats taken before the bots of the room sat down, one bit each, and whether the players got what they brought. */
static Com_SeatMask s_taken;
static bool s_supplied;

/** The run as it will be once it has entered the room a matchup shows, and whether the seats are filled for that. */
static TrialsRun s_ahead;
static bool s_looks;

/** Finds the run the seats are filled for, nullptr for none. */
static const TrialsRun *run_of_match(void) {
    return s_looks ? &s_ahead : TrialsFlow_Run();
}

/**
 * Finds the boss that takes the first row of opponents: one of the cartridge or a champion.
 * @param room The room.
 * @return Its character number, or -1 for a room with no boss.
 */
static int lead_of(const TrialsRoom *room) {
    const int champion = TrialsBoss_Champion(room->boss);
    return champion >= 0 ? champion : TrialsBoss_Character(room->boss);
}

/**
 * Finds the character whose place in the preset a fighter takes. A byte cannot hold the number of a pack fighter.
 * @param character The fighter.
 * @return The character.
 */
static u8 row_character(int character) {
    return (u8)((character < PACK_CHARACTER_FIRST ? character : FIGHTER_BODY_CHARACTER) + 1);
}

/**
 * Fills a preset from a room. A boss of the cartridge or a champion comes first, then the bots, as Stage_PlaceStageOpponents
 * needs them.
 * @param room The room.
 * @param preset Receives the preset.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a room with more fighters than a preset holds.
 */
int TrialsMatch_FillPreset(const TrialsRoom *room, Preset *preset) {
    int rows = 0;

    *preset = (Preset){.time = room->minutes, .lives = room->respawns};
    const int boss = lead_of(room);
    if (room->bots + (boss >= 0 ? 1 : 0) > PRESET_ROWS) {
        return MOTECH_ERR_INVALID;
    }
    if (boss >= 0) {
        const u8 row[4] = {row_character(boss), room->tier, SIDE_OPPONENTS, 0};
        memcpy(preset->opponents[rows++], row, sizeof row);
    }
    for (int i = 0; i < room->bots; i++) {
        const u8 row[4] = {row_character(room->bot[i].character), room->bot[i].tier, SIDE_OPPONENTS, 0};
        memcpy(preset->opponents[rows++], row, sizeof row);
    }
    if (room->mode == TRIALS_TEAM) {
        preset->limit = room->goal;
    } else {
        preset->score = room->goal;
    }
    return MOTECH_OK;
}

/**
 * Arms a seat with the weapons its fighter owns.
 * @param record The seat.
 */
void TrialsMatch_ArmOwn(Shared_PlayerSettingsRecord *record) {
    const struct Model *model = Scene_FindActorDefinition(&g_world, CHARACTER_CLASS, record->character);

    memset(record->weapons, 0, sizeof record->weapons);
    memset(record->loadout, 0, sizeof record->loadout);
    memset(record->packWeapons, 0, sizeof record->packWeapons);
    record->drawnRack = 0;
    for (int slot = 0; model != nullptr && slot < CHARACTER_SLOTS; slot++) {
        const s32 weapon = Weapon_IndexOfModelId(model->slots[slot]);
        if (weapon >= 0) {
            record->weapons[weapon] = 1;
            record->loadout[weapon] = (u8)slot;
        }
    }
}

/**
 * Arms the players of a run. A supply brings ammunition for every weapon with each spawn, as a drawn rack does.
 * @param run The run.
 */
static void arm_players(const TrialsRun *run) {
    for (int i = 0; i < run->seats; i++) {
        Shared_PlayerSettingsRecord *record = TrialsFlow_Seat(i);
        const TrialsSeat *seat = &run->seat[i];
        s32 rack[EQUIP_ITEM_COLUMNS];
        if (seat->kit.fixed) {
            TrialsMatch_ArmOwn(record);
        } else {
            for (int column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
                rack[column] = Equip_ColumnEntry(column, seat->weapon[column]);
            }
            Equip_ArmRecord(record, rack);
        }
        record->drawnRack = TrialsRun_Brings(run, TRIALS_ITEM_SUPPLY) > 0;
    }
}

/**
 * Seeds the match a run has entered, arms its players and fills its preset.
 * @param run The run.
 * @return The preset, or nullptr for a room with more fighters than it holds.
 */
static Preset *ready_match(const TrialsRun *run) {
    static Preset preset;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->partner == PARTNER_ALLY) {
            record->enabled = 0; /* the ally of the match before left */
            record->partner = PARTNER_NONE;
        }
    }
    Com_RngReseedMatch(TrialsRun_MatchSeed(run));
    arm_players(run);
    const TrialsRoom *room = TrialsPage_Room(&run->page, run->at);
    return TrialsMatch_FillPreset(room, &preset) == MOTECH_OK ? &preset : nullptr;
}

/**
 * Enters the room under the cursor of the run in play: keeps the run, seeds the match, arms the players and fills the preset.
 * @return The preset, or nullptr when there is no room to enter.
 */
Preset *TrialsMatch_Start(void) {
    const TrialsRun *run = TrialsFlow_Run();

    s_looks = false;
    if (run == nullptr || TrialsFlow_EnterMatch() != MOTECH_OK) {
        return nullptr;
    }
    s_supplied = false;
    return ready_match(run);
}

Preset *TrialsMatch_Look(void) {
    const TrialsRun *run = TrialsFlow_Run();

    if (run == nullptr) {
        return nullptr;
    }
    s_ahead = *run;
    s_looks = TrialsRun_Enter(&s_ahead) == MOTECH_OK;
    return s_looks ? ready_match(&s_ahead) : nullptr;
}

/**
 * Tells whether a fighter plays in a room already.
 * @param run The run, on the room.
 * @param room The room.
 * @param character The fighter.
 * @return True for a bot of the room and for a player.
 */
static bool in_room(const TrialsRun *run, const TrialsRoom *room, int character) {
    for (int i = 0; i < room->bots; i++) {
        if (room->bot[i].character == character) {
            return true;
        }
    }
    for (int i = 0; i < run->seats; i++) {
        if (Fighter_Number(TrialsFlow_Seat(i)) == character) {
            return true;
        }
    }
    return false;
}

/**
 * Seats the ally beside the players: a hard bot on their side, with its own weapons. The seed of the match draws the fighter.
 * @param run The run.
 * @param room The room.
 */
static void seat_ally(const TrialsRun *run, const TrialsRoom *room) {
    static const uint8_t fighters[FIGHTERS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18};
    int free[FIGHTERS], count = 0, seat = -1;
    MoTechRng rng;
    uint32_t at = 0;

    for (int i = 0; i < FIGHTERS; i++) {
        if (!in_room(run, room, fighters[i])) {
            free[count++] = fighters[i];
        }
    }
    for (int order = 0; order < RUNNER_CARTRIDGE_SLOTS && seat < 0; order++) {
        if (g_gameSettings.playerSettings[Runner_JoinSlot(order)].enabled != 1) {
            seat = Runner_JoinSlot(order);
        }
    }
    motech_rng_seed(&rng, TrialsRun_MatchSeed(run), motech_rng_key("monkeywars.trials.ally.1"));
    if (seat < 0 || motech_rng_range_u32(&rng, 0, (uint32_t)count, &at) != MOTECH_OK) {
        G_Fatal("trials: the ally found no seat beside %d players and %d bots", run->seats, (int)room->bots);
    }
    Shared_PlayerSettingsRecord *ally = &g_gameSettings.playerSettings[seat];
    ally->enabled = 1;
    ally->locked = 1;
    ally->partner = PARTNER_ALLY;
    ally->watched = 0;
    ally->slot = (u8)seat;
    ally->variant = 0;
    Fighter_Seat(ally, free[at]);
    ally->rank = SIDE_PLAYERS;
    ally->team = TRIALS_HARD;
    Random_NameSeat(ally);
    TrialsMatch_ArmOwn(ally);
}

/** Seats the ally, after the bots of the match before left and before those of this one sit down. */
void TrialsMatch_SeatOthers(void) {
    const TrialsRun *run = run_of_match();
    const TrialsRoom *room = run != nullptr ? TrialsPage_Room(&run->page, run->at) : nullptr;

    if (room == nullptr) {
        G_Fatal("trials: a match started with no room");
    }
    if (TrialsRun_Brings(run, TRIALS_ITEM_ALLY) > 0) {
        seat_ally(run, room);
    }
    s_taken = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        s_taken |= g_gameSettings.playerSettings[i].enabled == 1 ? Com_SeatBit(i) : 0;
    }
}

/**
 * Gives the pack fighters of the room their looks, since a byte of the preset cannot hold their numbers, and a champion its
 * health.
 */
void TrialsMatch_SeatLooks(void) {
    const TrialsRun *run = run_of_match();
    const TrialsRoom *room = run != nullptr ? TrialsPage_Room(&run->page, run->at) : nullptr;
    const int lead = room != nullptr ? lead_of(room) : -1;
    /* The rows of the preset took the free seats in the order of joining, the boss first. */
    int row = lead >= 0 ? -1 : 0;

    for (int order = 0; room != nullptr && order < RUNNER_SLOTS && row < room->bots; order++) {
        const int seat = Runner_JoinSlot(order);
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        if (record->enabled != 1 || Com_SeatIn(s_taken, seat)) {
            continue;
        }
        const int character = row >= 0 ? room->bot[row].character : lead;
        if (character >= PACK_CHARACTER_FIRST) {
            Fighter_Seat(record, character);
        }
        if (row < 0 && room->kind == TRIALS_MINI_BOSS) {
            /* A seat with this mode has a bar for its health, stays down once it falls, and its fall wins the match. */
            record->controlMode = CONTROL_CHAMPION;
            record->stamina = CHAMPION_STAMINA;
            g_gameSettings.counters.enabled = 1;
        }
        row++;
    }
}

/**
 * Gives a player what the run brought.
 * @param player The player.
 * @param run The run.
 */
static void supply(SharedPlayer *player, const TrialsRun *run) {
    /* The pickups of the arenas that hold the same: their item ids. */
    static const struct {
        TrialsItem item;
        s32 pickup;
    } rounds[] = {{TRIALS_ITEM_BULLETS, 3014}, {TRIALS_ITEM_ENERGY, 3012}, {TRIALS_ITEM_EXPLOSIVES, 3016}};
    enum { ULTRA_HEALTH = 1704 };

    for (size_t i = 0; i < sizeof rounds / sizeof rounds[0]; i++) {
        for (int n = TrialsRun_Brings(run, rounds[i].item); n > 0; n--) {
            (void)Pickup_ApplyAmmo(player, Pickup_FindWeapon(rounds[i].pickup));
        }
    }
    if (TrialsRun_Brings(run, TRIALS_ITEM_ULTRA_HEALTH) > 0) {
        (void)Pickup_ApplyHealth(player, Pickup_FindHealth(ULTRA_HEALTH));
    }
}

/** Hands what was brought to the players, once, in the first frame they stand in the arena. */
void TrialsMatch_Frame(void) {
    const TrialsRun *run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Run() : nullptr;
    SharedPlayer *const players = (SharedPlayer *)g_gameSession.menu[0].m_Players;

    if (s_supplied || run == nullptr || players == nullptr) {
        return;
    }
    for (int i = 0; i < g_gameSession.menu[0].count; i++) {
        SharedPlayer *player = &players[i];
        const bool seated = player->record != nullptr && player->record->enabled == 1;
        if (seated && Player_IsHumanSeat(player) && player->health >= HEALTH_ONE) {
            supply(player, run);
            s_supplied = true;
        }
    }
}

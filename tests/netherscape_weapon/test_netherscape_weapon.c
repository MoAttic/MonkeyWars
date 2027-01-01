/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weapon a climb of The Netherscape draws for a fighter is the one the map and the notice before
 * the match show, the only one beside the war hammer that the fighter brings into the arena, the
 * one in hand there and one that fires at once. The run, the pages, the match start and the spawn
 * are the game's. The world and its characters are the test's own. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/QUICKMATCH.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/select_state.h"

#include <stdio.h>
#include <string.h>

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon);
extern void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);

enum {
    SEEDS = 160,
    FIGHTER = 5,
    FIGHTER_FIXED = 14,
    CAPACITY = 200,
    STALE_WEAPON = 3,
    STALE_PACK_WEAPON = 30000,
    TRIES = 64,
    WHEEL = 8
};
/** Every weapon a climb can draw, one bit each. */
enum { EVERY_DRAW = 0xFFFE };

static MoTechEngine *s_engine;
static SharedPlayer s_players[TRIALS_RUN_SEATS];
static struct ControllerProfile s_pads[TRIALS_RUN_SEATS];

/** The character of every fighter: the war hammer, the Mag 60, the Grenades and the Boomerang, and
 * room for ammunition. */
static union {
    struct Model model;
    struct Character record;
    u8 bytes[1024];
} s_fighter;

struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    (void)world, (void)kind, (void)character;
    return &s_fighter.model;
}
s32 Particle_CountOwnerListOneEffects(struct EffectSystem *effects, void *owner) {
    return (void)effects, (void)owner, 0;
}

static void fill_fighter(void) {
    static const s32 slots[] = {0, 3, 10, 1};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; i++) {
        s_fighter.model.slots[i] = WEAPON_MODEL_ID_BASE + slots[i];
    }
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        s_fighter.record.caps[i] = CAPACITY;
    }
}

/** Starts a climb. Every seat still has the weapons of an earlier match, and a bot plays the second
 * one when asked. */
static TrialsRun *climb(unsigned seed, int seats, bool bot, s8 character) {
    char text[16];
    Com_Text(text, sizeof text, "%u", seed);
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), "g_rngSeed", text) == MOTECH_OK,
               "the seed is pinned");
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < seats; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        record->enabled = 1;
        record->character = character;
        record->weapons[STALE_WEAPON] = 1;
        record->loadout[STALE_WEAPON] = 1;
        record->packWeapons[2] = STALE_PACK_WEAPON;
        record->locked = record->partner = bot && i == 1;
    }
    g_gameSettings.local = 1;
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Com_Text(UI_SelectStateGet()->trial.campaign.graph, TRIALS_KEY_BYTES, "%s", TRIALS_ENDLESS_KEY);
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "the climb starts");
    return TrialsFlow_Run();
}

/** Finds the one weapon a new climb gave a seat beside the war hammer. */
static s32 rolled(const TrialsRun *run, int seat) {
    s32 weapon = TRIALS_NO_WEAPON;
    int count = 0;
    for (int slot = 1; slot < TRIALS_WEAPON_SLOTS; slot++) {
        if (run->seat[seat].weapon[slot] != TRIALS_NO_WEAPON) {
            weapon = (u8)run->seat[seat].weapon[slot];
            count++;
        }
    }
    Test_Check(count == 1 && weapon > 0, "a climb draws one weapon for each fighter");
    return weapon;
}

/** Checks that a fighter carries one weapon alone into the match, and that the map shows none beside the fighters. */
static void shows(int seat, s32 weapon) {
    static TrialsCatalog catalog;
    int carried[CONSOLE_FRAME_BADGES];
    const int picture = Results_GetWeaponIconValue(weapon);
    Test_Check(TrialsFlow_Catalog(&catalog) == MOTECH_OK && catalog.loadout.badges == 0, "the map shows no weapon beside a fighter");
    Test_Check(Menu_TrialLoadout(seat, carried, CONSOLE_FRAME_BADGES) == 1 && carried[0] == picture,
               "the fighter carries the drawn weapon alone, whatever an earlier match left");
}

/** Spawns a player of the match, as each round and each respawn does. */
static SharedPlayer *spawn(int seat) {
    SharedPlayer *player = &s_players[seat];
    memset(player, 0, sizeof *player);
    player->record = &g_gameSettings.playerSettings[seat];
    player->playerIndex = seat;
    player->controller = &s_pads[seat];
    player->computerControlled = player->record->locked;
    player->actor.kind = 1;
    player->actor.definition = &s_fighter;
    for (int i = 0; i < WEAPON_COUNT; i++) {
        player->slots[i].kind = 1;
        player->slots[i].category = 1;
    }
    Player_ResetPlayerWeapons(player);
    return player;
}

/** Checks that a player holds the drawn weapon, can fire it and owns no other one but the war
 * hammer. */
static void holds(SharedPlayer *player, s32 weapon) {
    Test_Check(player->selectedWeapon == weapon && player->requestedWeapon == weapon &&
                   player->queuedAction == weapon,
               "the drawn weapon is in hand");
    Test_Check(Playerai_PlayerHasAmmoForWeapon(player, weapon) != 0, "and fires at once");
    for (int i = 0; i < WEAPON_COUNT; i++) {
        const bool owned = i == 0 || i == weapon;
        Test_Check((player->slots[i].kind == 1) == owned &&
                       (player->slots[i].category >= 0) == owned &&
                       (player->record->weapons[i] == 1) == owned,
                   "no other weapon comes along");
    }
    for (int place = 0; place < WHEEL; place++) {
        Test_Check(player->record->packWeapons[place] == 0 && player->packs[place].owned == 0,
                   "nor a pack weapon of an earlier match");
    }
}

/** The weapon that is drawn, the one that is shown and the one in hand are one, for one fighter and
 * for two. */
static void the_roll_comes_along(void) {
    unsigned drawn = 0;
    for (unsigned seed = 1; seed <= SEEDS; seed++) {
        const int seats = 1 + (int)(seed % 2);
        TrialsRun *run = climb(seed, seats, false, FIGHTER);
        s32 weapon[TRIALS_RUN_SEATS];
        for (int seat = 0; seat < seats; seat++) {
            weapon[seat] = rolled(run, seat);
            drawn |= 1U << (unsigned)weapon[seat];
            shows(seat, weapon[seat]);
        }
        Test_Check(TrialsMatch_Start() != nullptr, "the match starts");
        for (int seat = 0; seat < seats; seat++) {
            holds(spawn(seat), weapon[seat]);
        }
    }
    Test_Check(drawn == EVERY_DRAW, "every weapon was drawn once at least");
}

/** A bot as Player 2 brings its own draw and reaches for nothing its fighter would own elsewhere.
 */
static void a_bot_keeps_its_roll(void) {
    s32 allowed[WHEEL];
    for (int i = 0; i < WHEEL; i++) {
        allowed[i] = 1;
    }
    for (unsigned seed = 1; seed <= SEEDS; seed++) {
        const s32 weapon = rolled(climb(seed, 2, true, FIGHTER), 1);
        shows(1, weapon);
        Test_Check(TrialsMatch_Start() != nullptr, "the match starts");
        SharedPlayer *bot = spawn(1);
        holds(bot, weapon);
        for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
            bot->ammo[i] = CAPACITY;
        }
        static AiController brain;
        brain.player = (void *)bot;
        bot->selectedWeapon = 0;
        bool reached = false;
        for (int i = 0; i < TRIES; i++) {
            bot->record->team = (u8)(i % 3);
            Nav_SelectAvailableWeapon(&brain, allowed);
            Test_Check(bot->requestedWeapon == 0 || bot->requestedWeapon == weapon,
                       "the bot reaches for its rack alone");
            reached = reached || bot->requestedWeapon == weapon;
        }
        Test_Check(reached, "and for the drawn weapon");
    }
}

/** The first column stays the one in hand, and a supply brings the ammunition of the whole rack. */
static void a_full_rack_and_a_supply(void) {
    static const int8_t rack[TRIALS_WEAPON_SLOTS] = {0, 5, 3, 7, 8, 10};
    TrialsRun *run = climb(1, 1, false, FIGHTER);
    run->arsenal = EVERY_DRAW;
    Test_Check(TrialsRun_Arm(run, 0, rack) == MOTECH_OK && TrialsMatch_Start() != nullptr,
               "a full rack goes in");
    const SharedPlayer *player = spawn(0);
    Test_Check(player->selectedWeapon == rack[1] && player->ammo[0] == 50 && player->ammo[1] == 0 &&
                   player->ammo[2] == 0,
               "the first column is in hand and brings its bullets alone");

    run = climb(1, 1, false, FIGHTER);
    run->arsenal = EVERY_DRAW;
    run->bag[TRIALS_ITEM_SUPPLY] = 1;
    Test_Check(TrialsRun_Arm(run, 0, rack) == MOTECH_OK &&
                   TrialsRun_Use(run, TRIALS_ITEM_SUPPLY) == MOTECH_OK &&
                   TrialsMatch_Start() != nullptr,
               "a supply comes along");
    player = spawn(0);
    Test_Check(player->ammo[0] > 0 && player->ammo[1] > 0 && player->ammo[2] > 0,
               "and every weapon of the rack has ammunition");
}

/** A fighter with fixed weapons brings its own, with no pack weapon of an earlier match. */
static void fixed_weapons_stay(void) {
    const TrialsRun *run = climb(1, 1, false, FIGHTER_FIXED);
    Test_Check(run->seat[0].kit.fixed && TrialsMatch_Start() != nullptr, "the match starts");
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[0];
    Test_Check(record->weapons[0] == 1 && record->weapons[3] == 1 && record->weapons[10] == 1 &&
                   record->weapons[1] == 1 && record->packWeapons[2] == 0,
               "it brings its own weapons alone");
}

/** The two player trial of the cartridge is as it was: with no weapon at the first place the war
 * hammer is in hand, with bullets alone. */
static void the_cartridge_trial_stays(void) {
    const s32 rack[EQUIP_ITEM_COLUMNS] = {0,  -1, -1, 6,
                                          -1, -1}; /* the Plasma Rifle as the third gun */
    (void)climb(1, 1, false, FIGHTER);
    g_gameSettings.controllerMode = PARTNER_MODE_TWO_PLAYER;
    Equip_ArmRecord(&g_gameSettings.playerSettings[0], rack);
    g_gameSettings.playerSettings[0].drawnRack = 1;
    const SharedPlayer *player = spawn(0);
    Test_Check(player->selectedWeapon == 0 && player->slots[7].kind == 1,
               "the war hammer is in hand and the rack is carried");
    Test_Check(player->ammo[0] == 50 && player->ammo[1] == 0 && player->ammo[2] == 0,
               "with bullets alone");
}

/**
 * Runs the tests.
 * @return 0 when every test passes.
 */
int main(void) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(s_engine)) == MOTECH_OK,
               "the options a run reads");
    Sys_EngineBind(s_engine);
    Com_RngReseed(1); /* the engine seeds at boot, before any room */
    g_localPlayerProfiles[0].player = -1; /* no card, so the save stays in memory */
    g_localPlayerProfiles[1].player = -1;
    fill_fighter();
    the_roll_comes_along();
    a_bot_keeps_its_roll();
    a_full_rack_and_a_supply();
    fixed_weapons_stay();
    the_cartridge_trial_stays();
    TrialsFlow_Shutdown();
    motech_engine_destroy(s_engine);
    puts("netherscape_weapon: ok");
    return 0;
}

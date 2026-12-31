/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The name over the gauge of a boss. Every champion and every boss of a Trials room is seated by the real match start in all
 * three tiers, which pick its costume, and its gauge must show the name of the character and never the one of the costume. The
 * cast of packs and the models are the test's own. */
#include <stdio.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ENGINE/SCENE_LOADLEVELRESOURCES.H"
#include "FRONTEND/STAGE_PLACESTAGEOPPONENTS.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/QUICKMATCH.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "trials/trials_boss.h"
#include "ui/screens/select_state.h"

extern struct Preset *g_currentStagePreset;

enum { TIERS = 3, ADON = 5 };

typedef struct Named {
    const char *boss, *name;
} Named;

static const Named k_champions[] = {
    {"turok", "TUROK"},
    {"mantid-drone", "MANTID DRONE"},
    {"campaigner", "CAMPAIGNER"},
    {"fireborn", "FIREBORN"},
    {"mantid-soldier", "MANTID SOLDIER"},
    {"adon", "ADON"},
    {"lord-of-the-dead", "LORD OF THE DEAD"},
    {"elite-guard", "ELITE GUARD"},
    {"guardian", "GUARDIAN"},
    {"juggernaut", "JUGGERNAUT"},
    {"oblivion-spawn", "OBLIVION SPAWN"},
    {"raptor", "RAPTOR"},
    {"mantid-mites", "MANTID MITES"},
    {"fixture:scout", "Scout Of The Yard"},
};
/* Bastille has two gauges. The first is its shield, and the one its control mode names is its health. */
static const Named k_bosses[] = {{"bastille", "BASTILLE"}, {"syra", "SYRA"}, {"symbiont", "SYMBIONT"}, {"tal-set", "TAL SET"}};

struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    (void)world, (void)kind, (void)character;
    return nullptr;
}

/**
 * Seats the fighters of a room as the start of its match does.
 * @param room The room.
 */
static void start(const TrialsRoom *room) {
    static struct Preset preset;
    TrialsRun *run = TrialsFlow_Run();
    run->page.rooms = 1;
    run->page.room[0] = *room;
    run->at = room->id;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].controlMode = 0;
    }
    Test_Check(TrialsMatch_FillPreset(room, &preset) == MOTECH_OK, "the room fits a preset");
    g_currentStagePreset = &preset;
    Stage_PlaceStageOpponents();
    TrialsMatch_SeatLooks();
}

/**
 * Finds the seat with a gauge.
 * @return The one seat with a control mode.
 */
static Shared_PlayerSettingsRecord *lead(void) {
    Shared_PlayerSettingsRecord *found = nullptr;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->enabled == 1 && record->controlMode != 0) {
            Test_Check(found == nullptr, "a room has one boss");
            found = record;
        }
    }
    Test_Check(found != nullptr, "the boss is seated");
    return found;
}

/**
 * Checks the name over the gauge of a boss in every tier.
 * @param named The boss and the name it must show.
 * @param kind TRIALS_BOSS or TRIALS_MINI_BOSS.
 */
static void shows(const Named *named, TrialsKind kind) {
    for (int tier = 0; tier < TIERS; tier++) {
        TrialsRoom room = {.kind = kind, .level = 1, .mode = TRIALS_TEAM, .tier = (uint8_t)tier, .minutes = 10, .respawns = 1};
        Com_Text(room.boss, sizeof room.boss, "%s", named->boss);
        start(&room);
        SharedPlayer player = {.record = lead()};
        Hud *hud = (Hud *)&g_gameSession.hud;
        memset(hud, 0, sizeof *hud);
        Scene_StartStatusBar(&player);
        const Bar *bar = &hud->bars[player.record->controlMode - 1];
        if (bar->enabled == 0 || strcmp(bar->label, named->name) != 0) {
            (void)fprintf(stderr, "%s in tier %d has the gauge of \"%s\"\n", named->boss, tier,
                          bar->enabled != 0 ? (const char *)bar->label : "");
            Test_Check(false, "the gauge has the name of the character");
        }
        Test_Check(strcmp(Fighter_Label(player.record), named->name) == 0, "every other line names it alike");
    }
}

/** A bot of the same character beside its champion keeps the name of its costume. */
static void a_bot_keeps_its_name(void) {
    const TrialsRoom room = {.kind = TRIALS_MINI_BOSS, .level = 1, .mode = TRIALS_TEAM, .boss = "adon", .tier = 1, .minutes = 10,
                             .respawns = 1, .bots = 1, .bot = {{.character = ADON, .tier = 1}}};
    start(&room);
    const Shared_PlayerSettingsRecord *champion = lead();
    int bots = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->enabled == 1 && record->locked != 0 && record != champion) {
            Test_Check(strcmp(Fighter_Label(record), "SEEKER") == 0, "the bot is SEEKER");
            bots++;
        }
    }
    Test_Check(bots == 1 && strcmp(Fighter_Label(champion), "ADON") == 0, "and the champion is ADON");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options are there");
    Sys_EngineBind(engine);
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_localPlayerProfiles[0].fresh = 1; /* a player with no card, whose save stays in memory */
    UI_SelectStateGet()->trial.campaign = (TrialsCampaign){.graph = TRIALS_ENDLESS_KEY};
    Test_Check(TrialsFlow_Begin() == MOTECH_OK && TrialsFlow_Run() != nullptr, "a run starts");

    int champions = 0;
    while (TrialsBoss_ChampionAt(champions) != nullptr) {
        champions++;
    }
    Test_Check(champions == (int)(sizeof k_champions / sizeof k_champions[0]), "every champion has its name here");
    for (size_t i = 0; i < sizeof k_champions / sizeof k_champions[0]; i++) {
        shows(&k_champions[i], TRIALS_MINI_BOSS);
    }
    for (size_t i = 0; i < sizeof k_bosses / sizeof k_bosses[0]; i++) {
        shows(&k_bosses[i], TRIALS_BOSS);
    }
    a_bot_keeps_its_name();

    TrialsFlow_Shutdown();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("boss_bar: ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A climb of The Netherscape from match to match. Each boss falls to Player Victory, song 50 of the cartridge, and every other match ends in
 * the menu music. The climb counts on after a boss and never ends with a win. Its map shows the lives, the floor and the best floor, and
 * the links of the rooms it left behind are broken. The Trials of the cartridge keep their music. The run, its flow, its save and
 * the music calls are the game's. The mixer and the page of the results are the test's own. */
#include <stdio.h>
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/MUSIC_TRACKS.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/trials_screens.h"

enum { FIGHTER = 5, MATCHES_MOST = 200, PAGES = 3 };

static MoTechEngine *s_engine;
static uint32_t s_playing; /* the song the mixer got last */
static bool s_loops;       /* and whether it was asked to repeat */
static bool s_over;        /* whether it has played to its end */
static int s_results;      /* how often the results opened */

struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    (void)world, (void)kind, (void)character;
    return nullptr;
}
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)gain;
    s_playing = track;
    s_loops = loop;
    s_over = false;
    return MOTECH_OK;
}
bool S_MusicOver(void) {
    return s_over;
}
void Achieve_OpenResultsFrontend(void) {
    s_results++;
}
void Achieve_GiveReward(s32 code, const char *name) {
    (void)code, (void)name;
}

/** Starts a climb. */
static TrialsRun *climb(const char *seed, int seats) {
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), "g_rngSeed", seed) == MOTECH_OK, "the seed is pinned");
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < seats; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].character = FIGHTER;
    }
    g_gameSettings.local = 1;
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Com_Text(UI_SelectStateGet()->trial.campaign.graph, TRIALS_KEY_BYTES, "%s", TRIALS_ENDLESS_KEY);
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "the climb starts");
    return TrialsFlow_Run();
}

/** Plays the room under the cursor and ends its round as the game does: the menu music first, then the result. */
static void play(bool won) {
    Test_Check(TrialsFlow_EnterMatch() == MOTECH_OK, "the room is entered");
    Test_Check(G_MusicArena(MUSIC_TRACK_ARENA_FIRST) == MOTECH_OK && s_loops, "the match has its music");
    const int opened = s_results;
    g_gameSettings.counters.humanWon = won;
    G_MusicRoundEnd();
    TrialsFlow_EndMatch();
    Test_Check(s_results == opened + 1, "the results open");
}

/** Reads the map. */
static const TrialMap *map_of_run(void) {
    TrialsCatalog catalog = {0};
    Test_Check(TrialsFlow_Catalog(&catalog) == MOTECH_OK && catalog.map != nullptr, "the map stands");
    return catalog.map;
}

/** Puts the cursor on the highest open room, which leads up soonest. */
static void go_up(TrialsRun *run) {
    for (int i = run->page.rooms; i-- > 0;) {
        if (TrialsRun_Focus(run, run->page.room[i].id) == MOTECH_OK) {
            return;
        }
    }
    Test_Check(false, "a room is always open");
}

/** Checks the song after a win, and what follows it. */
static void hear(bool boss) {
    if (!boss) {
        Test_Check(s_playing == MUSIC_TRACK_MENU, "a room with no boss ends in the menu music");
        return;
    }
    static_assert(MUSIC_TRACK_VICTORY == 0x32, "Player Victory is song 50 of the cartridge");
    Test_Check(s_playing == MUSIC_TRACK_VICTORY && !s_loops, "a boss falls to Player Victory, once");
    G_MusicStep();
    Test_Check(s_playing == MUSIC_TRACK_VICTORY, "which plays on over the map");
    s_over = true;
    G_MusicStep();
    Test_Check(s_playing == MUSIC_TRACK_MENU && !s_over, "and leaves the menu music after it");
    G_MusicStep();
    Test_Check(s_playing == MUSIC_TRACK_MENU, "which stays");
}

/** A climb over three pages: the floor counts up by itself, past every boss, and no win ends it. */
static void counts_on(void) {
    TrialsRun *run = climb("7", 1);
    int bosses = 0, gates = 0, matches = 0;
    while (run->page.number < PAGES && matches++ < MATCHES_MOST) {
        go_up(run);
        const TrialsRoom room = *TrialsFlow_Room();
        const int page = run->page.number, floor = map_of_run()->tally.floor;
        const bool boss = TrialsKind_HasBoss(room.kind);
        play(true);
        hear(boss);
        const TrialMap *map = map_of_run();
        Test_Check(run->phase == TRIALS_PHASE_MAP && TrialsFlow_NextPage() == TRIALS_OWNER_CATALOG, "a win leads back to the map, also over a boss");
        Test_Check(map->tally.floor >= floor && map->tally.floor >= TrialsRoom_Floor(room.id), "the floor never counts down");
        Test_Check(map->tally.lives == run->lives && run->lives >= 3, "the map counts the lives of the run");
        bosses += boss;
        if (run->page.number != page) {
            gates++;
            Test_Check(boss && map->tally.floor == gates * TRIALS_FLOORS + 1, "a gate leads to the next floor at once");
        }
    }
    Test_Check(run->page.number == PAGES && gates == PAGES && bosses >= gates, "the climb goes on past every gate");
}

/** The rooms a page turn leaves behind are lost, with every link to them, and the ones that were won stay. */
static void breaks_links(void) {
    TrialsRun *run = climb("7", 1);
    for (int i = 0; i < map_of_run()->rooms; i++) {
        Test_Check(map_of_run()->room[i].stage != TRIAL_STAGE_LOST, "nothing is lost at the foot of a climb");
    }
    while (run->page.number == 0) {
        go_up(run);
        play(true);
    }
    const TrialMap *map = map_of_run();
    int lost = 0, won = 0;
    for (int i = 0; i < map->rooms; i++) {
        const TrialMapRoom *room = &map->room[i];
        const bool behind = room->floor < TRIALS_FLOORS;
        lost += room->stage == TRIAL_STAGE_LOST;
        won += behind && room->stage == TRIAL_STAGE_FINISHED;
        Test_Check(!behind || room->stage == TRIAL_STAGE_LOST || room->stage == TRIAL_STAGE_FINISHED, "a room behind is won or lost");
        Test_Check(behind || room->stage != TRIAL_STAGE_LOST, "and none ahead is lost");
        Test_Check(room->stage != TRIAL_STAGE_LOST || TrialsRun_Focus(run, room->number) != MOTECH_OK, "nobody goes back to a lost one");
    }
    Test_Check(lost > 0 && won > 0, "the page behind shows both");
}

/** A lost boss match, a won plain one and a lost run bring no victory song, and a loss takes one life off the map. */
static void no_song_without_a_win(void) {
    TrialsRun *run = climb("7", 2);
    while (!TrialsKind_HasBoss(TrialsFlow_Room()->kind)) {
        play(true);
        go_up(run);
    }
    const int lives = map_of_run()->tally.lives;
    play(false);
    Test_Check(s_playing == MUSIC_TRACK_MENU && map_of_run()->tally.lives == lives - 1, "a lost boss match costs a life and plays no victory");
    while (run->phase == TRIALS_PHASE_MAP) {
        play(false);
        Test_Check(s_playing == MUSIC_TRACK_MENU, "nor does the last life");
    }
    Test_Check(run->phase == TRIALS_PHASE_OVER && TrialsFlow_NextPage() == TRIALS_OWNER_SUBMENU, "the run is over");
    const int reached = run->floor;
    (void)climb("8", 2);
    Test_Check(map_of_run()->tally.best == reached && map_of_run()->tally.lives == 3, "the next one shows the best floor and three lives");
}

/** The stinger rule holds for its own song alone: a trigger's song ends in silence, as on the cartridge. */
static void other_songs_stay(void) {
    enum { STINGER = 3 };
    G_MusicPlay(STINGER);
    s_over = true;
    G_MusicStep();
    Test_Check(s_playing == STINGER, "no other song brings the menu music after it");
}

/**
 * Runs the tests.
 * @return 0 when every test passes.
 */
int main(void) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(s_engine)) == MOTECH_OK, "the options a run reads");
    Sys_EngineBind(s_engine);
    Com_RngReseed(1);
    g_localPlayerProfiles[0].player = -1; /* no card, so the save stays in memory */
    g_localPlayerProfiles[1].player = -1;
    counts_on();
    breaks_links();
    no_song_without_a_win();
    other_songs_stay();
    TrialsFlow_Shutdown();
    motech_engine_destroy(s_engine);
    puts("netherscape_victory: ok");
    return 0;
}

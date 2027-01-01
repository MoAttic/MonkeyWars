/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The rivals of a Trial before its match. The matchup seats them through the real stage code and the real random numbers, closes, and the
 * real stage start then seats the very same ones, for the Trials of the cartridge and for rooms of The Netherscape. Until then nothing of the
 * match is kept: a player who goes back finds the seats, the settings, the random numbers and the run as they were.
 *
 * Both starts run through the real pages and their real sweep too. A Trial lets go of the arena behind its matchup on the way, which starts the
 * actors of another level, and each of those draws from the numbers the rivals come from. A Quickmatch fights with the fighters it drew.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "AI/DEVICES/SPAWNAI/SPAWNAI.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "PORT/FIGHTER_ROSTER.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TRIAL_MATCHUP.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "client/cl_quick_match.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "test_text.h"
#include "trials/trials_graph.h"
#include "ui/menu_transition.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trial_matchup.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Stage_StartConfiguredMatch(void);
extern void Player_InitializeProfiles(void);
extern s32 Graphu64_NextRandom(void);
extern void Frontend_StartQuickmatchPlayers(int humans, int bots);

enum { STAGES = 36, PLAY_MODES = 4, COLUMNS = 20, HEADER = 22 };
/** The match types of the cartridge, and the kind of a preset that draws its fighter. */
enum { TEAM_BLOOD_LUST = 3, BLOOD_LUST = 2, DRAWN = 20, DRAWN_TIER = 3, BOSS_BASTILLE = 12 };
enum { STAGE = 7, SEEDS = 40, GOAL = 5 };

static _Alignas(8) u8 s_tables[STAGES][HEADER + (size_t)PLAY_MODES * COLUMNS * sizeof(Preset)];
static MoTechEngine *s_engine;

/* ---- the seams ---------------------------------------------------------------------------------------------------------- */

void *Scene_GetBlLevelData(void *world, s32 key) {
    (void)world;
    return key >= 0 && key < STAGES ? s_tables[key] : NULL;
}
struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    (void)world, (void)kind, (void)character;
    return NULL;
}
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Test_Text(name, (size_t)capacity, "level %d", (int)level);
}
int UI_ScreenOpen(int owner) { return (void)owner, MOTECH_OK; }
int UI_ScreenCut(int owner, UI_CutHow how) { return (void)owner, (void)how, MOTECH_OK; }
/** The router gives the seats of a matchup back once its page has closed. */
int UI_ScreenClose(int owner) {
    if (owner == TRIALS_OWNER_MATCHUP) {
        Matchup_Leave();
    }
    return MOTECH_OK;
}
/** Lets go of the arena behind a page: the level behind the menus loads and starts its placed actors, each with a delay of its own. */
static int s_released_actors;
void Menu_CloseArenaView(void) {
    g_world.mode = 2; /* a level that starts its actors */
    for (int i = 0; i < s_released_actors; i++) {
        SpawnDispatchDefinition spawner = {.spawn.kind = 2}; /* one that draws its item, so it names none of the level */
        LevelActor actor = {.definition = (void *)&spawner};
        struct Dest action = {0};
        SpawnAI_InitializeActionDelay(&actor, &action);
    }
}
/** The setup a Quickmatch was seated from, and how many matches started. */
static CL_QuickMatchSetup s_drawn;
static int s_starts;
void CL_QuickMatch_LogPlayer(int character, int variant, const CL_QuickMatchSetup *setup) {
    (void)character, (void)variant;
    s_drawn = *setup;
}
void G_FrontendRequestClose(void) {}
void Frontend_RequestScreenMode(s32 value) { (void)value; }
int G_MusicArena(uint32_t track) { return (void)track, MOTECH_OK; }
uint32_t G_PackArenaTrack(int32_t level, uint32_t draw) { return (void)level, (void)draw, 0; }
void PackArms_Reset(void) {}
/** What the engine does in a tick, where the menus and the match start both run. The engine of this test never boots. */
int motech_engine_reset_rng(MoTechEngine *engine) {
    Com_RngReseed(motech_engine_rng_seed(engine));
    return MOTECH_OK;
}
s32 Random_GetStageTransitionResource(void) { return 0; }
void Match_StartMatchTransition(GameSession *session, s32 key) { (void)session, (void)key; }
void Control_SetControllerMode(s32 mode) { s_starts += mode == 1; }

/* ---- the helpers --------------------------------------------------------------------------------------------------------- */

/** Writes one preset for every stage, character and play mode. */
static void write_presets(const u8 opponents[][4], int count) {
    for (int stage = 0; stage < STAGES; stage++) {
        for (int at = 0; at < PLAY_MODES * COLUMNS; at++) {
            Preset preset = {.score = GOAL, .limit = GOAL, .time = 5};
            preset.header[0] = (u8)(stage + 1 < STAGES ? stage + 2 : 0);
            for (int i = 0; i < count; i++) {
                memcpy(preset.opponents[i], opponents[i], 4);
            }
            memcpy(s_tables[stage] + HEADER + (size_t)at * sizeof preset, &preset, sizeof preset);
        }
    }
}

/** Seats one or two players of a trial of the cartridge and chooses its stage. */
static void choose(int mode, int kind, int players, bool bot) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Player_InitializeProfiles();
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.local = 1;
    for (int i = 0; i < players; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].slot = (u8)i;
        g_gameSettings.playerSettings[i].character = (s8)(1 + i);
    }
    if (bot) {
        g_gameSettings.playerSettings[1].locked = 1;
        g_gameSettings.playerSettings[1].partner = PARTNER_CHOSEN;
    }
    Random_SetSelectedStage(kind, STAGE);
}

/** Pins a seed, 0 for none. */
static void pin(const char *seed) {
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), "g_rngSeed", seed) == MOTECH_OK, "the seed is set");
}

/** Who sits where. The name of a person comes with the match, so the names are those of the bots. */
typedef struct Seated {
    int count;
    struct {
        int seat, character, look, tier, rank, mode, partner;
        char name[13];
    } bot[COM_SEAT_MAX];
} Seated;

static Seated read_bots(void) {
    Seated seated;
    memset(&seated, 0, sizeof seated);
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->enabled == 1 && record->locked == 1) {
            const int at = seated.count++;
            seated.bot[at].seat = i;
            seated.bot[at].character = record->character;
            seated.bot[at].look = record->look;
            seated.bot[at].tier = record->team;
            seated.bot[at].rank = record->rank;
            seated.bot[at].mode = record->controlMode;
            seated.bot[at].partner = record->partner;
            memcpy(seated.bot[at].name, record->name, 9);
            seated.bot[at].name[9] = '\0';
        }
    }
    return seated;
}

static bool same_bots(const Seated *a, const Seated *b) { return memcmp(a, b, sizeof *a) == 0; }

/** Finds the seat of a rival of two players, who have the first two seats, by the order it joined in. */
static int rival_seat(int place) {
    int order = 0;
    for (;; order++) {
        const int seat = Runner_JoinSlot(order);
        if (seat >= 2 && place-- == 0) {
            return seat;
        }
    }
}

/** Draws numbers as the world behind a menu does, and lets its ticks pass. */
static void idle(int draws) {
    for (int i = 0; i < draws; i++) {
        (void)Graphu64_NextRandom();
        Com_RngSharedAdvance();
    }
}

/* ---- the Trials of the cartridge ---------------------------------------------------------------------------------------- */

/** The rivals a trial draws are there before its match and are the ones it is fought with, however long the matchup stands, with and without a
 * pinned seed. */
static void check_drawn_rivals(void) {
    static const u8 drawn[][4] = {{DRAWN, DRAWN_TIER, 1, 0}, {DRAWN, DRAWN_TIER, 1, 0}};
    int others = 0, last = -1;
    write_presets(drawn, 2);
    for (int round = 0; round < SEEDS; round++) {
        static Shared_Game before;
        TrialMatchup shown;
        char seed[16];
        const bool pinned = round % 2 != 0, bot = round % 4 >= 2;
        Com_RngReseed((uint64_t)round + 1);
        Test_Text(seed, sizeof seed, "%d", pinned ? 1000 + round : 0);
        pin(seed);
        choose(2, BLOOD_LUST, 2, bot);
        before = g_gameSettings;
        Test_Check(G_TrialMatchup(&shown) == MOTECH_ERR_NOT_FOUND, "no matchup stands yet");

        Matchup_Seat();
        const Seated met = read_bots();
        Test_Check(G_TrialMatchup(&shown) == MOTECH_OK && shown.side[MATCHUP_OWN].count == 2 && shown.side[MATCHUP_RIVALS].count == 2, "two players meet two rivals");
        for (int i = 0; i < 2; i++) {
            const MatchupFighter *rival = &shown.side[MATCHUP_RIVALS].fighter[i], *own = &shown.side[MATCHUP_OWN].fighter[i];
            Test_Check(rival->name[0] != '\0' && rival->bust && rival->number == 0 && rival->portrait > 0, "a rival has a name, a body and no number");
            Test_Check(own->name[0] != '\0' && own->bust && own->number == i + 1, "a player has a name, a body and a number");
            Test_Check(Matchup_Fighter(2 * i) == &g_gameSettings.playerSettings[i] && Matchup_Fighter(1 + 2 * i) == &g_gameSettings.playerSettings[rival_seat(i)],
                       "and each stands in a corner of its side");
        }
        idle(round * 3);
        Matchup_Leave();
        Test_Check(memcmp(&before, &g_gameSettings, sizeof before) == 0, "the seats are as they were");
        Test_Check(Matchup_Fighter(0) == nullptr && G_TrialMatchup(&shown) == MOTECH_ERR_NOT_FOUND, "and no matchup stands any more");

        Stage_StartConfiguredMatch();
        const Seated fought = read_bots();
        Test_Check(met.count == (bot ? 3 : 2) && same_bots(&met, &fought), "the match is fought with the very rivals of the matchup");
        others += last >= 0 && met.bot[met.count - 1].character != last;
        last = met.bot[met.count - 1].character;
    }
    Test_Check(others > SEEDS / 4, "who differ from match to match");
    pin("0");
}

/** A way back leaves the random numbers where they were, and a second matchup in a row makes room for itself. */
static void check_way_back(void) {
    Com_RngReseed(77);
    choose(2, BLOOD_LUST, 2, false);
    static Shared_Game before;
    before = g_gameSettings;
    Matchup_Seat();
    idle(9);
    Matchup_Leave();
    const s32 after = Graphu64_NextRandom();
    Com_RngReseed(77);
    Test_Check(after == Graphu64_NextRandom(), "a matchup that is left took no random number");
    Matchup_Seat();
    Matchup_Seat();
    Matchup_Leave();
    Test_Check(memcmp(&before, &g_gameSettings, sizeof before) == 0, "two in a row give back the seats of the map");
    Matchup_Leave();
    Test_Check(memcmp(&before, &g_gameSettings, sizeof before) == 0, "and leaving twice changes nothing");
}

/** A team mate of a trial for one stands on the side of the player, and a boss comes before his helpers, whatever seats they have. */
static void check_sides(void) {
    static const u8 team[][4] = {{3, 1, 0, 0}, {5, 1, 1, 0}, {6, 1, 1, 0}}, boss[][4] = {{5, 1, 1, 0}, {BOSS_BASTILLE, 1, 1, 0}, {6, 1, 1, 0}};
    TrialMatchup shown;
    write_presets(team, 3);
    choose(1, TEAM_BLOOD_LUST, 1, false);
    Matchup_Seat();
    Test_Check(G_TrialMatchup(&shown) == MOTECH_OK && shown.side[MATCHUP_OWN].count == 2 && shown.side[MATCHUP_RIVALS].count == 2, "the mate stands beside the player");
    Test_Check(shown.side[MATCHUP_OWN].fighter[0].number == 1 && shown.side[MATCHUP_OWN].fighter[1].number == 0, "and has no number");
    Test_Check(Matchup_Fighter(2)->character == 2 && Matchup_Fighter(1)->character == 4 && Matchup_Fighter(3)->character == 5, "each in its corner");
    Matchup_Leave();

    /* The same seats in a match without teams are rivals, whatever side their preset names. */
    choose(1, BLOOD_LUST, 1, false);
    Matchup_Seat();
    Test_Check(G_TrialMatchup(&shown) == MOTECH_OK && shown.side[MATCHUP_OWN].count == 1 && shown.side[MATCHUP_RIVALS].count == 3, "without teams nobody is a mate");
    Test_Check(Matchup_Fighter(3) == nullptr && Matchup_Fighter(2) == nullptr && Matchup_Fighter(1) != nullptr, "two helpers share a window as faces");
    Matchup_Leave();

    write_presets(boss, 3);
    choose(1, BLOOD_LUST, 1, false);
    Matchup_Seat();
    Test_Check(G_TrialMatchup(&shown) == MOTECH_OK && shown.side[MATCHUP_RIVALS].count == 3 && Matchup_Fighter(1)->character == BOSS_BASTILLE - 1 &&
                   Matchup_Fighter(1)->controlMode != 0,
               "the boss has the window above");
    Matchup_Leave();
}

/** Runs the sweep of a start until its match has started, while the world behind it draws. */
static void sweep_to_match(MenuSweep sweep) {
    s_starts = 0;
    for (int step = 0; step <= SWEEP_STEPS(sweep) && s_starts == 0; step++) {
        idle(1);
        G_PauseStartTick(MENU_STEP);
    }
    Test_Check(s_starts == 1, "the match starts at the end of its sweep");
    g_gameSession.mode = 1; /* the session leaves the menu, and comes back to it */
    G_PauseStartTick(MENU_STEP);
    g_gameSession.mode = 0;
}

/** One person and a bot, or two people, enter a drawn Trial through the page that shows their rivals, and fight the very ones shown, by name
 * and body, whatever the arena behind the page draws as it goes. */
static void check_entered_rivals(void) {
    static const u8 drawn[][4] = {{DRAWN, DRAWN_TIER, 1, 0}, {DRAWN, DRAWN_TIER, 1, 0}};
    static const MwuiAction enter = {.kind = MWUI_ACT_ACTIVATE, .id = MATCHUP_ID_ENTER};
    write_presets(drawn, 2);
    for (int round = 0; round < SEEDS; round++) {
        TrialMatchup shown;
        char seed[16];
        const bool bot = round % 2 == 0;
        Com_RngReseed((uint64_t)round + 1);
        Test_Text(seed, sizeof seed, "%d", round % 4 >= 2 ? 1000 + round : 0);
        pin(seed);
        choose(2, BLOOD_LUST, 2, bot);
        Test_Check(G_PauseOpenMatchup() == MOTECH_OK && G_TrialMatchup(&shown) == MOTECH_OK, "the matchup opens");
        const Seated met = read_bots();
        s_released_actors = round % 5;
        Test_Check(G_PauseMatchupAction(&enter) == MOTECH_OK, "the match is entered");
        sweep_to_match(MENU_SWEEP_TRIALS);
        const Seated fought = read_bots();
        Test_Check(met.count == (bot ? 3 : 2) && same_bots(&met, &fought), "the rivals of the page are those of the match, whatever the arena behind it drew");
    }
    s_released_actors = 0;
    pin("0");
}

/* ---- Quickmatch ---------------------------------------------------------------------------------------------------------- */

/** A Quickmatch fights with the fighters it drew, people first and then bots in the order they join, each bot by the name of its body in its
 * costume, with nothing left of the boss Trial before it. */
static void check_quickmatch_fighters(void) {
    static const u8 boss[][4] = {{BOSS_BASTILLE, 1, 1, 0}, {5, 1, 1, 0}, {6, 1, 1, 0}};
    write_presets(boss, 3);
    for (int round = 0; round < SEEDS; round++) {
        const int humans = round % 3, bots = 2 + round % 5;
        Com_RngReseed((uint64_t)round + 1);
        choose(2, BLOOD_LUST, 2, true);
        Stage_StartConfiguredMatch();
        Frontend_StartQuickmatchPlayers(humans, bots);
        const Seated seated = read_bots();
        sweep_to_match(MENU_SWEEP_MATCH);
        const Seated fought = read_bots();
        Test_Check(Menu_IsQuickmatchMatch() == 1 && g_gameSettings.controllerMode == 0, "a Quickmatch runs");
        Test_Check(fought.count == bots && same_bots(&seated, &fought), "its bots are the ones it seated");
        for (int i = 0; i < humans; i++) {
            const Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[i];
            Test_Check(human->enabled == 1 && human->locked == 0 && Fighter_Number(human) == s_drawn.characters[i], "a person has the fighter drawn for the seat");
        }
        for (int order = 0, bot = 0; bot < bots; order++) {
            const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[Runner_JoinSlot(order)];
            if (record->enabled != 1 || record->locked != 1) {
                continue;
            }
            const char *name = (const char *)joinTeamName(record->variant * 17 + Fighter_RosterRow(record->character));
            Test_Check(Fighter_Number(record) == s_drawn.characters[humans + bot++], "a bot has the fighter drawn for it");
            Test_Check(strcmp(Fighter_Label(record), name) == 0 && record->controlMode == 0, "and the name of that fighter in its costume");
        }
    }
}

/* ---- The Netherscape ------------------------------------------------------------------------------------------------------ */

/** The room under the cursor of a run is shown and not entered: its phase, its match count and its bag stay, and the start then enters it once and
 * seats the same fighters, the ally of the run among them. */
static void check_rooms(void) {
    for (int round = 0; round < SEEDS; round++) {
        static Shared_Game before;
        static TrialsRun stood;
        TrialMatchup shown;
        char seed[16];
        const int players = 1 + round % 2;
        Test_Text(seed, sizeof seed, "%d", 100 + round);
        pin(seed);
        choose(PLAY_MODE_TRIALS_GRAPH, BLOOD_LUST, players, false);
        UI_SelectStateGet()->trial.campaign = (TrialsCampaign){.graph = TRIALS_ENDLESS_KEY};
        Test_Check(TrialsFlow_Begin() == MOTECH_OK, "a run starts");
        TrialsRun *run = TrialsFlow_Run();
        if (round % 4 >= 2) { /* an ally is brought along */
            run->bag[TRIALS_ITEM_ALLY] = 1;
            Test_Check(TrialsRun_Use(run, TRIALS_ITEM_ALLY) == MOTECH_OK, "an ally comes along");
        }
        const TrialsRoom *room = TrialsPage_Room(&run->page, run->at);
        Random_SetSelectedStage((s32)room->mode, room->level);
        before = g_gameSettings;
        stood = *run;

        Matchup_Seat();
        const Seated met = read_bots();
        Test_Check(memcmp(&stood, run, sizeof stood) == 0 && run->phase == TRIALS_PHASE_MAP, "the run stays on its map");
        Test_Check(G_TrialMatchup(&shown) == MOTECH_OK && shown.side[MATCHUP_OWN].count == players + (round % 4 >= 2) && shown.side[MATCHUP_RIVALS].count >= 1,
                   "the ally stands with the players");
        Matchup_Leave();
        Test_Check(memcmp(&before, &g_gameSettings, sizeof before) == 0 && memcmp(&stood, run, sizeof stood) == 0, "and back leaves no trace");

        Stage_StartConfiguredMatch();
        const Seated fought = read_bots();
        Test_Check(met.count > 0 && same_bots(&met, &fought), "the room is fought with the fighters of its matchup");
        Test_Check(run->phase == TRIALS_PHASE_MATCH && run->match == stood.match + 1, "and was entered once");
    }
    TrialsFlow_Shutdown();
}

static int nine_arenas(int kind) { return (void)kind, 9; }

/** The fighter the next Quickmatch gives the first person. The seed of the run alone decides it. */
static int next_quickmatch_fighter(void) {
    CL_QuickMatchSetup setup;
    Test_Check(CL_QuickMatch_Roll(&setup, nine_arenas) == 1, "a Quickmatch is drawn");
    return setup.characters[0];
}

/** A room repeats its match from the seed of its run, and a Quickmatch after it still draws its own fighters: those it would have drawn without
 * the room, whether its matchup was only looked at or its match was played. */
static void check_quickmatch_after_room(void) {
    int others = 0, last = -1;
    choose(PLAY_MODE_TRIALS_GRAPH, BLOOD_LUST, 1, false);
    pin("77");
    UI_SelectStateGet()->trial.campaign = (TrialsCampaign){.graph = TRIALS_ENDLESS_KEY};
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "a run starts");
    pin("0");
    const TrialsRun stood = *TrialsFlow_Run();
    const TrialsRoom *room = TrialsPage_Room(&TrialsFlow_Run()->page, TrialsFlow_Run()->at);
    Random_SetSelectedStage((s32)room->mode, room->level);
    for (int round = 0; round < SEEDS; round++) {
        Com_RngReseed((uint64_t)round + 1);
        const int alone = next_quickmatch_fighter();
        Com_RngReseed((uint64_t)round + 1);
        Matchup_Seat();
        Matchup_Leave();
        if (round % 2 != 0) {
            Stage_StartConfiguredMatch();
            *TrialsFlow_Run() = stood; /* the same room again, as a kept run opens it each time */
        }
        const int after = next_quickmatch_fighter();
        Test_Check(after == alone, "a room changes no Quickmatch after it");
        others += last >= 0 && after != last;
        last = after;
    }
    Test_Check(others > SEEDS / 2, "whose fighters differ from run to run");
    /* A way back from a room gives the world its own numbers again. */
    Com_RngReseed(5);
    Matchup_Seat();
    Matchup_Leave();
    const s32 after = Graphu64_NextRandom();
    Com_RngReseed(5);
    Test_Check(after == Graphu64_NextRandom(), "a room that is only looked at leaves the random numbers where they were");
    TrialsFlow_Shutdown();
}

/** The checks by the name of their test. */
static const struct {
    const char *name;
    void (*run)(void);
} k_checks[] = {{"drawn", check_drawn_rivals},  {"back", check_way_back},
                {"sides", check_sides},         {"rooms", check_rooms},
                {"entered", check_entered_rivals}, {"quickmatch", check_quickmatch_fighters},
                {"quickmatch_after_room", check_quickmatch_after_room}};

/**
 * Runs one check.
 * @param argc 2
 * @param argv The program and the name of the check.
 * @return 0 when it passed
 */
int main(int argc, char **argv) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(s_engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(s_engine);
    Com_RngReseed(1);
    bool known = false;
    for (size_t i = 0; argc == 2 && i < sizeof k_checks / sizeof k_checks[0]; i++) {
        if (strcmp(argv[1], k_checks[i].name) == 0) {
            known = true;
            k_checks[i].run();
        }
    }
    Test_Check(known, "the argument names a check");
    Sys_EngineBind(nullptr);
    motech_engine_destroy(s_engine);
    puts("trial_matchup: ok");
    return 0;
}

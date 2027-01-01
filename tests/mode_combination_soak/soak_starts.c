/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soak_starts.h"

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/BOSS_STATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "PORT/ARENA_ROTATION.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "client/cl_runner_match.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_rng.h"
#include "ui/screens/select_state.h"

#include <string.h>

extern struct ResultsOptionEntry g_trialCatalogueStages[];
extern void Frontend_StartQuickmatchPlayers(int humans, int bots);
extern int Frontend_StartAttractDemo(void);
extern void Frontend_PrepareCustomGame(void);
extern void G_MenuTitleEnter(void);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern void Join_SeatJoinRequests(void);
extern void Player_InitializeProfileSlot(s32 slot);
extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Stage_StartConfiguredMatch(void);

enum { MAIN_MENU = 3, TITLE_MODE = 8, NO_WEAPON = -1, ROSTER = 11, TEAM_NONE = 0xFF, DEMO_SIDES = 2 };

/* The black sweep before a match is a picture, so the linker sends these starts straight to the match (CMakeLists.txt). */
#define WRAPS(symbol) __asm__("__wrap_" #symbol)
int start_at_once(void) WRAPS(G_PauseStartQuickmatch);
int start_at_once(void) {
    Stage_StartConfiguredMatch();
    return MOTECH_OK;
}
int start_trial_at_once(void) WRAPS(G_PauseStartTrial);
int start_trial_at_once(void) { return start_at_once(); }
int play_no_music(uint32_t track) WRAPS(G_MusicArena);
int play_no_music(uint32_t track) { return (void)track, MOTECH_OK; }
void hold_no_black(void) WRAPS(G_PauseHoldBlack);
void hold_no_black(void) {}
void open_no_sequence(void) WRAPS(G_SequenceBegin);
void open_no_sequence(void) {}

/* Where the camera of a Trial starts is a record of the cartridge. */
s32 start_anywhere(void) WRAPS(Random_GetStageTransitionResource);
s32 start_anywhere(void) { return 0; }

/* The Trials are a table of the cartridge. This one has every count of opponents, every skill, each boss on its level and, in
 * every third Trial, a clock. No two player Trial stands on the levels of the bosses. */
Preset *deal_trial(s32 level, s32 row, s32 character) WRAPS(Achieve_CopyPreset);
Preset *deal_trial(s32 level, s32 row, s32 character) {
    enum { MOST = sizeof((Preset *)nullptr)->opponents / sizeof((Preset *)nullptr)->opponents[0], ANY_FIGHTER = 20, TIERS = 4 };
    static Preset trial;
    const int boss = Boss_KindOfLevel(level);
    const bool boss_for_two = boss != 0 && row == 1;
    if (level < 0 || boss_for_two) {
        return nullptr;
    }
    trial = (Preset){.header = {(u8)(level + 2)}, /* it opens the next one, whose number it holds plus one */
                     .time = level % 3 == 0 ? 1 : 0,
                     .score = (u8)(1 + level % 5),
                     .limit = (u8)(1 + level % 4),
                     .other = (u8)(1 + level % 2),
                     .lives = (u8)(1 + level % 3)};
    const int count = 1 + (level + character) % MOST;
    for (int i = 0; i < count; i++) {
        const int fighter = i % 2 == 0 ? ANY_FIGHTER : 1 + (level + i) % ROSTER;
        const u8 opponent[] = {(u8)(boss != 0 && i == 0 ? boss : fighter), (u8)((level + i) % TIERS), 1, 0};
        memcpy(trial.opponents[i], opponent, sizeof opponent);
    }
    return &trial;
}

static Shared_PlayerSettingsRecord *seat_at(int seat) { return &g_gameSettings.playerSettings[seat]; }

/** The draws of every start follow the plan, so a plan plays the same wherever it stands in the run. */
static void pin(const SoakPlan *plan) { Com_RngReseed(plan->seed + 1); }

void Soak_MainMenu(void) { G_MenuTitleEnter(); }

void Soak_CheckWeapons(const SoakPlan *plan, int weapon) {
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *record = seat_at(i);
        if (record->enabled != 1) {
            continue;
        }
        /* A Quickmatch of the console gives its people a weapon, and a demo gives one to every bot. */
        const bool asked = record->locked == 0 || plan->people == 0;
        Soak_Require(plan, Runner_PinnedWeapon(record) == (asked ? weapon : NO_WEAPON),
                     "a seat is held to the weapon that this match asked for, and to none of a match before");
    }
}

/* ---- Create Match */

/** Seats people in the first seats, each with the weapons of its fighter. */
static void seat_people(int people) {
    for (int i = 0; i < people; i++) {
        Shared_PlayerSettingsRecord *record = seat_at(i);
        record->enabled = 1;
        record->locked = 0;
        record->watched = 0;
        record->partner = PARTNER_NONE;
        record->slot = (u8)i;
        if (g_localPlayerProfiles[i].player < 0) {
            Player_InitializeProfileSlot(i);
        }
        Fighter_Seat(record, i % ROSTER);
        record->variant = 0;
        TrialsMatch_ArmOwn(record);
    }
}

static uint32_t team_of(const SoakCreate *choice, int fighter) {
    switch (choice->split) {
    case SOAK_SPLIT_ONE_SIDE:
        return (uint32_t)(choice->teams - 1);
    case SOAK_SPLIT_UNEVEN:
        return fighter == 0 ? 0 : 1;
    default:
        return (uint32_t)(fighter % choice->teams);
    }
}

/** Hands out the teams as character select does, and notes which seat each fighter has. */
static void deal_teams(SoakPlan *plan, const SoakCreate *choice) {
    uint32_t teams[COM_SEAT_MAX] = {0};
    int fighter = 0;
    G_TeamsClear();
    const bool chosen = plan->kind >= MODES_KIND_FIRST && plan->friendly; /* a registered mode plays with teams and without */
    plan->teamed = Soak_HasTeams(plan->kind) || chosen;
    if (!plan->teamed) {
        return;
    }
    for (; fighter < plan->people; fighter++) {
        teams[fighter] = team_of(choice, fighter);
        plan->teams[fighter] = (uint8_t)teams[fighter];
    }
    for (int order = 0; order < RUNNER_SLOTS && fighter < plan->people + plan->bots; order++) {
        const int seat = Runner_JoinSlot(order);
        if (seat >= plan->people) {
            teams[fighter] = team_of(choice, fighter);
            plan->teams[seat] = (uint8_t)teams[fighter++];
        }
    }
    G_TeamsTake(teams, (uint32_t)plan->people, (uint32_t)fighter);
}

void Soak_SeatCreate(SoakPlan *plan, const SoakCreate *choice) {
    pin(plan);
    Frontend_PrepareCustomGame();
    seat_people(plan->people);
    Join_ResetJoinRequestEntries();
    if (plan->bots > 0) {
        Join_RandomizeJoinRequestEntries(plan->bots, choice->skill);
        Join_SeatJoinRequests();
    }
    deal_teams(plan, choice);
    const bool frags = Modes_GoalOf(plan->kind) == MODES_GOAL_FRAGS;
    g_gameSettings.players = (s16)(frags ? plan->goal : 0);
    g_gameSettings.trialScore = (s16)(Modes_GoalOf(plan->kind) == MODES_GOAL_TAGS ? plan->goal : 0);
    g_gameSettings.trialOther = (s16)(Modes_GoalOf(plan->kind) == MODES_GOAL_FLAGS ? plan->goal : 0);
    g_gameSettings.laps = (s16)choice->minutes;
    g_gameSettings.multiplayerRuleBytes[0] = plan->friendly;
}

void Soak_StartCreate(SoakPlan *plan, int place) {
    plan->level = (int)Arenas_Level(plan->kind, place);
    Soak_Require(plan, plan->level >= 0, "every match type has an arena at each of its places");
    Rotation_End();
    Random_SetSelectedStage(plan->kind, plan->level);
    Stage_StartConfiguredMatch();
}

bool Soak_StartNext(SoakPlan *plan) {
    pin(plan);
    if (!Rotation_Next()) {
        return false;
    }
    plan->level = g_selectedLevelId;
    Stage_StartConfiguredMatch();
    return true;
}

/* ---- Quickmatch, the console and the demo */

void Soak_StartQuickmatch(SoakPlan *plan) {
    pin(plan);
    plan->start = "quickmatch";
    plan->kind = plan->level = plan->goal = -1;
    Frontend_StartQuickmatchPlayers(plan->people, plan->bots);
    const int kind = g_currentResultMode.kind;
    Soak_Require(plan, kind == MODES_KIND_BLOOD_LUST || kind == MODES_KIND_FRAG_TAG, "a Quickmatch draws one of its match types");
}

void Soak_StartConsole(SoakPlan *plan, const SoakCreate *choice, int weapon) {
    char why[256] = "";
    Com_MatchSpec spec;
    pin(plan);
    plan->start = "console";
    Com_MatchSpecDefault(&spec);
    spec.map = plan->level;
    spec.mode = plan->kind;
    spec.players = plan->people;
    spec.bots = plan->bots;
    spec.difficulty = choice->skill;
    spec.minutes = choice->minutes;
    spec.frag_limit = plan->kind == MODES_KIND_BLOOD_LUST ? plan->goal : 0;
    spec.tag_limit = plan->kind == MODES_KIND_FRAG_TAG ? plan->goal : 0;
    for (int i = 0; i < COM_MATCH_SEATS; i++) {
        spec.weapons[i] = weapon;
    }
    if (plan->people == 0) {
        plan->goal = 0; /* the demo of the console has no limit */
    }
    const bool taken = Runner_RequestMatch(&spec, why, sizeof why);
    Soak_Require(plan, taken, why);
    Soak_Require(plan, Frontend_RunRunnerRequest(MAIN_MENU) == 1, "the main menu starts the match of the console");
    Soak_CheckWeapons(plan, weapon);
}

void Soak_StartDemo(SoakPlan *plan) {
    pin(plan);
    plan->start = "demo";
    plan->kind = plan->level = plan->bots = -1;
    plan->people = plan->goal = 0;
    plan->end = SOAK_END_QUIT;
    g_gameSession.mode = TITLE_MODE;
    g_gameSession.phase = 0;
    Soak_Require(plan, Frontend_StartAttractDemo() == 1, "the title starts its demo");
    plan->teamed = Soak_HasTeams(g_currentResultMode.kind);
    for (int i = 0; plan->teamed && i < RUNNER_SEATS; i++) {
        plan->teams[Runner_AttractSlot(i)] = (uint8_t)(i % DEMO_SIDES);
    }
}

/* ---- the Trials */

/** Seats two players, the second of them a bot when asked, as character select leaves them. */
static void seat_pair(int players, bool partner) {
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        seat_at(i)->enabled = seat_at(i)->locked = seat_at(i)->watched = 0;
    }
    seat_people(players);
    if (partner) {
        seat_at(1)->locked = 1;
        seat_at(1)->partner = PARTNER_CHOSEN;
    }
}

bool Soak_StartTrial(SoakPlan *plan, int trial, bool partner) {
    const struct ResultsOptionEntry *stage = &g_trialCatalogueStages[trial];
    static const int rows[] = {0, 0, 1, 3, 2};
    pin(plan);
    plan->start = "trial";
    plan->kind = stage->first;
    plan->level = stage->second;
    plan->goal = plan->bots = -1;
    if (plan->play_mode == 1) {
        plan->people = 1;
        return Frontend_StartTrial(trial, -1, 0) == 1;
    }
    if (Achieve_CopyPreset(stage->second, rows[plan->play_mode], 0) == nullptr) {
        return false;
    }
    plan->people = plan->play_mode == 2 && !partner ? 2 : 1;
    seat_pair(plan->play_mode == 2 ? 2 : 1, partner);
    g_gameSettings.controllerMode = (u8)plan->play_mode;
    g_trialCatalogue = (TrialCatalogue){.player = 0, .selection = trial};
    Random_SetSelectedStage(stage->first, stage->second);
    Stage_StartConfiguredMatch();
    return true;
}

void Soak_BeginClimb(SoakPlan *plan, int people) {
    pin(plan);
    plan->start = "climb";
    plan->play_mode = PARTNER_MODE_RUN;
    plan->people = people;
    plan->kind = plan->level = plan->bots = plan->goal = -1;
    seat_pair(people, false);
    g_gameSettings.controllerMode = PARTNER_MODE_RUN;
    TrialsCampaign *campaign = &UI_SelectStateGet()->trial.campaign;
    *campaign = (TrialsCampaign){.seats = people};
    Com_Text(campaign->graph, sizeof campaign->graph, "%s", TRIALS_ENDLESS_KEY);
    Soak_Require(plan, TrialsFlow_Begin() == MOTECH_OK, "a climb begins");
}

bool Soak_StartRoom(SoakPlan *plan, bool ally) {
    TrialsRun *climb = TrialsFlow_Run();
    if (climb == nullptr || climb->phase != TRIALS_PHASE_MAP) {
        return false;
    }
    if (ally) {
        climb->bag[TRIALS_ITEM_ALLY] = 1;
        /* One that the room before left in the bag still waits. */
        Soak_Require(plan, !TrialsRun_CanUse(climb, TRIALS_ITEM_ALLY) || TrialsRun_Use(climb, TRIALS_ITEM_ALLY) == MOTECH_OK,
                     "an ally comes along");
    }
    const int allies = TrialsRun_Brings(climb, TRIALS_ITEM_ALLY);
    const TrialsRoom *room = TrialsPage_Room(&climb->page, climb->at);
    plan->kind = (int)room->mode;
    plan->level = room->level;
    plan->goal = room->goal;
    Soak_Require(plan, TrialsFlow_StartRoom() == MOTECH_OK, "a room starts its match");
    Soak_Require(plan, climb->phase == TRIALS_PHASE_MATCH, "and the climb knows it");
    int beside = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        beside += seat_at(i)->enabled == 1 && seat_at(i)->partner == PARTNER_ALLY;
    }
    Soak_Require(plan, beside == allies, "the ally of a room fights in that room alone");
    return true;
}

void Soak_FinishRoom(const SoakPlan *plan, bool won) {
    TrialsRun *climb = TrialsFlow_Run();
    const TrialsResult result = {.won = won, .seconds_left = 1};
    Soak_Require(plan, TrialsRun_Finish(climb, &result) == MOTECH_OK, "the climb takes the result");
    if (climb->phase != TRIALS_PHASE_MAP) {
        return;
    }
    const uint64_t open = TrialsRun_Choices(climb);
    Soak_Require(plan, open != 0, "a climb that goes on has an open room");
    int cell = 0;
    while ((open >> cell & 1u) == 0) {
        cell++;
    }
    const TrialsRoomId room = (TrialsRoomId)(climb->page.number * TRIALS_PAGE_STRIDE + cell);
    Soak_Require(plan, TrialsRun_Focus(climb, room) == MOTECH_OK, "the cursor goes to it");
}

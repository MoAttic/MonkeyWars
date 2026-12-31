/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shared count of The Netherscape. The rooms of the first pages of a climb start through the real stage start, with a second
 * person, with the bot chosen for Player 2 and for one person alone. The real damage unit scores the kills and the real win checks
 * end the room. Whatever its mode, the players add up to one count, each is shown that count, the results show it, and the place of
 * the arrow over each of them is kept up to date. The opponents of a room without teams go on alone.
 */
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "trial_stage.h"
#include "trials/trials_graph.h"
#include "ui/screens/results_screens.h"

extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Stage_StartConfiguredMatch(void);
extern void Player_InitializeProfiles(void);
extern void Playerai_UpdateRoundLimits(CPlayerPool *pool);
extern void Player_UpdateWorldPlayers(CPlayerPool *pool);

enum { PAGES = 4, SEED = 7 };
/** Who plays beside the first person. */
typedef enum Beside { BESIDE_NOBODY, BESIDE_PERSON, BESIDE_BOT, BESIDE_KINDS } Beside;

static TrialsRoom s_room;
/** How often each player had the place of its arrow built. */
static int s_arrow_builds[COM_SEAT_MAX];

/* The run hands out its room alone: what its players bring and the looks of pack fighters are no part of the count. */
Preset *TrialsMatch_Start(void) {
    static Preset preset;
    return TrialsMatch_FillPreset(&s_room, &preset) == MOTECH_OK ? &preset : nullptr;
}
void TrialsMatch_SeatOthers(void) {
}
void TrialsMatch_SeatLooks(void) {
}
const TrialOutcome *Achieve_TrialOutcome(void) {
    static const TrialOutcome outcome = {.player = FIRST, .reward = -1, .badge = -1, .unlocked = -1};
    return &outcome;
}

/* The world update moves nobody here. */
void ContPad_BuildControllerState(void *input, SharedPlayer *player) {
    (void)input;
    (void)player;
}
int Port_LocalControllerPort(const struct ControllerProfile *controller) {
    (void)controller;
    return -1;
}
void Player_CommandPass(SharedPlayer *player) {
    (void)player;
}
void Player_UpdateBodyMovementAndActions(SharedPlayer *player) {
    (void)player;
}
void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body) {
    (void)player;
    (void)body;
}
int Control_IsStartPressed(struct ControllerProfile *controller) {
    (void)controller;
    return 0;
}
void Player_UpdateFragTagSelection(void *pool) {
    (void)pool;
}
bool G_DeathStageStep(void) {
    return false;
}
void Playerai_BuildEyeMarkerTransform(SharedPlayer *player) {
    s_arrow_builds[player - s_players]++;
}

/** Starts the room for one or two players. */
static void start(Beside beside) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Player_InitializeProfiles();
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    g_gameSettings.local = 1;
    for (int i = 0; i < (beside == BESIDE_NOBODY ? 1 : 2); i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].slot = (u8)i;
    }
    if (beside == BESIDE_BOT) {
        g_gameSettings.playerSettings[SECOND].locked = 1;
        g_gameSettings.playerSettings[SECOND].partner = PARTNER_CHOSEN;
    }
    Random_SetSelectedStage(s_room.mode, s_room.level);
    Stage_StartConfiguredMatch();
    pool_fill();
    Test_Check(s_pool->count == (beside == BESIDE_NOBODY ? 1 : 2) + s_room.bots, "the room seats its players and its bots");
}

/** Scores one point of the goal: a kill, of the monkey in Frag Tag. */
static void score(int killer, int victim) {
    if (s_room.mode == TRIALS_FRAG_TAG) {
        G_MonkeyMark(s_players[victim].record);
    }
    kill(killer, victim);
}

/** The points of the goal a player is shown. */
static int shown(int player) {
    const Shared_PlayerSettingsRecord *record = s_players[player].record;
    if (s_room.mode == TRIALS_FRAG_TAG) {
        return Seat_SideTags(record);
    }
    return s_room.mode == TRIALS_TEAM ? g_gameSettings.counters.scores[record->rank] : Seat_SideFrags(record);
}

/** Judges the room as each frame does. */
static bool over(void) {
    Playerai_UpdateRoundLimits(s_pool);
    return g_gameSettings.counters.elapsed == 1;
}

/** Two players reach the goal together, whoever scores, and see one count all the way. */
static void check_together(Beside beside) {
    start(beside);
    Test_Check(!over(), "the room starts without a winner");
    for (int point = 1; point <= s_room.goal; point++) {
        Test_Check(!over(), "a count short of the goal plays on");
        score(point % 2 == 0 ? FIRST : SECOND, FOE);
        Test_Check(shown(FIRST) == point && shown(SECOND) == point, "a point of either player counts for both");
    }
    Test_Check(over() && g_gameSettings.counters.humanWon == 1, "the two reach the goal together");
    Test_Check(s_players[FIRST].record->score < s_room.goal && s_players[SECOND].record->score < s_room.goal,
               "and neither did it alone");
    ResultsView view;
    G_ResultsTrialSnapshot(&view);
    Test_Check(view.seats == 1 && view.seat[0].frags == s_room.goal, "the results show the frags of the two");
    Test_Check(view.seat[0].objective == (s_room.mode == TRIALS_FRAG_TAG ? s_room.goal : 0), "and their tags");
}

/** The fall of a player by the other costs a frag and is never a tag. */
static void check_mates(Beside beside) {
    start(beside);
    score(FIRST, SECOND);
    Test_Check(s_players[FIRST].record->score == -1 && s_players[FIRST].record->resultScore == 0, "a teammate is no frag and no tag");
    kill(SECOND, FOE);
    Test_Check(s_room.mode == TRIALS_TEAM || (Seat_SideFrags(s_players[FIRST].record) == 0 && Seat_SideFrags(s_players[SECOND].record) == 0),
               "the frag of one makes up for the loss of the other");
}

/** The opponents of a room without teams do not add up. One of them alone at the goal beats the players. */
static void check_opponents(Beside beside) {
    start(beside);
    Test_Check(s_room.bots >= 2, "a room has two bots or more");
    for (int i = FOE; i < FOE + 2; i++) {
        for (int point = 1; point < s_room.goal; point++) {
            score(i, FIRST);
        }
    }
    if (s_room.mode == TRIALS_TEAM) {
        Test_Check(over() && g_gameSettings.counters.humanWon == 0, "the opponents of a team room are a team");
        return;
    }
    Test_Check(!over() && Seat_SideFrags(s_players[FOE].record) == s_players[FOE].record->score, "each opponent counts alone");
    score(FOE, SECOND);
    Test_Check(over() && g_gameSettings.counters.humanWon == 0, "one opponent at the goal wins the room");
}

/** The world update keeps the place of the arrow of every player who counts together, in every mode. */
static void check_arrow_place(Beside beside) {
    start(beside);
    memset(s_arrow_builds, 0, sizeof s_arrow_builds);
    Player_UpdateWorldPlayers(s_pool);
    Test_Check(s_arrow_builds[FIRST] == 1 && s_arrow_builds[SECOND] == 1, "the arrow of both players follows them");
    Test_Check(s_arrow_builds[FOE] == (s_room.mode == TRIALS_TEAM), "an opponent has one in a team room alone");
}

/** One person alone counts as before: every point is its own, and the goal is reached by it. */
static void check_alone(void) {
    enum { FIRST_BOT = 1 };
    start(BESIDE_NOBODY);
    for (int point = 1; point <= s_room.goal; point++) {
        Test_Check(!over(), "one person plays on short of the goal");
        score(FIRST, FIRST_BOT);
        Test_Check(shown(FIRST) == point && s_players[FIRST].record->score == point, "every point is its own");
    }
    Test_Check(over() && g_gameSettings.counters.humanWon == 1, "and wins the room");
}

/** Plays every room with a goal of the first pages. */
static void check_rooms(void) {
    const TrialsProvider *climb = Trials_Endless();
    const TrialsRerolls rerolls = {0};
    int seen[TRIALS_TEAM + 1] = {0};
    static TrialsPage page;

    for (int number = 0; number < PAGES; number++) {
        Test_Check(climb->page(climb->self, SEED, number, &rerolls, &page) == MOTECH_OK, "the climb has the page");
        for (int i = 0; i < page.rooms; i++) {
            s_room = page.room[i];
            if (TrialsKind_HasBoss(s_room.kind)) {
                continue;
            }
            seen[s_room.mode]++;
            for (Beside beside = BESIDE_PERSON; beside < BESIDE_KINDS; beside++) {
                check_together(beside);
                check_mates(beside);
                check_opponents(beside);
                check_arrow_place(beside);
            }
            check_alone();
        }
    }
    Test_Check(seen[TRIALS_FRAG_TAG] > 0 && seen[TRIALS_BLOODLUST] > 0 && seen[TRIALS_TEAM] > 0, "the pages hold every mode");
}

/** The ally of a run counts with the players, an opponent in the seat of an old partner does not, and no other play mode adds up. */
static void check_seats(void) {
    Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[SECOND];
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    seat->enabled = seat->locked = 1;
    Test_Check(!Seat_CountsTogether(seat), "a bot of the room is an opponent");
    seat->partner = PARTNER_ALLY;
    Test_Check(Seat_CountsTogether(seat), "the ally is not");
    g_gameSettings.controllerMode = PARTNER_MODE_TWO_PLAYER;
    Test_Check(!Seat_CountsTogether(seat), "a Trial of the cartridge keeps its own rules");

    extern s32 Random_AddStageOpponent(u8 *request);
    u8 request[4] = {1, TRIALS_EASY, 1, 0};
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].partner = PARTNER_CHOSEN;
    }
    const s32 taken = Random_AddStageOpponent(request);
    Test_Check(taken >= 0 && !Seat_CountsTogether(&g_gameSettings.playerSettings[taken]), "an opponent takes no old mark over");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    Com_RngReseed(1); /* the engine seeds at boot, and a stage start holds the streams */
    check_rooms();
    check_seats();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}

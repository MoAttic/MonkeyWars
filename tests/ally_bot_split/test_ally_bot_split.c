/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The views of the bots on the side of the people: which ones g_allyBotSplit gives a view as a match starts, for the bot chosen
 * in a Trial, the ally of a run and the team mates of a team match, and how a change of it reaches the match in play. */
#include <string.h>

#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "PORT/NET_SEAM.H"
#include "PORT/TRIAL_PARTNER.H"
#include "SYSTEM/LIST.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);

/** The sides of a match, and the play mode of a match that is no Trial. */
enum { PEOPLE = 0, OPPONENTS = 1, MODE_MATCH = 0 };
#define SEAT(number) Com_SeatBit(number)

static MoTechCvarRegistry *s_cvars;

/** Clears the seats for a match and puts a person in the first one. */
static void open_match(int mode, bool teams) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.counters.teams = teams;
    g_gameSettings.playerSettings[0].enabled = 1;
}

/** Puts a bot in a seat, on a side and with its mark of a partner. */
static void add_bot(int seat, int side, TrialPartner partner) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
    record->enabled = 1;
    record->locked = 1;
    record->rank = (u8)side;
    record->partner = (u8)partner;
}

/** Gives the seats that are watched, one bit each. */
static Com_SeatMask watched(void) {
    Com_SeatMask seats = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        seats |= g_gameSettings.playerSettings[i].watched ? SEAT(i) : 0;
    }
    return seats;
}

static void ask(const char *count) {
    Test_Check(motech_cvar_set(s_cvars, "g_allyBotSplit", count) == MOTECH_OK, "the option takes the count");
}

/** Starts the match that is seated and gives the seats that are watched. */
static Com_SeatMask started(const char *count) {
    ask(count);
    TrialsFlow_ViewPartners();
    return watched();
}

static void trial_partners(void) {
    static const int modes[] = {PARTNER_MODE_TWO_PLAYER, PARTNER_MODE_RUN};
    for (size_t i = 0; i < sizeof modes / sizeof *modes; i++) {
        open_match(modes[i], false);
        add_bot(1, PEOPLE, PARTNER_CHOSEN);
        add_bot(7, PEOPLE, PARTNER_NONE);
        TrialsFlow_ViewPartners();
        Test_Check(watched() == SEAT(1), "the chosen bot has a view from the start, and an opponent of equal rank has none");
        Test_Check(started("0") == 0, "a rematch after a turn off takes the view");
        Test_Check(started("10") == SEAT(1), "and one after a turn on gives it back");
        ask("1");
    }
}

static void run_allies(void) {
    open_match(PARTNER_MODE_RUN, false);
    add_bot(7, PEOPLE, PARTNER_ALLY);
    add_bot(6, OPPONENTS, PARTNER_NONE);
    Test_Check(started("1") == SEAT(7) && started("0") == 0, "the ally of a run is an ally bot too");
    add_bot(1, PEOPLE, PARTNER_CHOSEN);
    Test_Check(started("1") == SEAT(1), "the chosen bot comes before the ally");
    Test_Check(started("2") == (SEAT(1) | SEAT(7)) && started("10") == (SEAT(1) | SEAT(7)), "a higher count shows both");
    g_gameSettings.counters.teams = 1;
    add_bot(5, PEOPLE, PARTNER_NONE);
    Test_Check(started("2") == (SEAT(1) | SEAT(7)) && started("3") == (SEAT(1) | SEAT(5) | SEAT(7)),
               "a team mate of the room comes after both");
}

static void team_mates(void) {
    const Com_SeatMask every_bot = Com_SeatsFirst(COM_SEAT_MAX) & ~SEAT(0);
    Com_SeatMask mates = 0;
    for (int i = 2; i < COM_SEAT_MAX; i += 2) {
        mates |= SEAT(i);
    }
    open_match(MODE_MATCH, true);
    for (int i = 1; i < COM_SEAT_MAX; i++) {
        add_bot(i, i % 2 ? OPPONENTS : PEOPLE, PARTNER_NONE);
    }
    Test_Check(started("0") == 0, "no count, no view");
    Test_Check(started("1") == SEAT(6), "the first team mate to join has the one view");
    Test_Check(started("3") == (SEAT(6) | SEAT(4) | SEAT(2)), "more follow in the order they join");
    Test_Check(started(COM_SEAT_MAX_TEXT) == mates, "every team mate has a view, and no opponent has");
    g_gameSettings.playerSettings[1].locked = 0;
    g_gameSettings.playerSettings[1].rank = OPPONENTS;
    Test_Check(started(COM_SEAT_MAX_TEXT) == (every_bot & ~SEAT(1)), "with a person on each team every bot is beside one");
    g_gameSettings.playerSettings[1].locked = 1;
    for (int i = 1; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].rank = PEOPLE;
    }
    Test_Check(started("10") == 0x07FE, "ten of the team mates have a view");
    Test_Check(started(COM_SEAT_MAX_TEXT) == every_bot, "and at most every seat");
}

static void left_alone(void) {
    static const NetSeam seam = {.shadow = false};
    static const char *const counts[] = {"0", "1", "16"};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; i++) {
        open_match(MODE_MATCH, false);
        add_bot(1, PEOPLE, PARTNER_CHOSEN);
        add_bot(7, PEOPLE, PARTNER_NONE);
        g_gameSettings.playerSettings[1].watched = 1;
        Test_Check(started(counts[i]) == SEAT(1), "a match without teams has no ally bot, and an old partner mark makes none");
        g_gameSettings.counters.teams = 1;
        g_gameSettings.playerSettings[0].locked = 1;
        Test_Check(started(counts[i]) == SEAT(1), "a team match of bots alone keeps the view it has");
        g_gameSettings.playerSettings[0].locked = 0;
        g_netSeam = &seam;
        Test_Check(started(counts[i]) == SEAT(1), "a locked seat of a network match may hold a person of another machine");
        g_netSeam = nullptr;
    }
}

/* ---- the match in play ---- */

/** The players of the match in play: a person, two team mates and an opponent. */
enum { PLAYERS = 4, FIRST_MATE = 7, SECOND_MATE = 6, OPPONENT = 5 };
static const int k_seat_of[PLAYERS] = {0, FIRST_MATE, SECOND_MATE, OPPONENT};
static SharedPlayer s_players[PLAYERS];
static GameplayCamera s_cameras[COM_SEAT_MAX];
static CCameraText s_message;

/** Puts the players of a team match in play with the camera pool a round has, and starts it with no ally view. */
static void play_match(void) {
    struct ScreenMessageOwner *owner = g_gameSession.players;
    open_match(MODE_MATCH, true);
    add_bot(FIRST_MATE, PEOPLE, PARTNER_NONE);
    add_bot(SECOND_MATE, PEOPLE, PARTNER_NONE);
    add_bot(OPPONENT, OPPONENTS, PARTNER_NONE);
    List_InitializeIntrusive(&owner->active, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->available, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->activeMessages, 0, sizeof(void *));
    List_AppendIntrusive(&owner->activeMessages, &s_message);
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        s_cameras[i].index = i;
        List_AppendIntrusive(&owner->available, &s_cameras[i]);
    }
    for (int i = 0; i < PLAYERS; i++) {
        s_players[i] = (SharedPlayer){.record = &g_gameSettings.playerSettings[k_seat_of[i]], .computerControlled = i > 0};
        s_players[i].next = i + 1 < PLAYERS ? &s_players[i + 1] : nullptr;
    }
    g_gameSession.menu->m_ActiveList.head = s_players;
    s_players[0].view = Pools_RecycleModel(owner);
    Test_Check(started("0") == 0, "the match starts with the view of the person");
}

/** Changes the count in the match in play and gives the players with a camera, one bit each. */
static uint32_t followed(const char *count) {
    uint32_t players = 0;
    int cameras = 0;
    ask(count);
    TrialsFlow_FollowViews();
    for (int i = 0; i < PLAYERS; i++) {
        players |= s_players[i].view != nullptr ? 1U << (unsigned)i : 0U;
        cameras += s_players[i].view != nullptr;
        Test_Check(i == 0 || (s_players[i].view != nullptr) == (s_players[i].record->watched != 0), "a mark goes with a camera");
    }
    Test_Check(g_gameSession.players->active.count == cameras &&
                   g_gameSession.players->available.count == COM_SEAT_MAX - cameras,
               "no camera is lost and none is shown without a player");
    return players;
}

static void in_play(void) {
    play_match();
    const void *own = s_players[0].view;
    Test_Check(followed("0") == 0x1, "no change, no camera");
    Test_Check(followed("1") == 0x3, "a turn on splits the screen at once");
    Test_Check(Gsky_PostScaledScreenMessage(g_gameSession.players, s_players[1].view, (u8 *)"PICKUP", 1.0f) == &s_message &&
                   g_gameSession.players->activeMessages.count == 0,
               "the view of the bot holds the one message");
    Test_Check(followed("0") == 0x1 && g_gameSession.players->activeMessages.count == 1,
               "a turn off leaves the screen to the person and gives the message back");
    Test_Check(followed("10") == 0x7, "a higher count shows both team mates and never the opponent");
    Test_Check(followed("1") == 0x3, "a lower count keeps the first");
    s_players[1].record->rank = OPPONENTS;
    Test_Check(followed("2") == 0x5, "a bot that changed sides loses the view with the next change");
    static const NetSeam seam = {.shadow = false};
    g_netSeam = &seam;
    Test_Check(followed("0") == 0x5, "a network match keeps its views");
    g_netSeam = nullptr;
    Test_Check(followed("0") == 0x1 && s_players[0].view == own, "the person keeps the same camera all along");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    s_cvars = motech_engine_cvars(engine);
    trial_partners();
    run_allies();
    team_mates();
    left_alone();
    in_play();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}

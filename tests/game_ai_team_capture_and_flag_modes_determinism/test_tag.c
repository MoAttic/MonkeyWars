/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Frag Tag: who is picked, how the retaliation pickup turns the tag round, what a death or a
 * leaving player does to it, the clock of the match and the tag limit. */
#include "test_world.h"
#include "tick_clock.h"

extern void Playerai_RespawnFragTagPlayer(void *player);
extern void *Playerai_FindTransientPlayer(CPlayerPool *pool);
extern void Player_DrawFragTagAssignmentIcon(const void *view);

enum {
    ROUND_START = 0,
    ROUND_SELECT = 1,
    ROUND_ALL = 2,
    ROUND_ROTATE = 3,
    ROUND_CYCLE = 4,
    ROUND_ASSIGN = 5,
    ROUND_FLIP = 6,
    ROUND_PLAY = 7
};
enum { FLIP_TICKS = 225, IT_HEALTH = 0xA00, MUSIC_RETALIATION = 61, MUSIC_BEFORE = 7 };

/** Runs the pick of a round and returns how many frames the rotation took. */
static int run_pick(void) {
    int frames = 0;
    while (World_Rules()->m_FragTagMode != ROUND_PLAY) {
        World_Select();
        Test_Check(++frames < 200, "a pick ends");
    }
    return frames;
}

static void check_pick(void) {
    bool seen[SEATS] = {false};
    for (uint32_t seed = 0; seed < 16; ++seed) {
        World_Boot(0xA5, MODE_TAG, seed);
        CGameStatus *rules = World_Rules();
        World_Select();
        Test_Check(rules->m_FragTagMode == ROUND_SELECT, "a round starts with the pick");
        World_Select();
        const int chosen = rules->m_FragTagPlayerChosen;
        Test_Check(rules->m_FragTagMode == ROUND_ROTATE && chosen >= 0 && chosen < SEATS,
                   "a random pick rotates");
        /* The rotation runs from the chosen place to 20 - chosen and lands on the place before it.
         */
        Test_Check(run_pick() == 20 - 2 * chosen, "the rotation has its length");
        const int it = World_OnlyIt();
        Test_Check(it == (19 - chosen) % SEATS, "the rotation lands on one player");
        Test_Check(g_w.players[it].health == IT_HEALTH,
                   "that player takes the health of the rules");
        seen[it] = true;
        World_ForgetEvents();
        for (int i = 0; i < SEATS; ++i) {
            Player_DrawFragTagAssignmentIcon(&g_w.views[i]);
        }
        Test_Check(World_Events(EVENT_ICON) == SEATS,
                   "each view that saw the rotation draws the icon once");
    }
    int places = 0;
    for (int i = 0; i < SEATS; ++i) {
        places += seen[i];
    }
    Test_Check(places > 1, "different seeds pick different players");
}

static void check_pick_skips_eliminated(void) {
    World_Boot(0xA5, MODE_TAG, 3);
    CGameStatus *rules = World_Rules();
    World_Select();
    World_Record(0)->assigned = 1;
    World_Select();
    const int chosen = rules->m_FragTagPlayerChosen;
    (void)run_pick();
    /* Three players are left, the places count from seat 1. */
    Test_Check(World_OnlyIt() == 1 + (39 - chosen) % 3,
               "a player out of the round is never picked");
}

static void check_cycle(void) {
    World_Boot(0xA5, MODE_TAG, 1);
    CGameStatus *rules = World_Rules();
    rules->m_FragTagSelectionType = 0;
    for (int round = 1; round <= 2 * SEATS; ++round) {
        rules->m_FragTagMode = ROUND_START;
        World_Select();
        World_Select();
        Test_Check(rules->m_FragTagMode == ROUND_CYCLE &&
                       rules->m_FragTagPlayerChosen == round % SEATS,
                   "each round moves the start of the pick by one player");
        (void)run_pick();
        Test_Check(World_OnlyIt() >= 0, "the round has one player that is it");
    }
}

/** Puts one seat in play as the player that is it. */
static void make_it(int seat) {
    G_MonkeyMark(World_Record(seat));
    World_Rules()->m_FragTagMode = ROUND_PLAY;
}

static void check_retaliation(void) {
    World_Boot(0x5A, MODE_TAG, 1);
    CGameStatus *rules = World_Rules();
    make_it(2);
    World_Retaliate(0, 0);
    Test_Check(World_OnlyIt() == 2 && rules->m_FragTagMode == ROUND_PLAY,
               "only the player that is it retaliates");

    World_Retaliate(2, 1);
    Test_Check(World_OnlyIt() == -1 && World_Record(2)->assigned == 1 &&
                   rules->m_FragTagMode == ROUND_ALL,
               "the pickup takes the tag off");
    Test_Check(World_Last(EVENT_MUSIC) == MUSIC_RETALIATION, "the retaliation plays its music");

    World_Select();
    Test_Check(rules->m_FragTagMode == ROUND_ASSIGN && rules->m_FragTagFlipTimer == FLIP_TICKS,
               "the timer starts");
    World_Select();
    Test_Check(rules->m_FragTagMode == ROUND_FLIP, "the tag is handed out");
    for (int i = 0; i < SEATS; ++i) {
        Test_Check(G_IsMonkey(World_Record(i)) == (i != 2),
                   "everybody else is it for the retaliation");
    }
    Test_Check(Playerai_FindTransientPlayer(World_Pool()) == NULL,
               "no one player is it while the timer runs");

    for (int tick = 1; tick < FLIP_TICKS; ++tick) {
        World_Select();
        Test_Check(rules->m_FragTagFlipTimer == FLIP_TICKS - tick, "the timer counts one a frame");
    }
    World_Select();
    Test_Check(rules->m_FragTagMode == ROUND_PLAY && rules->m_FragTagFlipTimer == 0,
               "the timer ends in play");
    Test_Check(World_OnlyIt() == 2 && World_Record(2)->assigned == 0,
               "the tag comes back to the player who had it");
    Test_Check(Playerai_FindTransientPlayer(World_Pool()) == &g_w.players[2],
               "and that player is found again");
    Test_Check(World_Last(EVENT_MUSIC) == MUSIC_BEFORE, "the music from before returns");
}

/** Runs the HUD pass of every view and returns how many icons it showed. */
static int draw_icons(void) {
    World_ForgetEvents();
    for (int i = 0; i < SEATS; ++i) {
        Player_DrawFragTagAssignmentIcon(&g_w.views[i]);
    }
    return World_Events(EVENT_ICON);
}

/** Runs one tick of the round. */
static void tick_round(int hz) {
    Tick_Next(hz);
    World_Select();
}

/** The wheel turns as long at any tick rate, and its icon stands on one view after the other with
 * no gap. */
static void check_wheel_rate(int hz) {
    World_Boot(0xA5, MODE_TAG, 1);
    CGameStatus *rules = World_Rules();
    rules->m_FragTagSelectionType = 0;
    Tick_Start();
    (void)draw_icons(); /* what the matches before left: shown once, then dropped */
    Test_Check(draw_icons() == 0, "no icon is left over");
    int ticks = 0;
    bool turns = false;
    while (rules->m_FragTagMode != ROUND_PLAY) {
        tick_round(hz);
        Test_Check(++ticks < 2 * hz, "the wheel stops");
        const int icons = draw_icons();
        turns = turns || icons != 0;
        Test_Check(icons == (turns ? 1 : 0), "one view shows the icon on every tick of the wheel");
    }
    /* The start, the pick and the 18 steps from the first place to the last. */
    Test_Check(Tick_Lasts(ticks, hz, 20), "the wheel turns as long at any tick rate");
    int shown = 1;
    for (int i = 0; i < hz; ++i) {
        tick_round(hz);
        shown += draw_icons();
    }
    Test_Check(shown >= hz / 30 && shown <= hz / 30 + 1, "the last icon stands for one frame");
}

/** The retaliation and its music last seven and a half seconds at any tick rate. */
static void check_flip_rate(int hz) {
    World_Boot(0x5A, MODE_TAG, 1);
    make_it(2);
    World_Retaliate(2, 1);
    Tick_Start();
    int ticks = 0;
    while (World_Last(EVENT_MUSIC) == MUSIC_RETALIATION) {
        tick_round(hz);
        Test_Check(++ticks < 8 * hz, "the retaliation ends");
    }
    Test_Check(Tick_Lasts(ticks, hz, 2 + FLIP_TICKS), "the retaliation is as long at any tick rate");
    Test_Check(World_Last(EVENT_MUSIC) == MUSIC_BEFORE && World_OnlyIt() == 2,
               "the music and the tag come back together");
}

void Test_TagWheelRate(void) {
    for (int i = 0; i < TICK_RATES; ++i) {
        check_wheel_rate(k_tickRates[i]);
    }
}

void Test_TagFlipRate(void) {
    for (int i = 0; i < TICK_RATES; ++i) {
        check_flip_rate(k_tickRates[i]);
    }
}

static void check_death_and_leaving(void) {
    World_Boot(0x5A, MODE_TAG, 1);
    make_it(1);
    World_ForgetEvents();
    World_Kill(1);
    Test_Check(World_OnlyIt() == 1, "a death does not move the tag");
    Test_Check(World_Events(EVENT_ACTOR_STATE) == 0, "and returns no flag");

    World_Remove(1);
    World_Select();
    Test_Check(World_Rules()->m_FragTagMode == ROUND_PLAY &&
                   Playerai_FindTransientPlayer(World_Pool()) == NULL,
               "the unit hands the tag to nobody when its player leaves the list");
    World_Rules()->m_FragTagMode = ROUND_START;
    World_Select();
    World_Select();
    (void)run_pick();
    int it = 0;
    for (SharedPlayer *node = World_Pool()->m_ActiveList.head; node != NULL; node = node->next) {
        it += G_IsMonkey(node->record);
    }
    Test_Check(it == 1, "the next round picks one of the players that are left");
}

static void check_respawn(void) {
    static const uint32_t cues[] = {6305, 6505, 6405};
    for (int skin = 0; skin < 3; ++skin) {
        World_Boot(0xA5, MODE_TAG, 1);
        World_Rules()->m_nFragTagSkin = skin;
        g_w.players[3].locked = 1;
        g_w.players[3].health = 0;
        Playerai_RespawnFragTagPlayer(&g_w.players[3]);
        Test_Check(World_OnlyIt() == 3 && g_w.players[3].locked == 0,
                   "the respawned player is it and may move");
        Test_Check(g_w.players[3].health == FULL_HEALTH && World_Events(EVENT_PLACE) == 1,
                   "it is placed with health");
        Test_Check(World_Last(EVENT_SOUND) == cues[skin], "with the cue of the skin");
    }
}

static void check_clock(void) {
    static const int rates[] = {37, 60, 144, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        World_Boot(0xA5, MODE_TAG, 1);
        CGameStatus *rules = World_Rules();
        make_it(0);
        /* Two seconds of the clock, which counts fifteen units a second. */
        rules->timeLimit = 30.0f;
        const float frame_time = 15.0f / (float)rates[r];
        int frames = 0;
        while (rules->elapsed == 0) {
            World_Tick(frame_time);
            Test_Check(++frames <= 2 * rates[r] + 2, "the clock runs out");
        }
        Test_Check(frames >= 2 * rates[r] - 1, "no sooner than its time");
        Test_Check(rules->timeLimit == 0.0f && World_Events(EVENT_PLAYER_STATE) == SEATS,
                   "the round ends once");
        World_Tick(frame_time);
        Test_Check(World_Events(EVENT_PLAYER_STATE) == SEATS && rules->timeLimit == 0.0f,
                   "and stays ended");
    }
}

static void check_tag_limit(void) {
    World_Boot(0xA5, MODE_TAG, 1);
    CGameStatus *rules = World_Rules();
    Test_Check(rules->m_FragTagLimit == 10, "the match takes the tag limit from the settings");
    make_it(0);
    for (int i = 0; i < 20; ++i) {
        G_MatchFall(World_Record(1), World_Record(2));
    }
    for (int i = 0; i < 9; ++i) {
        G_MatchFall(World_Record(0), World_Record(2));
    }
    World_Select();
    Test_Check(World_Record(2)->score == 29 && World_Record(2)->resultScore == 9 &&
                   rules->elapsed == 0,
               "a fall of the monkey is a frag and a tag, and frags alone reach no tag limit");
    G_MatchFall(World_Record(0), World_Record(0));
    Test_Check(World_Record(0)->score == -1 && World_Record(0)->resultScore == 0,
               "a monkey that kills itself gives no tag");
    G_MatchFall(World_Record(0), World_Record(2));
    World_Select();
    Test_Check(rules->elapsed == 1 && g_cartridge_host.match.result.seat == 2,
               "the tenth tag ends the round for its player");

    World_Boot(0xA5, MODE_TAG, 1);
    World_Rules()->m_FragTagLimit = 0;
    G_RolesStart(ROLES_FRAG_TAG);
    Test_SeatTotal(2, 99, 99);
    Test_Check(!G_MatchReached(0), "a limit of 0 is no limit");
}

void Test_Tag(void) {
    check_pick();
    check_pick_skips_eliminated();
    check_cycle();
    check_retaliation();
    check_death_and_leaving();
    check_respawn();
    check_clock();
    check_tag_limit();
}

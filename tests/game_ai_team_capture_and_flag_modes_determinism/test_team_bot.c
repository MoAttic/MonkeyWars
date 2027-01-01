/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Teams and bots: the leading team, the team score limit, whom a bot may attack,
 * how its goal moves with the mode and a clean next match. No unit balances the teams: each player
 * takes the team they choose. */
#include "test_world.h"
#include "COMMON/OBJRECV5.H"
#include "PORT/TRIAL_PARTNER.H"

extern void Playerai_CreditDamageSource(SharedPlayer *damagedPlayer, struct TransientPlayerDamagePacket *damagePacket);
extern s32 Playerai_FindHighestScoringPlayerIndex(CPlayerPool *pool);
extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Target_UpdateTargetSelection(void *brain);
extern s32 Nav_SelectPlayerState(AiController *brain);
extern void Nav_FollowMarkerCarrierRoute(SharedPlayer *player);
extern void Nav_SeekUnclaimedMarker(SharedPlayer *player);
extern void Nav_UpdateTransientJumpRoute(SharedPlayer *player);

enum { STATE_FIGHT = 1, STATE_ROAM = 2, STATE_SEEK_FLAG = 9, STATE_CARRY = 10, STATE_TAG = 11 };

static void check_leading_team(void) {
    World_Boot(0xA5, MODE_TEAM, 1);
    World_Teams(3, 1, 3, 1);
    World_Record(0)->deathsNormal[1] = 2;
    World_Record(2)->deathsNormal[3] = 2;
    World_Record(1)->deathsNormal[0] = 3;
    World_Record(1)->deathsNormal[1] = 40;
    Test_Check(Playerai_FindHighestScoringPlayerIndex(World_Pool()) == 3,
               "the kills of a team are added up");
    World_Record(3)->deathsNormal[2] = 1;
    Test_Check(Playerai_FindHighestScoringPlayerIndex(World_Pool()) == 1,
               "a tie goes to the lower team");
    World_Record(3)->rank = NO_TEAM;
    Test_Check(Playerai_FindHighestScoringPlayerIndex(World_Pool()) == 0,
               "a player without a team stops the count");
}

static void check_team_limit(void) {
    World_Boot(0xA5, MODE_TEAM, 1);
    CGameStatus *rules = World_Rules();
    Test_Check(rules->teams == 1 && rules->mode == 10, "a team match plays to the frag limit");
    World_Teams(4, 4, 1, 1);
    Test_TeamTotal(4, 9, 0);
    World_Tick(0.0f);
    Test_Check(rules->elapsed == 0, "a team below the limit plays on");
    Test_TeamTotal(4, 10, 0);
    World_Tick(0.0f);
    Test_Check(rules->elapsed == 1 && rules->round == 1, "the limit ends the match");
}

static bool is_candidate(const AiController *brain, int seat, s32 *distance) {
    for (int i = 0; i < brain->candidateCount; ++i) {
        if (brain->candidates[i] == &g_w.players[seat]) {
            *distance = brain->candidateDistances[i];
            return true;
        }
    }
    return false;
}

static void check_targets(void) {
    AiController *brain = &g_w.brains[0];
    s32 distance = 0;
    World_Boot(0x5A, MODE_TEAM, 1);
    World_Teams(0, 0, 1, 1);
    g_w.players[3].health = 0;
    (void)Nav_CollectEnemyTargets(brain);
    Test_Check(brain->candidateCount == 1 && is_candidate(brain, 2, &distance) && distance == 200,
               "a bot collects the living players of the other teams");

    World_Boot(0x5A, MODE_SOLO, 1);
    (void)Nav_CollectEnemyTargets(brain);
    Test_Check(brain->candidateCount == SEATS - 1, "without teams every other player is an enemy");

    World_Boot(0x5A, MODE_TAG, 1);
    G_MonkeyMark(World_Record(2));
    (void)Nav_CollectEnemyTargets(brain);
    Test_Check(is_candidate(brain, 2, &distance) && distance == 160,
               "the player that is it looks nearer");
    Test_Check(is_candidate(brain, 1, &distance) && distance == 100,
               "the others keep their distance");

    World_Boot(0x5A, MODE_TEAM, 1);
    World_Teams(0, 0, 1, 1);
    g_behaviour_filter = 1;
    (void)Nav_CollectEnemyTargets(brain);
    brain->target = &g_w.players[2].actor;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &g_w.players[2].actor, "a bot keeps an enemy target");
    Test_Check(brain->targetPosition.x == 200.0f, "and follows its position");
    brain->target = &g_w.players[1].actor;
    (void)Target_UpdateTargetSelection(brain);
    Test_Check(brain->target == &g_w.players[2].actor,
               "a bot leaves a target of its own team for the nearest enemy");
}

static s32 goal_of(int seat, s32 from) {
    g_w.brains[seat].state = from;
    (void)Nav_SelectPlayerState(&g_w.brains[seat]);
    return g_w.brains[seat].state;
}

static void check_goals(void) {
    World_Boot(0xA5, MODE_FLAG, 1);
    World_Teams(0, 0, 1, 1);
    Test_Check(goal_of(0, STATE_ROAM) == STATE_SEEK_FLAG, "a roaming bot goes for a free flag");
    Test_Check(goal_of(0, STATE_FIGHT) == STATE_SEEK_FLAG, "a fighting bot does too");
    g_random_between = 0.0f;
    Test_Check(goal_of(0, STATE_ROAM) != STATE_SEEK_FLAG, "but not on every draw");
    g_random_between = 1.0f;

    World_ClaimFlag(2, 1);
    Test_Check(goal_of(2, STATE_ROAM) == STATE_CARRY, "the carrier runs with the flag");
    g_w.brains[0].target = &g_w.players[2].actor;
    Test_Check(goal_of(0, STATE_ROAM) == STATE_FIGHT,
               "a bot with a target fights while the flag is held");
    g_w.brains[0].target = NULL;
    Test_Check(goal_of(0, STATE_ROAM) != STATE_SEEK_FLAG, "nobody seeks a flag that is held");

    World_Boot(0xA5, MODE_TEAM, 1);
    Test_Check(goal_of(0, STATE_ROAM) != STATE_SEEK_FLAG, "a team match has no flag to seek");

    World_Boot(0xA5, MODE_TAG, 1);
    G_MonkeyMark(World_Record(0));
    Test_Check(goal_of(0, STATE_ROAM) == STATE_TAG, "the bot that is it hunts");
    World_Rules()->m_FragTagFlipTimer = 1;
    Test_Check(goal_of(0, STATE_TAG) == STATE_ROAM, "and roams while the tag turns round");
}

static void check_routes(void) {
    World_Boot(0xA5, MODE_FLAG, 1);
    World_ForgetEvents();
    Nav_SeekUnclaimedMarker(&g_w.players[0]);
    Test_Check(World_Events(EVENT_STEER) == 1, "a bot steers to a free flag");
    World_ClaimFlag(1, 1);
    Nav_SeekUnclaimedMarker(&g_w.players[1]);
    Test_Check(g_w.brains[1].state == STATE_CARRY, "the bot that got it turns carrier");
    Nav_SeekUnclaimedMarker(&g_w.players[0]);
    Test_Check(g_w.brains[0].state == STATE_ROAM, "the others give the search up");

    World_ForgetEvents();
    Nav_FollowMarkerCarrierRoute(&g_w.players[1]);
    Test_Check(World_Events(EVENT_STEER) == 1 && World_Events(EVENT_BRAIN_STATE) == 0,
               "the carrier keeps its route");
    Nav_FollowMarkerCarrierRoute(&g_w.players[0]);
    Test_Check(World_Events(EVENT_STEER) == 1 && World_Last(EVENT_BRAIN_STATE) == STATE_ROAM,
               "a bot without the flag leaves that route");

    World_Boot(0xA5, MODE_TAG, 1);
    Nav_UpdateTransientJumpRoute(&g_w.players[0]);
    Test_Check(g_w.brains[0].state == STATE_ROAM, "a bot that is not it leaves the tag route");
}

static void check_next_match(void) {
    static const MatchMode modes[] = {MODE_FLAG, MODE_TAG, MODE_TEAM, MODE_SOLO};
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i) {
        World_Boot(0xA5, MODE_FLAG, 1);
        CGameStatus *rules = World_Rules();
        for (int team = 0; team < 5; ++team) {
            rules->scores[team] = rules->counts[team] = 7;
        }
        rules->elapsed = rules->round = 1;
        World_ClaimFlag(1, 1);
        World_StartMatch(modes[i]);
        Test_Check(rules->elapsed == 0 && rules->round == 0 && !G_FlagIsCarried() && World_OnlyIt() == -1,
                   "a new match is open");
        for (int team = 0; team < 5; ++team) {
            Test_Check(rules->scores[team] == 0 && rules->counts[team] == 0,
                       "with empty team rows");
        }
        Test_Check(G_CaptureRuns() == (modes[i] == MODE_FLAG) &&
                       G_FragTagRuns() == (modes[i] == MODE_TAG) &&
                       rules->teams == (modes[i] == MODE_FLAG || modes[i] == MODE_TEAM),
                   "and the rules of its own mode only");
    }
}

/** The damage seat 0 takes from a hit of another seat, whose difficulty passes it on whole. */
static s32 hit_of(int from, int seat) {
    struct TransientPlayerDamagePacket packet = {.source = &g_w.players[from], .amount = 1000};
    World_Record(from)->team = 2;
    Playerai_CreditDamageSource(&g_w.players[seat], &packet);
    return packet.amount;
}

/** Seats Player 1 in seat 0, the bot chosen for Player 2 in seat 1 on the side of Player 1 and opponents in the others. */
static void boot_partnered(MatchMode mode, int play_mode) {
    World_Boot(0xA5, mode, 1);
    g_gameSettings.controllerMode = (u8)play_mode;
    g_gameSettings.multiplayerRuleBytes[0] = 0;
    g_w.players[0].computerControlled = 0;
    for (int i = 0; i < SEATS; ++i) {
        World_Record(i)->enabled = 1;
        World_Record(i)->locked = i != 0;
        World_Record(i)->rank = (u8)(i > 1);
    }
    World_Record(1)->partner = PARTNER_CHOSEN;
}

/** In a two player Trial without teams the bot chosen for Player 2 is a rival: it and Player 1 hurt each other. In a team
 * Trial and in a run they do each other no harm while friendly fire is off. */
static void check_partner_damage(void) {
    boot_partnered(MODE_SOLO, PARTNER_MODE_TWO_PLAYER);
    Test_Check(World_Rules()->teams == 0, "a match without teams");
    for (int rule = 0; rule < 2; ++rule) {
        g_gameSettings.multiplayerRuleBytes[0] = (u8)rule;
        Test_Check(hit_of(1, 0) == 1000, "without teams the bot of Player 2 hurts Player 1");
        Test_Check(hit_of(0, 1) == 1000, "without teams Player 1 hurts the bot of Player 2");
        Test_Check(hit_of(2, 0) == 1000 && hit_of(2, 1) == 1000, "an opponent hurts both");
        Test_Check(hit_of(1, 2) == 1000 && hit_of(0, 2) == 1000, "both hurt an opponent");
    }
    boot_partnered(MODE_TEAM, PARTNER_MODE_TWO_PLAYER);
    Test_Check(World_Rules()->teams != 0, "a team match");
    Test_Check(hit_of(1, 0) == 0 && hit_of(0, 1) == 0, "team mates of a team Trial do each other no harm");
    Test_Check(hit_of(2, 0) == 1000 && hit_of(1, 2) == 1000, "the other team hurts and is hurt");
    boot_partnered(MODE_SOLO, PARTNER_MODE_RUN);
    Test_Check(hit_of(1, 0) == 0 && hit_of(0, 1) == 0, "in a run the players do each other no harm");
    Test_Check(hit_of(2, 0) == 1000 && hit_of(1, 2) == 1000, "an opponent of a run hurts and is hurt");
}

void Test_TeamBot(void) {
    check_leading_team();
    check_team_limit();
    check_targets();
    check_partner_damage();
    check_goals();
    check_routes();
    check_next_match();
}

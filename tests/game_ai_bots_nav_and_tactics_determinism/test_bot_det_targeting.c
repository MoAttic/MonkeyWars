/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which enemy a bot takes: the collected candidates, their weighted scores, the line of sight and
 * the matrix. */
#include "bot_world.h"

extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Target_UpdateTargetSelection(void *brain);
extern s32 Scaled_HasLineOfSight(AiController *brain, SharedPlayer *target);
extern f32 Scaled_GetScaledAttackRange(AiController *brain);
extern f32 Scaled_GetScaledAggression(AiController *brain);
extern f32 Scaled_GetDifficultyEngagementAdjustment(AiController *brain);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *brain);

/* Bot 0 looks down -z from the origin with everyone else placed ahead of it. */
static void arena(int fill, int seats) {
    Bot_WorldInit(fill, seats, 3);
    Bot_SetPosition(0, 0.0f, 0.0f);
    bot_players[0].actor.yaw = 0.0f;
    for (int i = 1; i < BOT_SEATS; ++i)
        Bot_SetPosition(i, 0.0f, -100.0f * (f32)i);
}

static void select_target(void) {
    Nav_CollectEnemyTargets(&bot_brains[0]);
    Target_UpdateTargetSelection(&bot_brains[0]);
}

static int target_seat(void) {
    return Bot_SeatOf(bot_brains[0].target);
}

static void test_candidates(int fill) {
    arena(fill, 8);
    select_target();
    Test_Check(bot_brains[0].candidateCount == 7 && target_seat() == 1,
               "free for all takes the nearest of seven");

    arena(fill, 8);
    bot_players[1].health = 0;
    bot_players[2].health = 0xFF; /* less than one point of health */
    select_target();
    Test_Check(bot_brains[0].candidateCount == 5 && target_seat() == 3,
               "the dead are no candidates");

    arena(fill, 8);
    bot_players[1].fxFlags = FLAG_CLOAKED;
    select_target();
    Test_Check(bot_brains[0].candidateCount == 7 && bot_brains[0].candidateAccepted[0] == 0 &&
                   target_seat() == 2,
               "a cloaked player is collected and not accepted");

    arena(fill, 8);
    bot_players[1].actor.flags = 0;
    select_target();
    Test_Check(target_seat() == 2, "a player that cannot be targeted is passed over");

    arena(fill, 4);
    g_gameSettings.counters.teams = 2;
    bot_records[1].rank = bot_records[0].rank;
    bot_records[2].rank = bot_records[3].rank = bot_records[0].rank + 1;
    select_target();
    Test_Check(bot_brains[0].candidateCount == 2 && target_seat() == 2,
               "a team mate is no candidate");
    bot_records[2].rank = bot_records[0].rank;
    bot_brains[0].candidateCount = 0; /* nothing collected that could take its place */
    Target_UpdateTargetSelection(&bot_brains[0]);
    Test_Check(bot_brains[0].target == 0, "a target that joined the team is dropped");

    arena(fill, 3);
    Bot_SetPosition(1, 0.0f, -300.0f);
    Bot_SetPosition(2, 0.0f, -300.0f);
    select_target();
    Test_Check(bot_brains[0].candidateDistances[0] == bot_brains[0].candidateDistances[1] &&
                   target_seat() == 1,
               "an exact tie goes to the lower seat");

    arena(fill, 1);
    select_target();
    Test_Check(bot_brains[0].candidateCount == 0 && bot_brains[0].target == 0,
               "an empty arena has no target");
}

static void test_scores(int fill) {
    arena(fill, 2);
    Bot_SetPosition(1, 0.0f, -500.0f);
    select_target();
    Test_Check(bot_brains[0].candidateDistances[0] == 500,
               "ahead a bot's distance is not weighted");

    Bot_SetPosition(1, 0.0f, 500.0f);
    select_target();
    Test_Check(bot_brains[0].candidateDistances[0] == 500 &&
                   bot_brains[0].candidateAccepted[0] == 0,
               "behind, the far cutoff refuses a player");

    bot_brains[0].lastAttacker = &bot_players[1];
    bot_brains[0].attackedTimer = 450;
    select_target();
    Test_Check(bot_brains[0].candidateAccepted[0] == 0,
               "a hit more than fifty frames old does not count");
    bot_brains[0].attackedTimer = 451;
    select_target();
    Test_Check(bot_brains[0].candidateAccepted[0] == 1 && target_seat() == 1,
               "a fresh attacker is accepted");

    arena(fill, 2);
    Bot_SetPosition(1, 0.0f, -1000.0f);
    bot_players[1].computerControlled = 0;
    select_target();
    Test_Check(bot_brains[0].candidateDistances[0] == 800,
               "a human scores four fifths of the distance");
    g_gameSettings.counters.m_bFragTagOn = 1;
    bot_records[1].fragTagEnabled = 1;
    select_target();
    Test_Check(bot_brains[0].candidateDistances[0] == 640,
               "the frag tag holder scores nearer again");
}

static void test_difficulty(int fill) {
    f32 range[3], aggression[3], engagement[3], setting[3];
    arena(fill, 2);
    for (int level = 0; level < 3; ++level) {
        bot_records[0].team = (u8)level;
        range[level] = Scaled_GetScaledAttackRange(&bot_brains[0]);
        aggression[level] = Scaled_GetScaledAggression(&bot_brains[0]);
        engagement[level] = Scaled_GetDifficultyEngagementAdjustment(&bot_brains[0]);
        setting[level] = Scaled_ScaleCharacterSettingByDifficulty(&bot_brains[0]);
    }
    Test_Check(range[0] != range[1] && range[1] != range[2],
               "each difficulty has its attack range");
    Test_Check(aggression[0] != aggression[1] && aggression[1] != aggression[2],
               "and its aggression");
    Test_Check(engagement[0] != engagement[2] && setting[0] != setting[2],
               "and its engagement and pace");
    bot_records[0].team = 7;
    Test_Check(Scaled_GetScaledAttackRange(&bot_brains[0]) == range[0] && bot_records[0].team == 0,
               "an unknown difficulty becomes the first");
}

static void test_line_of_sight(int fill) {
    arena(fill, 2);
    Bot_SetPosition(1, 400.0f, 0.0f);
    Test_Check(Scaled_HasLineOfSight(&bot_brains[0], &bot_players[1]) == 1,
               "open ground is in sight");
    bot_wall_x = 200.0f;
    Test_Check(Scaled_HasLineOfSight(&bot_brains[0], &bot_players[1]) == 0,
               "a wall hides the target");
    bot_wall_x = 800.0f;
    Test_Check(Scaled_HasLineOfSight(&bot_brains[0], &bot_players[1]) == 1,
               "a wall behind it does not");
}

/* Everyone walks around for hz ticks while each bot picks targets, with hits, deaths and cloaks on
 * the way. */
static BotDigest skirmish(int fill, int hz, uint64_t seed) {
    BotDigest digest = Bot_DigestStart();
    Bot_WorldInit(fill, BOT_SEATS, seed);
    g_gameSettings.counters.teams = seed % 2 ? 0 : 2;
    for (int i = 0; i < BOT_SEATS; ++i) {
        bot_records[i].rank = (u8)(i % 2);
        bot_records[i].team = (u8)(i % 3);
    }
    for (int tick = 0; tick < hz; ++tick) {
        Bot_PoisonStack(fill);
        const int moved = Graphu64_NextRandom() % BOT_SEATS;
        Bot_SetPosition(moved, (f32)(Graphu64_NextRandom() % 1200),
                        (f32)(Graphu64_NextRandom() % 1200));
        bot_players[moved].actor.yaw = (f32)(Graphu64_NextRandom() % 628) / 100.0f - 3.14f;
        bot_players[moved].health = Graphu64_NextRandom() % 5 ? BOT_ALIVE : 0;
        bot_players[moved].fxFlags = Graphu64_NextRandom() % 7 ? 0 : FLAG_CLOAKED;
        const int bot = tick % BOT_SEATS;
        bot_brains[bot].lastAttacker = &bot_players[moved];
        bot_brains[bot].attackedTimer = 440 + Graphu64_NextRandom() % 60;
        Nav_CollectEnemyTargets(&bot_brains[bot]);
        Target_UpdateTargetSelection(&bot_brains[bot]);
        Bot_DigestBrain(&digest, bot);
    }
    return digest;
}

int main(void) {
    static const int fills[] = {BOT_FILL_A, BOT_FILL_B};
    for (int i = 0; i < 2; ++i) {
        test_candidates(fills[i]);
        test_scores(fills[i]);
        test_difficulty(fills[i]);
        test_line_of_sight(fills[i]);
    }
    Bot_Matrix("bot_det_targeting", skirmish);
    return 0;
}

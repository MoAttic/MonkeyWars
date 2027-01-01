/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How a bot moves in a fight and whom it fights: it strafes both ways, stops short of a drop, keeps
 * its distance, changes range states, breaks off when hurt, and drops a target that dies, hides,
 * joins its team or gets out of reach. The picture buffer in use changes none of it. */
#include "AI/NAV/MANEUVER.H"
#include "COMMON/ACTORREC.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "GAME/ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR.H"
#include "com_rng.h"
#include "fixture.h"

extern s32 g_lightingBufferIndex;
extern void Nav_UpdateRangedCombat(SharedPlayer *actor);
extern void Nav_UpdateCloseCombat(SharedPlayer *actor);
extern void Nav_UpdateVisiblePursuit(SharedPlayer *actor);
extern void Nav_UpdatePursuitStrafe(SharedPlayer *actor);
extern s32 Nav_SelectPlayerState(AiController *brain);
extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Target_UpdateTargetSelection(void *brain);
extern s32 UpdateCloseAttack(void *brain);

/** Bot 0 looks along negative z at bot 1, which it sees. */
static void duel(int fill, int difficulty, f32 distance) {
    Bots_Init(2, fill, 21, difficulty);
    Bots_Place(1, 0.0f, -distance);
    Bots_Engage(0, 1);
    g_brain[0]->frames = 1;
    g_brain[0]->visible = 1;
    g_brain[0]->timer = 100;
    g_brain[0]->jumpTimer = 100;
    g_brain[0]->distance2E0 = 500000;
}

static void test_strafe(void) {
    static const f32 speed[] = {0.27f, 0.3f, 0.33f};
    for (int tier = EASY; tier <= HARD; ++tier) {
        for (int pattern = 0; pattern <= 2; ++pattern) {
            const f32 expected = pattern == 0 ? -speed[tier] : pattern == 1 ? speed[tier] : 0.0f;
            duel(0xA5, tier, 1000.0f);
            g_brain[0]->pattern = pattern;
            Nav_UpdateRangedCombat(g_bot[0]);
            Test_Check(fabsf(g_bot[0]->strafe - expected) < 1e-5f, "the pattern sets the strafe");
        }
    }
    duel(0xA5, MEDIUM, 1000.0f);
    g_bots.clearance = 50.0f;
    g_brain[0]->pattern = 1;
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_bot[0]->strafe == 0.0f && g_bot[0]->liftInput == 0.0f && g_brain[0]->pattern == 2,
               "a drop beside and ahead stops the bot");

    duel(0x5A, MEDIUM, 1000.0f);
    int left = 0, right = 0, since = 0, rerolls = 0;
    g_brain[0]->timer = 1;
    for (int frame = 0; frame < 600; ++frame, ++since) {
        const bool reroll = g_brain[0]->timer <= 1;
        Nav_UpdateRangedCombat(g_bot[0]);
        if (reroll) {
            Test_Check(rerolls == 0 || (since >= 12 && since <= 15),
                       "a pattern lasts 12 to 15 frames");
            Test_Check(g_brain[0]->distance2E0 >= 360000 && g_brain[0]->distance2E0 < 610000,
                       "the chase distance is redrawn in range");
            since = 0;
            ++rerolls;
        }
        left += g_bot[0]->strafe < 0.0f;
        right += g_bot[0]->strafe > 0.0f;
    }
    Test_Check(left > 100 && right > 100, "the bot dodges to both sides");
}

/** Even and odd seats measure the ground on steps of the match in turn. The buffer the picture is
 * built in flips with every frame since boot, also in the menu, so it may not name the turn. */
static void test_probe_turns(void) {
    for (s32 buffer = 0; buffer < 2; ++buffer) {
        duel(0xA5, MEDIUM, 1000.0f);
        g_lightingBufferIndex = buffer;
        for (int step = 0; step < 8; ++step) {
            for (int bot = 0; bot < 2; ++bot) {
                for (int sector = 0; sector < 8; ++sector)
                    g_brain[bot]->clearance[sector] = 0.0f;
                const bool measured = Nav_HasRoomToward(g_brain[bot], 0.0f) != 0;
                Test_Check(measured == ((bot + step) % 2 == 0), "the turn follows the step of the match");
            }
            Com_RngSharedAdvance();
            g_lightingBufferIndex = 1 - g_lightingBufferIndex;
        }
    }
    g_lightingBufferIndex = 0;
}

static void test_range(void) {
    duel(0xA5, MEDIUM, 1000.0f);
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_bot[0]->liftInput == 1.0f, "a distant bot closes in");
    duel(0xA5, MEDIUM, 500.0f);
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_bot[0]->liftInput == -1.0f, "a crowded bot backs off");

    duel(0x5A, MEDIUM, 700.0f);
    Nav_UpdateCloseCombat(g_bot[0]);
    Test_Check(g_brain[0]->state == 6 && g_brain[0]->combat == 5,
               "close combat lets a far target go");
    duel(0x5A, MEDIUM, 500.0f);
    Nav_UpdateVisiblePursuit(g_bot[0]);
    Test_Check(g_brain[0]->state == 7 && g_brain[0]->combat == 13,
               "pursuit turns into close combat");
    duel(0x5A, MEDIUM, 500.0f);
    Nav_UpdatePursuitStrafe(g_bot[0]);
    Test_Check(g_brain[0]->state == 7 && g_brain[0]->combat == 3, "so does the close attack");
    duel(0x5A, MEDIUM, 900.0f);
    g_bot[0]->actor.motionState = 0x1000;
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_brain[0]->state == 12, "a bot alone on the other layer leaves it");
}

static void test_lost_sight(void) {
    duel(0xA5, MEDIUM, 1000.0f);
    g_bots.lineOfSightBlocked = 1;
    for (int frame = 1; frame < 4; ++frame)
        Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_brain[0]->visible == 1 && g_bots.sweeps == 0,
               "sight is checked every fourth frame");
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_brain[0]->visible == 0 && g_bots.steeredAlongRoute == 1,
               "a hidden target is walked to by the route");

    duel(0xA5, MEDIUM, 1000.0f);
    g_bots.lineOfSightBlocked = 1;
    g_brain[0]->frames = 0;
    Nav_UpdateVisiblePursuit(g_bot[0]);
    Test_Check(g_brain[0]->target == nullptr && g_brain[0]->state == 2,
               "pursuit gives up and roams");
}

static void test_attack_weights(void) {
    static const int behaviour[] = {5, 4, 3};
    int counts[3] = {0};
    duel(0xA5, MEDIUM, 1000.0f);
    WeightSource *weights = (WeightSource *)&g_definition[0];
    weights->first = 1.0f;
    weights->second = 1.0f;
    weights->third = 2.0f;
    for (int i = 0; i < 4000; ++i) {
        g_brain[0]->state = 1;
        UpdateCloseAttack(g_brain[0]);
        for (int k = 0; k < 3; ++k)
            counts[k] += g_brain[0]->state == behaviour[k];
    }
    Test_Check(counts[0] + counts[1] + counts[2] == 4000 && counts[0] > 850 && counts[0] < 1150 &&
                   counts[1] > 850 && counts[1] < 1150 && counts[2] > 1850 && counts[2] < 2150,
               "the character's weights pick the attack");
    int changes = 0;
    for (int i = 0; i < 4000; ++i) {
        g_brain[0]->state = 4;
        UpdateCloseAttack(g_brain[0]);
        changes += g_brain[0]->state != 4;
    }
    Test_Check(changes > 600 && changes < 900, "a running attack is rarely reconsidered");
}

/** The state a fighting bot takes at a share of its health. */
static int state_at(int difficulty, int health) {
    duel(0x5A, difficulty, 1000.0f);
    g_brain[0]->state = 1;
    g_bot[0]->health = health * HEALTH_UNIT;
    Nav_SelectPlayerState(g_brain[0]);
    return g_brain[0]->state;
}

static void test_retreat(void) {
    /* Half aggression breaks off under 44, 40 and 36 percent health from easy to hard. */
    Test_Check(state_at(EASY, 46) == 1 && state_at(EASY, 42) == 8, "easy retreats early");
    Test_Check(state_at(MEDIUM, 42) == 1 && state_at(MEDIUM, 38) == 8, "medium retreats later");
    Test_Check(state_at(HARD, 38) == 1 && state_at(HARD, 30) == 8, "hard holds on longest");
    Test_Check(g_brain[0]->routeState == 1, "a hurt bot looks for health");
    g_bot[0]->health = 90 * HEALTH_UNIT;
    Nav_SelectPlayerState(g_brain[0]);
    Test_Check(g_brain[0]->state == 2, "a healed bot returns to roaming");

    duel(0x5A, MEDIUM, 1000.0f);
    g_brain[0]->state = 1;
    g_bots.weaponAmmo = 5;
    Nav_SelectPlayerState(g_brain[0]);
    Test_Check(g_brain[0]->state == 8 && g_brain[0]->routeState == 6, "a dry bot looks for ammo");
}

/** Refreshes what bot 0 sees and whom it fights. */
static int look(void) {
    Nav_CollectEnemyTargets(g_brain[0]);
    Target_UpdateTargetSelection(g_brain[0]);
    if (g_brain[0]->target == nullptr)
        return -1;
    return g_brain[0]->target == g_bot[1] ? 1 : 2;
}

static int sees(int difficulty, f32 x, f32 z) {
    Bots_Init(2, 0xA5, 31, difficulty);
    Bots_Place(1, x, z);
    return look() == 1;
}

static void test_view(void) {
    Test_Check(!sees(EASY, 0, -1450) && sees(MEDIUM, 0, -1450) && sees(HARD, 0, -1450),
               "a better tier notices further ahead");
    Test_Check(!sees(MEDIUM, 0, -1600) && sees(HARD, 0, -1600), "hard notices furthest");
    Test_Check(sees(MEDIUM, 900, 0) && !sees(MEDIUM, 1000, 0), "the side view is shorter");
    Test_Check(sees(MEDIUM, 0, 500) && !sees(MEDIUM, 0, 600), "behind is shortest");

    Bots_Init(2, 0xA5, 31, MEDIUM);
    Bots_Place(1, 0, 600);
    g_brain[0]->lastAttacker = g_bot[1];
    g_brain[0]->attackedSeconds = 1.0f / 30.0f;
    Test_Check(look() == 1, "a fresh hit turns the bot on its attacker");
    g_brain[0]->target = nullptr;
    g_brain[0]->attackedSeconds = 0.0f;
    Test_Check(look() == -1, "an old hit is forgotten");
}

/** A bot notices, chases and keeps sight of a target only as far as that target can see. */
static void test_sight_limit(void) {
    static GameplayCamera view;
    Bots_Init(2, 0xA5, 31, MEDIUM);
    Bots_Place(1, 0, -1200);
    g_bots.farPlane = 1300.0f;
    Test_Check(look() == 1, "a target inside the far plane is noticed");
    g_brain[0]->target = nullptr;
    g_bots.farPlane = 1100.0f;
    Test_Check(look() == -1, "one past the far plane is not");
    g_bots.farPlane = 1300.0f;
    g_bots.fogRange = 1100.0f;
    Test_Check(look() == -1, "nor one the fog hides");
    view.farPlane = 5000.0f;
    g_bots.fogRange = 0.0f;
    g_bots.farPlane = 1100.0f;
    g_bot[1]->view = &view;
    Test_Check(look() == 1, "the view of a player counts and not its region");

    duel(0xA5, MEDIUM, 1000.0f);
    g_bots.farPlane = 900.0f;
    g_brain[0]->frames = 0;
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_brain[0]->visible == 0 && g_bots.sweeps == 0 && g_bots.steeredAlongRoute == 1,
               "a bot past the far plane walks closer and does not shoot");
    Test_Check(g_brain[0]->fireRequested == 0 && g_brain[0]->actionFlagFrames == 0, "its weapon rests");
    g_bots.farPlane = 1100.0f;
    g_brain[0]->frames = 0;
    Nav_UpdateRangedCombat(g_bot[0]);
    Test_Check(g_brain[0]->visible == 1 && g_bots.sweeps == 1, "it sees the target again inside it");
}

static void test_target_changes(void) {
    Bots_Init(3, 0x5A, 32, MEDIUM);
    Bots_Place(1, 0, -800);
    Bots_Place(2, 0, -400);
    Test_Check(look() == 2, "the nearer enemy is picked");
    g_bot[2]->actor.position0.x = 25.0f;
    look();
    Test_Check(g_brain[0]->targetPosition.x == 25.0f,
               "the aim is where the target is now, with no lead");
    g_bot[2]->health = 0;
    Test_Check(look() == 1, "a dead target is replaced");
    g_bot[1]->fxFlags = 0x20;
    Test_Check(look() == -1, "a hidden target is dropped");
    g_bot[1]->fxFlags = 0;
    Test_Check(look() == 1, "it is found again");
    g_gameSettings.counters.teams = 1;
    g_bot[1]->record->rank = g_bot[0]->record->rank;
    Test_Check(look() == -1, "a team mate is no target");

    Bots_Init(2, 0x5A, 32, MEDIUM);
    Bots_Place(1, 0, -3000);
    Bots_Engage(0, 1);
    g_brain[0]->state = 1;
    Test_Check(look() == 1, "a chase goes on within reach");
    Bots_Place(1, 0, -3100);
    g_brain[0]->state = 1;
    Test_Check(look() == -1, "a target out of reach is dropped");
}

int main(void) {
    test_probe_turns();
    test_strafe();
    test_range();
    test_lost_sight();
    test_attack_weights();
    test_retreat();
    test_view();
    test_sight_limit();
    test_target_changes();
    puts("bot_ai_maneuvers: ok");
    return 0;
}

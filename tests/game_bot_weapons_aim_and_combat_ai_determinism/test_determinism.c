/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A fight of computer players repeats bit for bit from one seed, whatever the memory held before,
 * at odd tick rates and after a respawn. Another seed, rate, tier, player count or update order
 * gives another fight. */
#include "fixture.h"

#include "com_rng.h"

extern void Scaled_InitPlayerState(int *state, void *player);
extern void Scaled_UpdateTargetPitch(AiController *brain);
extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Target_UpdateTargetSelection(void *brain);
extern int Nav_SelectWeaponFromFirstAmmoGroup(void *brain);
extern void Nav_UpdateRangedCombat(SharedPlayer *actor);
extern AiConfig g_actorBehaviorActionConfigs[];

static WeaponRecord records[WEAPONS];
static s16 bullets[4] = {BULLETS, 200, 0, 1};

typedef struct Match {
    int hz, bots, difficulty, reversed, respawned;
    uint64_t seed;
} Match;

typedef struct Outcome {
    uint64_t digest;
    int shots;
} Outcome;

static void arm(const Match *match) {
    memset(g_actorBehaviorActionConfigs, 0, WEAPONS * sizeof(AiConfig));
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        records[weapon].classes.weaponClass = bullets;
        g_weaponInfoByType[weapon] = &records[weapon];
        g_actorBehaviorActionConfigs[weapon] = (AiConfig){.primaryDelayBase = 4,
                                                          .primaryDelaySpread = 9,
                                                          .primaryDurationBase = 2,
                                                          .primaryDurationSpread = 5,
                                                          .alternateCountdownBase = 20,
                                                          .alternateCountdownSpread = 30,
                                                          .pulseChancePercent = 40};
    }
    for (int i = 0; i < match->bots; ++i) {
        for (int k = 0; k < 3; ++k) {
            g_definition[i].model.slots[k] = FIRST_GUN + 1 + k;
            g_definition[i].selection.ammoGroups[0][k] = 1;
        }
        g_bot[i]->ammo[BULLETS] = 100;
    }
}

/** Puts every player back at its start, as a new round does. */
static void line_up(int bots) {
    for (int i = 0; i < bots; ++i) {
        SharedPlayer *bot = g_bot[i];
        Bots_Place(i, i % 2 ? 250.0f : -250.0f, i / 2 % 2 ? 250.0f : -250.0f);
        bot->actor.yaw = 0.0f;
        bot->strafe = bot->liftInput = bot->stick = bot->pitchInput = 0.0f;
        bot->actionFlags = bot->inputFlags = 0;
        bot->selectedWeapon = bot->requestedWeapon = 0;
    }
}

/** One tick of one bot: it looks, aims, fights and moves by what it asked for. */
static int act(int i, int tick, f32 seconds) {
    SharedPlayer *bot = g_bot[i];
    AiController *brain = g_brain[i];
    Nav_CollectEnemyTargets(brain);
    Target_UpdateTargetSelection(brain);
    if (tick % 16 == 0) {
        Nav_SelectWeaponFromFirstAmmoGroup(brain);
        bot->selectedWeapon = bot->requestedWeapon;
    }
    Scaled_UpdateTargetPitch(brain);
    if (brain->target == nullptr) {
        bot->actor.yaw += 2.0f * seconds;
        return 0;
    }
    Nav_UpdateRangedCombat(bot);
    bot->actor.yaw += bot->stick * 3.0f * seconds;
    const f32 sine = sinf(bot->actor.yaw), cosine = cosf(bot->actor.yaw);
    bot->actor.position0.x += (-sine * bot->liftInput + cosine * bot->strafe) * 300.0f * seconds;
    bot->actor.position0.z += (-cosine * bot->liftInput - sine * bot->strafe) * 300.0f * seconds;
    const int fired = brain->fireRequested;
    brain->fireRequested = 0;
    return fired;
}

/** Runs two seconds of a fight and digests every decision of every tick. */
static Outcome fight(Match match, int fill) {
    Outcome outcome = {BOTS_DIGEST_START, 0};
    const f32 seconds = 1.0f / (f32)match.hz;

    Bots_Init(match.bots, fill, match.seed, match.difficulty);
    arm(&match);
    line_up(match.bots);
    if (match.respawned) {
        for (int tick = 0; tick < match.hz; ++tick)
            for (int i = 0; i < match.bots; ++i)
                act(i, tick, seconds);
        for (int i = 0; i < match.bots; ++i)
            Scaled_InitPlayerState((int *)g_brain[i], g_bot[i]);
        line_up(match.bots);
        Com_RngReseed(match.seed);
    }
    for (int tick = 0; tick < match.hz * 2; ++tick) {
        Bots_ScrubStack(fill);
        for (int k = 0; k < match.bots; ++k) {
            const int i = match.reversed ? match.bots - 1 - k : k;
            outcome.shots += act(i, tick, seconds);
            outcome.digest = Bots_Digest(outcome.digest, i);
            g_bot[i]->actionFlags = g_bot[i]->inputFlags = 0;
        }
    }
    return outcome;
}

/** A fight gives the same digest over both memory fills, and after a respawn. */
static uint64_t repeats(Match match) {
    const Outcome first = fight(match, 0xA5);
    const Outcome second = fight(match, 0x5A);
    Test_Check(first.shots > 0, "the bots fight");
    Test_Check(first.digest == second.digest && first.shots == second.shots,
               "poisoned memory changes nothing");
    match.respawned = 1;
    Test_Check(fight(match, 0xA5).digest == first.digest,
               "a respawned brain fights like a new one");
    return first.digest;
}

int main(void) {
    static const int rates[] = {37, 60, 144, 984};
    uint64_t digests[16];
    size_t count = 0;

    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i)
        digests[count++] =
            repeats((Match){.hz = rates[i], .bots = 2, .difficulty = MEDIUM, .seed = 7});

    const Match base = {.hz = 60, .bots = 2, .difficulty = MEDIUM, .seed = 7};
    Match match = base;
    match.seed = 8;
    digests[count++] = repeats(match);
    match = base;
    match.difficulty = EASY;
    digests[count++] = repeats(match);
    match.difficulty = HARD;
    digests[count++] = repeats(match);
    match = base;
    match.bots = BOTS;
    digests[count++] = repeats(match);
    match.reversed = 1;
    digests[count++] = repeats(match);

    for (size_t a = 0; a < count; ++a)
        for (size_t b = a + 1; b < count; ++b)
            Test_Check(digests[a] != digests[b], "distinct inputs give distinct fights");
    puts("bot_ai_determinism: ok");
    return 0;
}

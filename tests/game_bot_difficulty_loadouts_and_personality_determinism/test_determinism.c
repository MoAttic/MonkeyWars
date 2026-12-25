/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The same seed gives the same match, demo and bot aim whatever the memory held before, at every
 * tick rate. Another seed, human count, skill or tick rate gives another. */
#include "support.h"

#include "COMMON/SHAREDCALLBACK5.H"

extern f32 Scaled_UpdateDifficultyAimJitter(void *controller);

static const uint64_t seeds[] = {1, 2, 77, 0xDEADBEEF};
static const int rates[] = {37, 60, 144, 984};
enum {
    SEED_COUNT = sizeof seeds / sizeof seeds[0],
    RATE_COUNT = sizeof rates / sizeof rates[0],
    VARIANTS = 3,
    RUNS = SEED_COUNT * RATE_COUNT + VARIANTS
};

/* One second of aim updates for every seated bot at a tick rate. */
static uint64_t run_bots(uint64_t digest, int rate, int fill) {
    static SharedPlayer players[SEATS];
    static AiController brains[SEATS];
    memset(players, fill, sizeof players);
    memset(brains, fill, sizeof brains);
    for (int i = 0; i < SEATS; ++i) {
        players[i].record = &g_gameSettings.playerSettings[i];
        brains[i].player = &players[i];
        brains[i].aim = 0.0f;
    }
    for (int tick = 0; tick < rate; ++tick) {
        for (int i = 0; i < SEATS; ++i) {
            if (g_gameSettings.playerSettings[i].enabled == 1 &&
                g_gameSettings.playerSettings[i].locked) {
                const f32 aim = Scaled_UpdateDifficultyAimJitter(&brains[i]);
                digest = Fixture_Hash(digest, &aim, sizeof aim);
            }
        }
    }
    return digest;
}

typedef struct Inputs {
    uint64_t seed;
    int rate;
    int humans;
    int skill;
} Inputs;

static uint64_t run(const Inputs *inputs, int fill) {
    const int rate = inputs->rate;
    uint64_t digest = UINT64_C(0xcbf29ce484222325);
    Fixture_Poison(fill);
    Com_RngReseed(inputs->seed);
    CL_QuickMatchSetup setup = Fixture_Draw(inputs->seed, inputs->skill);
    Fixture_Seat(inputs->humans, &setup);
    Fixture_CheckMatch(inputs->humans);
    digest = Fixture_Hash(digest, setup.characters, sizeof setup.characters);
    digest = Fixture_Hash(digest, &setup.kind, sizeof setup.kind);
    digest = Fixture_Hash(digest, &setup.arena, sizeof setup.arena);
    digest = Fixture_HashSeats(digest);
    digest = run_bots(digest, rate, fill);
    Random_SetupRandomTeams();
    digest = Fixture_HashSeats(digest);
    return run_bots(digest, rate, fill);
}

static uint64_t poisoned(Inputs inputs) {
    const uint64_t first = run(&inputs, 0xA5);
    Test_Check(run(&inputs, 0x5A) == first, "both memory fills give one digest");
    return first;
}

int main(void) {
    uint64_t digests[RUNS];
    int count = 0;
    for (int s = 0; s < SEED_COUNT; ++s) {
        for (int r = 0; r < RATE_COUNT; ++r) {
            digests[count++] = poisoned((Inputs){seeds[s], rates[r], 1, 2});
        }
    }
    digests[count++] = poisoned((Inputs){seeds[0], rates[0], 2, 2});
    digests[count++] = poisoned((Inputs){seeds[0], rates[0], 3, 2});
    digests[count++] = poisoned((Inputs){seeds[0], rates[0], 1, 4});
    for (int i = 0; i < count; ++i) {
        for (int j = i + 1; j < count; ++j) {
            Test_Check(digests[i] != digests[j], "different inputs give different digests");
        }
    }
    return 0;
}

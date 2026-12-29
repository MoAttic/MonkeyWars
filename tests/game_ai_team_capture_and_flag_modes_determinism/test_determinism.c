/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A flag match and a Frag Tag match run twice over storage filled with 0xA5 and with 0x5A, at four
 * tick rates. The two runs leave the same bytes. Another seed or rate leaves others. */
#include "test_world.h"

extern void Cteamselect_UpdateTeamWheel(TeamMenu *menu, SharedPlayer *player, void *unused);
extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Nav_SelectPlayerState(AiController *brain);
extern float g_frameElapsedTime;
extern s32 g_ctfWaitingPlayerFlag;

/** Leaves the fill byte in the stack the next calls use. */
static __attribute__((noinline)) void fill_stack(uint8_t fill) {
    volatile uint8_t bytes[4096];
    for (size_t i = 0; i < sizeof bytes; ++i) {
        bytes[i] = fill;
    }
}

static uint64_t hash_state(uint64_t hash) {
    hash = World_Hash(hash, World_Rules(), sizeof(CGameStatus));
    for (int i = 0; i < SEATS; ++i) {
        hash = World_Hash(hash, World_Record(i), sizeof(Shared_PlayerSettingsRecord));
        const bool hunted = G_IsHunted(World_Record(i));
        hash = World_Hash(hash, &hunted, sizeof hunted);
        hash = World_Hash(hash, &g_w.players[i].health, sizeof g_w.players[i].health);
        hash = World_Hash(hash, &g_w.brains[i].state, sizeof g_w.brains[i].state);
    }
    return World_Hash(hash, &g_ctfWaitingPlayerFlag, sizeof g_ctfWaitingPlayerFlag);
}

/** Lets every bot look at its enemies and choose a goal. */
static uint64_t think(uint64_t hash) {
    for (int i = 0; i < SEATS; ++i) {
        AiController *brain = &g_w.brains[i];
        (void)Nav_CollectEnemyTargets(brain);
        brain->state = 2;
        (void)Nav_SelectPlayerState(brain);
        hash = World_Hash(hash, &brain->candidateCount, sizeof brain->candidateCount);
        for (int c = 0; c < brain->candidateCount; ++c) {
            const int seat = (int)((SharedPlayer *)brain->candidates[c] - g_w.players);
            hash = World_Hash(hash, &seat, sizeof seat);
            hash = World_Hash(hash, &brain->candidateDistances[c],
                              sizeof brain->candidateDistances[c]);
            hash =
                World_Hash(hash, &brain->candidateAccepted[c], sizeof brain->candidateAccepted[c]);
        }
    }
    return hash;
}

/** What one run is made of. */
typedef struct Run {
    uint8_t fill;
    int rate;
    uint32_t seed;
} Run;

static uint64_t pick_teams(uint64_t hash, const Run *run_of) {
    for (int i = 0; i < SEATS; ++i) {
        TeamMenu *menu = &g_w.menus[i];
        int frames = 0;
        /* The seats take turns on two of the four teams, the seed says which two. */
        g_stick_slot = (int)(((uint32_t)i + run_of->seed) % 2u + 2u * (run_of->seed / 2u % 2u));
        g_w.pads[i].buttons = 0x8000;
        do {
            fill_stack(run_of->fill);
            g_frameElapsedTime = 15.0f / (float)run_of->rate;
            Cteamselect_UpdateTeamWheel(menu, &g_w.players[i], NULL);
            Test_Check(++frames < 10000, "the team wheel closes");
        } while (menu->state != 0);
        hash = World_Hash(hash, &frames, sizeof frames);
        hash = World_Hash(hash, &menu->cursor, sizeof menu->cursor);
        hash = World_Hash(hash, &menu->spin, sizeof menu->spin);
        for (int s = 0; s < 4; ++s) {
            hash = World_Hash(hash, &menu->slots[s].team, sizeof menu->slots[s].team);
            hash = World_Hash(hash, &menu->slots[s].scale, sizeof menu->slots[s].scale);
            hash = World_Hash(hash, &menu->slots[s].angle, sizeof menu->slots[s].angle);
        }
    }
    return hash;
}

static uint64_t run(uint8_t fill, int rate, uint32_t seed) {
    const float frame_time = 15.0f / (float)rate;
    const int carrier = (int)(seed % SEATS);
    const int second = (carrier + 1) % SEATS;
    uint64_t hash = 14695981039346656037u;

    World_Boot(fill, MODE_FLAG, seed);
    hash = pick_teams(hash, &(Run){.fill = fill, .rate = rate, .seed = seed});
    CGameStatus *rules = World_Rules();
    rules->timeLimit = 30.0f;
    int frame = 0;
    for (; rules->elapsed == 0; ++frame) {
        Test_Check(frame <= 3 * rate, "the flag match ends on its clock");
        fill_stack(fill);
        if (frame == rate / 4) {
            World_ClaimFlag(carrier, 1);
            hash = think(hash);
        } else if (frame == rate / 2) {
            World_TouchBase((u16)(1619 + seed % 4), carrier, (float)(seed % 100));
            hash = think(hash);
        } else if (frame == 3 * rate / 4) {
            World_ClaimFlag(second, 1);
        } else if (frame == rate) {
            World_Kill(second);
            World_SpawnFlag();
            hash = think(hash);
        }
        World_Tick(frame_time);
        hash = World_Hash(hash, &rules->timeLimit, sizeof rules->timeLimit);
    }
    hash = World_Hash(hash, &frame, sizeof frame);
    hash = hash_state(hash);
    hash = World_EventDigest(hash);

    World_Boot(fill, MODE_TAG, seed);
    rules = World_Rules();
    int it = -1;
    for (frame = 0; frame < 700; ++frame) {
        fill_stack(fill);
        if (rules->m_FragTagMode == 7 && it < 0) {
            it = World_OnlyIt();
            World_Retaliate(it, 1);
            hash = think(hash);
        }
        World_Tick(frame_time);
        hash = World_Hash(hash, &rules->m_FragTagMode, sizeof rules->m_FragTagMode);
    }
    Test_Check(it >= 0 && rules->m_FragTagMode == 7,
               "the tag match picks a player and turns the tag round once");
    hash = hash_state(hash);
    return World_EventDigest(hash);
}

void Test_Determinism(void) {
    static const int rates[] = {37, 60, 144, 984};
    static const uint32_t seeds[] = {1, 2, 7};
    enum { RATES = sizeof rates / sizeof rates[0], SEEDS = sizeof seeds / sizeof seeds[0] };
    uint64_t digests[RATES * SEEDS];
    for (int r = 0; r < RATES; ++r) {
        for (int s = 0; s < SEEDS; ++s) {
            const uint64_t first = run(0xA5, rates[r], seeds[s]);
            const uint64_t again = run(0x5A, rates[r], seeds[s]);
            Test_Check(first == again, "the fill byte of the storage does not reach the result");
            digests[r * SEEDS + s] = first;
        }
    }
    for (int i = 0; i < RATES * SEEDS; ++i) {
        for (int j = i + 1; j < RATES * SEEDS; ++j) {
            Test_Check(digests[i] != digests[j], "another seed or tick rate gives another result");
        }
    }
}

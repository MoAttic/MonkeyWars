/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A flag match and a Frag Tag match run twice over storage filled with 0xA5 and with 0x5A, at four
 * tick rates. The two runs leave the same bytes. Another seed or rate leaves others. */
#include <string.h>

#include "test_world.h"

extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Nav_SelectPlayerState(AiController *brain);
extern s32 g_ctfWaitingPlayerFlag;

/** Leaves the fill byte in the stack the next calls use. */
static __attribute__((noinline)) void fill_stack(uint8_t fill) {
    uint8_t bytes[4096];
    memset(bytes, fill, sizeof bytes);
    __asm__ volatile("" : : "r"(bytes) : "memory"); /* the fill stays though nothing reads it here */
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

/** Puts the seats in turn on two of the four teams, and the seed says which two. */
static void pick_teams(uint32_t seed) {
    const uint32_t pair = 2u * (seed / 2u % 2u);
    World_Teams((u8)(seed % 2u + pair), (u8)((1u + seed) % 2u + pair), (u8)(seed % 2u + pair), (u8)((1u + seed) % 2u + pair));
}

static uint64_t run(uint8_t fill, int rate, uint32_t seed) {
    const float frame_time = 15.0f / (float)rate;
    const int carrier = (int)(seed % SEATS);
    const int second = (carrier + 1) % SEATS;
    uint64_t hash = 14695981039346656037u;

    World_Boot(fill, MODE_FLAG, seed);
    pick_teams(seed);
    CGameStatus *rules = World_Rules();
    rules->timeLimit = 18.0f; /* the clock passes 15 at frame == rate, where the last event falls */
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
    bool turning = false;
    /* The match is over once the tag has left play and come back to it. */
    for (frame = 0; frame < 700 && !(turning && rules->m_FragTagMode == 7); ++frame) {
        fill_stack(fill);
        if (rules->m_FragTagMode == 7 && it < 0) {
            it = World_OnlyIt();
            World_Retaliate(it, 1);
            hash = think(hash);
        }
        World_Tick(frame_time);
        turning = turning || (it >= 0 && rules->m_FragTagMode != 7);
        hash = World_Hash(hash, &rules->m_FragTagMode, sizeof rules->m_FragTagMode);
    }
    Test_Check(it >= 0 && rules->m_FragTagMode == 7,
               "the tag match picks a player and turns the tag round once");
    hash = hash_state(hash);
    return World_EventDigest(hash);
}

void Test_Determinism(void) {
    /* Every seed at the lowest rate, which has the fewest frames, and one seed at each other rate. */
    static const struct {
        int rate;
        uint32_t seed;
    } cases[] = {{37, 1}, {37, 2}, {37, 7}, {60, 1}, {144, 1}, {984, 1}};
    enum { CASES = sizeof cases / sizeof cases[0] };
    uint64_t digests[CASES];
    for (int i = 0; i < CASES; ++i) {
        const uint64_t first = run(0xA5, cases[i].rate, cases[i].seed);
        const uint64_t again = run(0x5A, cases[i].rate, cases[i].seed);
        Test_Check(first == again, "the fill byte of the storage does not reach the result");
        digests[i] = first;
    }
    for (int i = 0; i < CASES; ++i) {
        for (int j = i + 1; j < CASES; ++j) {
            Test_Check(digests[i] != digests[j], "another seed or tick rate gives another result");
        }
    }
}

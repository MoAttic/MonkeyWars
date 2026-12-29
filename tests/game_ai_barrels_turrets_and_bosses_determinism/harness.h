/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the three determinism tests share: the digest, the memory fills, the recorded outside calls
 * and the matrix of rates and fills that each scenario runs over. */
#ifndef AI_DETERMINISM_HARNESS_H
#define AI_DETERMINISM_HARNESS_H
#include <stddef.h>
#include <stdint.h>

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

/* The two fills a fresh run starts from. */
enum { FILL_FIRST = 0xA5, FILL_SECOND = 0x5A };

/* The frame time unit of the game is one frame at 60 Hz. */
#define TICK_UNITS(hz) (60.0f / (f32)(hz))

/* The calls the units make outside the AI, each counted and folded into the digest. */
typedef enum Call {
    CALL_STATE_BIT,
    CALL_LINKS,
    CALL_EVENT,
    CALL_SOUND,
    CALL_SOUND_STOP,
    CALL_EFFECT,
    CALL_RECYCLE,
    CALL_RELEASE,
    CALL_GRAPH_SOUND,
    CALL_MESSAGE,
    CALL_GOAL,
    CALL_COUNT
} Call;

typedef struct Outside {
    uint64_t digest;
    int calls[CALL_COUNT];
    uint32_t lastCue; /* the cue of the last sound */
    /* The fixtures a call names by index, so no address enters the digest. */
    const void *known[16];
    int knownCount;
    /* What the game would answer. */
    int stateBit;
    int sightBlocked;
    LevelActor *sightBlocker;
    SharedPlayer *transientPlayer;
    /* Called for every link dispatch, so a test can pass a blast on to the next device. */
    void (*onLinks)(LevelActor *source, int mask);
} Outside;

extern Outside g_outside;

/* Starts a fresh run: the globals the units read, the recorded calls and the digest. */
void Run_Reset(void);
/* Fills the stack below the caller, so a local a unit reads before it writes differs between the
 * two fills. */
void Run_ScrubStack(int fill);
void Run_Know(const void *fixture);

void Digest_Bytes(const void *data, size_t size);
void Digest_Int(int64_t value);
void Digest_Float(f32 value);
/* The fields of the behavior record that the state machines write. */
void Digest_Behavior(const struct Dest *behavior);

typedef uint64_t Scenario(int hz, int variant, int fill);

/* Runs a scenario at every rate and variant from both fills: the fills agree, every rate and
 * variant differs. */
void Matrix_Check(const char *name, Scenario *scenario, int variants);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A clip that reaches its end says so, and the state it belongs to counts the pass. A weapon waits for that count before it
 * leaves its raise state, so without it no bot ever fires. A clip that holds its last frame also comes to rest. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "GAME/SOUNDINFO.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "test_check.h"
#include "test_matrix.h"

#include <stddef.h>
#include <string.h>

extern f32 g_frameElapsedTime;
extern f32 g_rootMotionFrameAdvanceScale;
extern void Gastate_AdvanceRootMotion(Anim *track, CVector3 *moved, f32 *turned, LevelActor *actor, f32 frameStep);
extern f32 Actor_UpdateActorStateAnimation(LevelActor *actor, Dest *state, f32 frameStep);

enum { FRAMES = 4, LAST = FRAMES - 1, NO_LOOP = 0xFFFF };

/** One clip as the cartridge packs it: a count, the section offsets and the end, then the sections. */
static struct {
    u32 table[8];
    struct { char header[8]; s16 keys[FRAMES]; } angles;
    struct { s32 reserved[2]; s16 position, rotation; } keys;
    struct { s32 stride, count; CVector3 root; } still;
    struct { u32 table[3]; RootClip clip; } motion;
    struct { s32 reserved, count; } events;
    struct { u32 table[3]; AnimTrack track; } tracks;
} pack;
static void *resident = &pack;
static LevelActor weapon;
static StateEntry raise;

/** Puts a weapon at the start of a clip it plays from its raise state, one clip frame for each step. */
static void reset(u16 loopStart)
{
    memset(&pack, 0, sizeof pack);
    memset(&weapon, 0, sizeof weapon);
    memset(&raise, 0, sizeof raise);
    memset(&g_world, 0, sizeof g_world);
    const u32 table[8] = {6, offsetof(typeof(pack), angles), offsetof(typeof(pack), keys), offsetof(typeof(pack), still),
        offsetof(typeof(pack), motion), offsetof(typeof(pack), events), offsetof(typeof(pack), tracks), sizeof pack};
    memcpy(pack.table, table, sizeof table);
    pack.motion.table[0] = pack.tracks.table[0] = 1;
    pack.motion.table[1] = pack.tracks.table[1] = sizeof pack.motion.table;
    pack.motion.table[2] = sizeof pack.motion;
    pack.tracks.table[2] = sizeof pack.tracks;
    pack.keys.position = pack.keys.rotation = -1;
    pack.still.stride = sizeof pack.still.root;
    pack.motion.clip.count = FRAMES;
    pack.motion.clip.loopStart = loopStart;
    pack.motion.clip.rate = 1.0f / g_rootMotionFrameAdvanceScale;
    pack.tracks.track.length = FRAMES;
    pack.tracks.track.rate = 1.0f;
    weapon.currentTrack.frames = FRAMES;
    weapon.currentTrack.active = 1;
    weapon.currentTrack.resource = (void *)&resident;
    raise.scale = 1.0f;
    weapon.behavior.entry = &raise;
    weapon.behavior.scale = weapon.behavior.entry_scale = 1.0f;
}

/** Runs the state step and then the clip step of one frame of a length. */
static void step_by(f32 elapsed)
{
    CVector3 moved;
    f32 turned;
    const f32 paced = Actor_UpdateActorStateAnimation(&weapon, &weapon.behavior, elapsed);
    Gastate_AdvanceRootMotion(&weapon.currentTrack, &moved, &turned, &weapon, paced);
}

static void step(void) { step_by(1.0f); }

/** A clip takes the same game time to end at any display rate, and a paused clip never ends. */
static int check_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    const f32 elapsed = 30.0f / (f32)rate->hz;
    reset(NO_LOOP);
    int frames = 0;
    for (; frames < 2000 && weapon.currentTrack.blending == 0; ++frames) step_by(elapsed);
    const f32 took = (f32)frames * elapsed;
    Test_Check(took >= (f32)LAST && took <= (f32)FRAMES + elapsed + 0.01f, rate->label);
    return 0;
}

static void test_paused_clip(void)
{
    reset(NO_LOOP);
    for (int frame = 0; frame < 4 * FRAMES; ++frame) step_by(0.0f);
    Test_Check(weapon.currentTrack.blending == 0 && weapon.behavior.busy == 0, "a paused clip does not end");
}

static void test_looping_clip(void)
{
    reset(NO_LOOP);
    for (int frame = 0; frame < LAST; ++frame) step();
    Test_Check(weapon.currentTrack.blending == 0 && weapon.behavior.busy == 0, "a clip that still plays has not ended");
    step();
    Test_Check(weapon.currentTrack.blending == 1, "a clip that passes its last frame has ended");
    step();
    Test_Check(weapon.behavior.busy == 1, "the state counts the pass");
    Test_Check(weapon.currentTrack.blending == 0, "the state counts it once");
    Test_Check(weapon.currentTrack.active == 1, "a clip that starts over keeps moving");
}

static void test_held_clip(void)
{
    reset(LAST);
    for (int frame = 0; frame < FRAMES; ++frame) step();
    Test_Check(weapon.currentTrack.blending == 1, "a clip that holds its last frame has ended too");
    Test_Check(weapon.currentTrack.active == 0, "a clip that holds its last frame is at rest");
}

int main(void)
{
    test_looping_clip();
    test_held_clip();
    test_paused_clip();
    Test_Check(TestMatrix_EachRate(check_rate, nullptr) == 0, "every display rate ends the clip");
    puts("bot_clip_end: ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Clip cache, frame preparation, clip switching and root motion.
 */
#include <limits.h>
#include <math.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "PORT/ANIM_CLIP.H"
#include "deep_check.h"
#include "../test_text.h"

extern f32 g_frameElapsedTime;
extern void Gastate_PrepareAnimationFrames(struct Anim *state, AnimInfo *frames);
extern void Gastate_SwitchRequestedAnimation(struct Anim *anim, uintptr_t table, s32 key, s32 blend,
                                             s32 *switched, struct Anim *previous);
extern void Gastate_AdvanceRootMotion(struct Anim *channel, CVector3 *delta, f32 *angle,
                                      LevelActor *actor);

const char g_animationText[10] = "animation";

enum { ANGLE_KEYS = 1024 };

/* The resident animation resource of the root motion and switching tests: section 0 holds the frame
 * count and the angle keys, section 3 the root clip. */
static uint32_t g_resident[4096];
static uint16_t *g_keys;
static uint8_t *g_rootClip;
static int g_retained = 1;
static int g_requestFails;
static int g_requests;
static s32 g_lastClipKey;
static s32 g_lastClipSize;
static int g_eventCalls;
static f32 g_eventFrom[8];
static f32 g_eventTo[8];
static s32 g_eventCount;

void *Polytrak2_GetResidentResource(void *object) {
    (void)object;
    return g_resident;
}

void Polytrak2_SampleVectorTrack(void *anim, s32 index, f32 time, CVector3 *out) {
    (void)anim;
    (void)index;
    out->x = time;
    out->y = time * 2.0f;
    out->z = 0.0f;
}

void Gobjinst_DispatchAnimationIntervalEvents(char *actor, void *anim, f32 from, f32 to) {
    (void)actor;
    (void)anim;
    if (g_eventCalls < 8) {
        g_eventFrom[g_eventCalls] = from;
        g_eventTo[g_eventCalls] = to;
    }
    g_eventCalls++;
}

s32 Gastate_GetAnimationEventCount(void *anim) {
    (void)anim;
    return g_eventCount;
}

s32 Gastate_IsAnimationResourceRetained(struct Anim *anim) {
    return g_retained && anim->resource != NULL;
}

/* The unused arguments stay unnamed. */
void *Cache_RequestResource(s32, u32 key, u32, u32 size, u32, uintptr_t, void *, const char *,
                            u32) {
    static struct AnimationResourceHeader header;
    g_requests++;
    g_lastClipKey = (s32)key;
    g_lastClipSize = (s32)size;
    return g_requestFails ? NULL : &header;
}

void Polytrak2_RebuildExpandedAnimationResource(void) {}

static int g_cacheRetained = 1;
int Cache_IsResourceRetained(void *resource) {
    (void)resource;
    return g_cacheRetained;
}

static void resident_build(uint16_t frames, uint16_t loopStart, float rate) {
    uint8_t *sections[4];
    const uint32_t sizes[4] = {8 + 2 * ANGLE_KEYS, 8, 8, 64};
    Deep_Pack(g_resident, 4, sizes, sections);
    uint16_t *head = (uint16_t *)sections[0];
    head[3] = frames;
    g_keys = (uint16_t *)(sections[0] + 8);
    for (int i = 0; i < ANGLE_KEYS; i++) {
        g_keys[i] = (uint16_t)(i * 10);
    }
    const uint32_t inner[1] = {16};
    uint8_t *clip[1];
    Deep_Pack(sections[3], 1, inner, clip);
    g_rootClip = clip[0];
    const uint16_t counts[2] = {1, loopStart};
    (void)memcpy(g_rootClip, counts, sizeof counts);
    (void)memcpy(g_rootClip + 8, &rate, sizeof rate);
}

/* Fields of a clip pack that a test may spoil. */
typedef struct {
    uint32_t joints;
    uint32_t frames;
} ClipShape;

static uint32_t g_clipPack[600000];

static uint32_t channel_pack(uint8_t *out, uint32_t count, uint32_t frames) {
    uint32_t *words = (uint32_t *)out;
    words[0] = count;
    if (count == 0) {
        words[1] = 0;
        return 8;
    }
    uint32_t at = (count * 4u + 15u) & ~7u;
    for (uint32_t k = 0; k < count; k++) {
        words[1 + k] = at;
        float *samples = (float *)(out + at);
        for (uint32_t i = 0; i < frames * 4u; i++) {
            samples[i] = (float)i;
        }
        at += frames * 16u;
    }
    words[1 + count] = at;
    return at;
}

static uint32_t clip_build(uint32_t *out, ClipShape shape) {
    static uint32_t motion[140000];
    const uint32_t motionSizes[3] = {32, 16 + shape.frames * 16u + 8, 16 + shape.frames * 16u + 8};
    uint8_t *motionSections[3];
    const uint32_t motionBytes = Deep_Pack(motion, 3, motionSizes, motionSections);
    uint32_t *header = (uint32_t *)motionSections[0];
    header[1] = shape.frames;
    header[4] = 1;
    header[5] = 1;
    channel_pack(motionSections[1], 1, shape.frames);
    channel_pack(motionSections[2], 1, shape.frames);
    const uint32_t sizes[6] = {32,         8 + shape.joints * 4u, 8 + shape.joints * 20u, 8, 8,
                               motionBytes};
    uint8_t *sections[6];
    const uint32_t total = Deep_Pack(out, 6, sizes, sections);
    uint16_t *object = (uint16_t *)sections[0];
    object[14] = 7;
    object[15] = 0x3F80;
    uint32_t *bones = (uint32_t *)sections[1];
    bones[0] = 4;
    bones[1] = shape.joints;
    uint32_t *initial = (uint32_t *)sections[2];
    initial[0] = 20;
    initial[1] = shape.joints;
    (void)memcpy(sections[5], motion, motionBytes);
    return total;
}

static void clip_cache(void) {
    char nodes[4];
    const ClipShape small = {1, 4};
    clip_build(g_clipPack, small);
    CHECK(pack_anim_live_blocks() == 0);
    CHECK(Anim_ClipForResource(&nodes[0], NULL) == NULL);
    CHECK(Anim_ClipForResource(&nodes[0], (const char *)g_clipPack + 1) == NULL);
    Anim_ClipDropNode(NULL);
    Anim_ClipDropNode(&nodes[3]);

    const Pack_AnimClip *first = Anim_ClipForResource(&nodes[0], g_clipPack);
    CHECK(first != NULL && first->jointCount == 1 && first->frameCount == 4);
    CHECK(Anim_ClipForResource(&nodes[0], g_clipPack) == first);
    const long one = pack_anim_live_blocks();
    CHECK(one > 0);
    const Pack_AnimClip *second = Anim_ClipForResource(&nodes[1], g_clipPack);
    CHECK(second != NULL && second != first);
    CHECK(pack_anim_live_blocks() == one * 2);

    g_clipPack[0] = 5;
    CHECK(Anim_ClipForResource(&nodes[0], g_clipPack) == NULL);
    CHECK(pack_anim_live_blocks() == one);
    g_clipPack[0] = 65;
    CHECK(Anim_ClipForResource(&nodes[0], g_clipPack) == NULL);
    g_clipPack[0] = 6;
    CHECK(Anim_ClipForResource(&nodes[0], g_clipPack) != NULL);
    const uint32_t total = g_clipPack[7];
    g_clipPack[7] = 8;
    CHECK(Anim_ClipForResource(&nodes[0], g_clipPack) == NULL);
    g_clipPack[7] = total;

    Anim_ClipDropNode(&nodes[1]);
    Anim_ClipDropNode(&nodes[1]);
    CHECK(pack_anim_live_blocks() == 0);

    const ClipShape shapes[] = {{1, 1}, {256, 2}, {1, 8192}};
    for (int i = 0; i < 3; i++) {
        clip_build(g_clipPack, shapes[i]);
        const Pack_AnimClip *clip = Anim_ClipForResource(&nodes[2], g_clipPack);
        CHECK(clip != NULL && clip->jointCount == shapes[i].joints &&
              clip->frameCount == shapes[i].frames);
    }
    const ClipShape bad[] = {{0, 2}, {257, 2}, {1, 0}, {1, 8193}};
    for (int i = 0; i < 4; i++) {
        clip_build(g_clipPack, bad[i]);
        CHECK(Anim_ClipForResource(&nodes[2], g_clipPack) == NULL);
        CHECK(pack_anim_live_blocks() == 0);
    }
    Anim_ClipDropNode(&nodes[2]);
}

static void clip_table_exhaustion(void) {
    enum { SLOTS = 4096 };
    static char nodes[(SLOTS + 1) * 8];
    clip_build(g_clipPack, (ClipShape){1, 1});
    for (int i = 0; i < SLOTS; i++) {
        if (Anim_ClipForResource(&nodes[(size_t)i * 8U], g_clipPack) == NULL) {
            CHECK(!"slot refused before the table is full");
            return;
        }
    }
    const long full = pack_anim_live_blocks();
    CHECK(full % SLOTS == 0 && full > 0);
    const pid_t child = fork();
    if (child == 0) {
        Test_Close(stderr);
        Anim_ClipForResource(&nodes[(size_t)SLOTS * 8U], g_clipPack);
        _exit(0);
    }
    int status = 0;
    CHECK(child > 0 && waitpid(child, &status, 0) == child);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    Anim_ClipDropNode(&nodes[136]);
    CHECK(Anim_ClipForResource(&nodes[(size_t)SLOTS * 8U], g_clipPack) != NULL);
    for (int i = 0; i <= SLOTS; i++) {
        Anim_ClipDropNode(&nodes[(size_t)i * 8U]);
    }
    CHECK(pack_anim_live_blocks() == 0);
}

static void section_reads(void) {
    clip_build(g_clipPack, (ClipShape){1, 2});
    unsigned short info[2] = {0, 0};
    CHECK(Anim_ObjectInfoForResource(g_clipPack, info) == 1);
    CHECK(info[0] == 7 && info[1] == 0x3F80);
    CHECK(Anim_ObjectInfoForResource(g_clipPack, NULL) == 0);
    CHECK(Anim_ObjectInfoForResource(NULL, info) == 0);

    int key = 0;
    int size = 0;
    CHECK(Anim_LocateSection(g_clipPack, 100, 0, &key, &size) == 1);
    CHECK(key == 100 + (int)g_clipPack[1] && size == 32);
    CHECK(Anim_LocateSection(g_clipPack, -1000000, 5, &key, &size) == 1);
    const int bad[] = {-1, INT_MIN, 6, 64, INT_MAX};
    for (int i = 0; i < 5; i++) {
        CHECK(Anim_LocateSection(g_clipPack, 0, bad[i], &key, &size) == 0);
    }
    CHECK(Anim_LocateSection(g_clipPack, INT_MAX, 0, &key, &size) == 0);
    CHECK(Anim_LocateSection(g_clipPack, 0, 0, NULL, &size) == 0);
    CHECK(Anim_LocateSection(g_clipPack, 0, 0, &key, NULL) == 0);
    CHECK(Anim_LocateSection(NULL, 0, 0, &key, &size) == 0);
    CHECK(Anim_LocateSection((const char *)g_clipPack + 2, 0, 0, &key, &size) == 0);
    uint32_t tiny[4] = {0, 16, 8, 0};
    CHECK(Anim_LocateSection(tiny, 0, 0, &key, &size) == 0);
    tiny[0] = 65;
    CHECK(Anim_LocateSection(tiny, 0, 0, &key, &size) == 0);
    tiny[0] = 1;
    CHECK(Anim_LocateSection(tiny, 0, 0, &key, &size) == 0);
}

static int same_frames(const AnimInfo *a, const AnimInfo *b) {
    return a->boneIndexPairs == b->boneIndexPairs &&
           a->initialOrientations == b->initialOrientations &&
           a->translationFrames == b->translationFrames && a->rotationFrames == b->rotationFrames &&
           a->rotationFirst == b->rotationFirst && a->rotationNext == b->rotationNext &&
           a->translationFirst == b->translationFirst && a->translationNext == b->translationNext;
}

static void frame_preparation(void) {
    clip_build(g_clipPack, (ClipShape){1, 8});
    void *pack = g_clipPack;
    AnimInfo info;
    AnimInfo untouched;
    (void)memset(&info, 0x5A, sizeof info);
    (void)memcpy(&untouched, &info, sizeof info);
    struct Anim anim = {0};
    anim.frames = 8;
    anim.length = 0xFFFF;

    Gastate_PrepareAnimationFrames(&anim, &info);
    CHECK(same_frames(&info, &untouched));
    anim.resource = (struct AnimationResourceHeader *)&pack;
    g_cacheRetained = 0;
    Gastate_PrepareAnimationFrames(&anim, &info);
    CHECK(same_frames(&info, &untouched));
    g_cacheRetained = 1;

    const float times[] = {0.0f,  1.5f,   7.0f,     7.999f,    8.0f, 1e30f,
                           -1.0f, -1e30f, INFINITY, -INFINITY, NAN,  1e-45f};
    const uint16_t counts[] = {0, 1, 8, 65535};
    const s32 loops[] = {0xFFFF, 0, 7, INT_MAX, -5};
    for (size_t t = 0; t < sizeof times / sizeof *times; t++) {
        for (size_t c = 0; c < 4; c++) {
            for (size_t l = 0; l < 5; l++) {
                anim.time = times[t];
                anim.frames = counts[c];
                anim.length = loops[l];
                Gastate_PrepareAnimationFrames(&anim, &info);
                CHECK((uint32_t)info.rotationFirst < 8u && (uint32_t)info.rotationNext < 8u &&
                      (uint32_t)info.translationFirst < 8u && (uint32_t)info.translationNext < 8u);
            }
        }
    }
    anim.time = 2.25f;
    anim.frames = 8;
    anim.length = 0xFFFF;
    Gastate_PrepareAnimationFrames(&anim, &info);
    CHECK(info.boneIndexPairs != NULL && info.initialOrientations == NULL);
    CHECK(info.rotationFirst == 2 && info.rotationNext == 3 && info.frameBlend == 0.25f);

    (void)memcpy(&untouched, &info, sizeof info);
    g_clipPack[0] = 5;
    Gastate_PrepareAnimationFrames(&anim, &info);
    CHECK(same_frames(&info, &untouched));
    Anim_ClipDropNode((const void *)&pack);
    CHECK(pack_anim_live_blocks() == 0);
}

static void clip_switching(void) {
    uint32_t table[32];
    const uint32_t sizes[3] = {16, 24, 32};
    Deep_Pack(table, 3, sizes, NULL);
    resident_build(12, 0xFFFF, 15.0f);
    uint16_t *length = (uint16_t *)g_rootClip;
    length[1] = 3;
    struct Anim anim = {.time = 5.0f, .current = 0, .next = 2};
    struct Anim previous = {0};
    s32 switched = -1;

    Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 100, 1, &switched, &previous);
    CHECK(switched == 1 && anim.current == 2 && anim.next == 2 && anim.time == 0.0f);
    CHECK(anim.active == 1 && anim.blending == 0 && anim.frames == 12 && anim.length == 3);
    CHECK(previous.current == 0 && previous.next == 0 && previous.active == 1 &&
          previous.time == 5.0f);
    CHECK(g_lastClipKey == 100 + (s32)table[3] && g_lastClipSize == 32);

    anim.next = 1;
    Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 100, 0, &switched, NULL);
    CHECK(switched == 0 && anim.current == 2 && anim.next == 1);
    Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 100, 1, NULL, NULL);
    CHECK(anim.current == 1);

    anim.next = 0;
    g_retained = 0;
    const int before = g_requests;
    Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 100, 1, &switched, &previous);
    CHECK(switched == 0 && anim.current == 1 && g_requests == before + 2);
    g_retained = 1;

    anim.next = -1;
    Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 100, 1, &switched, NULL);
    CHECK(switched == 0 && anim.current == 1 && anim.resource != NULL);
    anim.current = -1;
    anim.next = -1;
    Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 100, 1, &switched, NULL);
    CHECK(switched == 0 && anim.resource == NULL);

    const s16 missing[] = {3, 32767, -2};
    for (int i = 0; i < 3; i++) {
        anim.current = 0;
        anim.next = missing[i];
        CHECK_FATAL(
            Gastate_SwitchRequestedAnimation(&anim, (uintptr_t)table, 0, 1, &switched, NULL));
    }
}

static LevelActor g_actor;

static CVector3 advance(struct Anim *anim, float elapsed, f32 *angle) {
    CVector3 delta = {9.0f, 9.0f, 9.0f};
    g_frameElapsedTime = elapsed;
    g_eventCalls = 0;
    Gastate_AdvanceRootMotion(anim, &delta, angle, &g_actor);
    return delta;
}

static int near(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

static void root_motion(void) {
    const float key = 9.58767268e-05f * 10.0f;
    f32 angle = 0.0f;
    resident_build(10, 0xFFFF, 15.0f);
    struct Anim anim = {.time = 2.0f, .frames = 10};
    g_actor.flags = 0;

    CVector3 d = advance(&anim, 3.0f, &angle);
    CHECK(near(anim.time, 5.0f) && near(d.x, 3.0f) && near(d.y, 6.0f) && d.z == 0.0f);
    CHECK(near(angle, 3.0f * key) && g_eventCalls == 1 && g_eventFrom[0] == 2.0f);

    d = advance(&anim, 0.0f, &angle);
    CHECK(d.x == 0.0f && d.y == 0.0f && angle == 0.0f);

    anim.time = 8.0f;
    d = advance(&anim, 3.0f, &angle);
    CHECK(near(anim.time, 2.0f) && near(d.x, 3.0f) && anim.blending == 1 && g_eventCalls == 2);

    resident_build(10, 4, 15.0f);
    anim.time = 8.0f;
    d = advance(&anim, 3.0f, &angle);
    CHECK(near(anim.time, 6.0f) && near(d.x, 3.0f) && g_eventFrom[1] == 4.0f);

    anim.time = 8.0f;
    d = advance(&anim, 1000.0f, &angle);
    CHECK(anim.time == 4.0f && near(d.x, 1.0f));

    resident_build(10, 0xFFFF, 15.0f);
    anim.time = 1.0f;
    g_actor.flags = 0x08000000;
    (void)advance(&anim, 0.0f, &angle);
    CHECK(anim.time == 9.0f && g_actor.flags == 0 && g_eventTo[0] == 9.0f && g_eventCalls == 2);

    resident_build(1, 0xFFFF, 15.0f);
    struct Anim single = {.time = 0.0f, .frames = 1, .active = 1};
    d = advance(&single, 1.0f, &angle);
    CHECK(single.time == 0.0f && single.active == 0 && d.x == 0.0f);
    single.active = 1;
    g_eventCount = 1;
    advance(&single, 1.0f, &angle);
    CHECK(single.active == 1);
    g_eventCount = 0;

    const int rates[] = {1, 37, 984};
    for (int r = 0; r < 3; r++) {
        resident_build(ANGLE_KEYS, 0xFFFF, 15.0f);
        struct Anim run = {.frames = ANGLE_KEYS};
        float x = 0.0f;
        float turn = 0.0f;
        for (int i = 0; i < rates[r]; i++) {
            d = advance(&run, 60.0f / (float)rates[r], &angle);
            x += d.x;
            turn += angle;
        }
        CHECK(fabsf(x - 60.0f) < 0.05f && fabsf(run.time - 60.0f) < 0.05f);
        CHECK(fabsf(turn - 60.0f * key) < 0.01f);
    }
}

int main(void) {
    clip_cache();
    clip_table_exhaustion();
    section_reads();
    frame_preparation();
    clip_switching();
    root_motion();
    return Deep_Report("anim");
}

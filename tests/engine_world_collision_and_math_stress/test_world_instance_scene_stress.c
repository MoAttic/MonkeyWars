/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Degenerate and hostile inputs for actor pose, transform and animation helpers, placed prop setup
 * and the scene state bits. The units are the shipped ones. Only their resource lookups are faked
 * here. */
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/ANIM_CLIP.H"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <string.h>

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

extern void Gobjinst_BuildActorTransform(struct LevelActor *actor, struct Dest *unused);
extern void Gobjinst_QueueAnimation(void *actor, unsigned int index);
extern void Gobjinst_RestartAnimation(void *actor);
extern s32 Gobjinst_RequestAnimationIndex(void *actor, s32 index, s32 allowDuringBlend);
extern void Gobjinst_RotatePoseMatrixBuffers(void *actor);
extern void Gobjinst_InterpolatePoseTranslation(void *out, f32 t, void *a, void *b);
extern void Gobjinst_InterpolatePoseRotation(void *out, f32 t, void *a, void *b);
extern void Gobjinst_SampleBoneTranslation(void *track, s32 bone, void *out);
extern void Gobjinst_SampleBoneRotation(void *track, s32 bone, CQuatern *out);
extern void Gobjinst_SampleInterpolatedBoneRotation(BoneRotationTrackView *track, s32 bone,
                                                    CQuatern *out);
extern void Gobjinst_PackAffineMatrixWords(f32 *source, PackedMatrixWords *destination);
extern s32 Gobjinst_FindNearestBoneBounds(char *actor, CVector3 point, struct Shield *out);
extern void Statinst_InitPlacedProp(PlacedProp *prop, PlacedPropRecord *record, s32 owner,
                                    char *segments);
extern void Scene_SetLevelActorStateBit(void *world, s32 level, s32 actor, s32 enabled);
extern void Scene_SetRecordBitForLevel(Shared_World *world, s32 level, s32 bit, s32 enabled);
extern void Scene_SetTriggerBitForLevel(Shared_World *world, s32 level, s32 bit, s32 enabled);
extern void Scene_SetTriggerStateBit(void *world, void *trigger, s32 enabled);
extern s32 Scene_TestTriggerStateBit(Shared_World *world, void *trigger);
extern void Scene_DecrementTriggerCounter(void *world, s32 index);
extern s32 Scene_TestTriggerCounterZero(void *world, s32 index);
extern void Graphu64_ConvertMatrixToFixed(f32 *source, PackedMatrixWords *destination);
extern void Graphu64_ConvertMatrixToFloat(f32 *destination, PackedMatrixWords *source);
extern int g_staticObjectResourceSerial;
extern u32 g_gameFrameCounter;

/* Fakes of the resource lookups. */
static void *variant_entry;
static void **variant_result = &variant_entry;
static void *hitbox_table;
static int locks;
static PropGeometry prop_geometry;

void **Gobjinst_RequestAnimatedModelVariant(char *actor, int variant) {
    (void)actor;
    (void)variant;
    locks += variant_result != NULL;
    return variant_result;
}
uint32_t Geometry_ModelBlockKey(const void *pack) {
    (void)pack;
    return 1;
}
void *Geometry_ModelHitboxes(uint32_t key) {
    (void)key;
    return hitbox_table;
}
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
    locks--;
}
void *Scene_GetActorDefinition(void *world, s32 index) {
    (void)world;
    (void)index;
    return &prop_geometry;
}
void Insthdr_ResetInstanceRenderIndices(PlacedProp *prop) {
    (void)prop;
}
s32 Cinema_IsSequenceInWindow(void) {
    return 0;
}
CQuatern Gobjinst_BuildActorDirectionTilt(void *actor) {
    (void)actor;
    return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "G_Fatal: %s\n", format);
    abort();
}

static unsigned checks;

static void check(bool condition, const char *description) {
    checks++;
    Test_Check(condition, description);
}

static bool near(f32 value, f32 expected) {
    return fabsf(value - expected) <= 0.001f * (1.0f + fabsf(expected));
}

static LevelActor actor;

static void test_animation_lifecycle(void) {
    memset(&actor, 0, sizeof actor);
    check(Gobjinst_RequestAnimationIndex(&actor, -1, 1) == 0 && actor.currentTrack.active == 0,
          "anim: negative");
    check(Gobjinst_RequestAnimationIndex(&actor, INT32_MIN, 1) == 0, "anim: most negative");
    check(Gobjinst_RequestAnimationIndex(&actor, 0, 0) == 1 && actor.currentTrack.active == 0,
          "anim: the running index does not restart");
    check(Gobjinst_RequestAnimationIndex(&actor, 37, 0) == 1 && actor.currentTrack.active == 1 &&
              actor.currentTrack.next == 37,
          "anim: a new index is queued");
    actor.flags = 0x400;
    check(Gobjinst_RequestAnimationIndex(&actor, 1, 0) == 0 && actor.currentTrack.next == 37,
          "anim: refused while blending");
    check(Gobjinst_RequestAnimationIndex(&actor, 984, 1) == 1 && actor.currentTrack.next == 984,
          "anim: forced");
    actor.currentTrack.time = 5;
    Gobjinst_RestartAnimation(&actor);
    check(actor.currentTrack.active == 1 && actor.currentTrack.time == 0 &&
              ((u32)actor.flags & 0x400u) == 0u,
          "anim: restart");

    int matrices = 0;
    actor.animationMatrices = &matrices;
    actor.shadow = &matrices;
    actor.flags = -1;
    Gobjinst_RotatePoseMatrixBuffers(&actor);
    check(actor.alternateAnimationMatrices == &matrices && actor.animationMatrices == NULL &&
              actor.shadow == NULL && (u32)actor.flags == ~0x200u,
          "pose: buffers rotate");
    Gobjinst_RotatePoseMatrixBuffers(&actor);
    check(actor.alternateAnimationMatrices == NULL, "pose: a second rotation drops both buffers");
}

static void test_pose_interpolation(void) {
    CVector3 a = {-419.0f, 0.0f, 20000.0f};
    CVector3 b = {1337.0f, 1.0f, -10984.0f};
    CVector3 out;
    const int rates[] = {1, 37, 984};

    for (unsigned r = 0; r < 3; r++) {
        for (int tick = 0; tick <= rates[r]; tick++) {
            f32 t = (f32)tick / (f32)rates[r];

            Gobjinst_InterpolatePoseTranslation(&out, t, &a, &b);
            check(out.x >= a.x - 0.01f && out.x <= b.x + 0.01f,
                  "pose: each tick stays between the keys");
        }
        check(near(out.x, b.x) && near(out.y, b.y) && near(out.z, b.z),
              "pose: the last tick is the second key");
    }
    Gobjinst_InterpolatePoseTranslation(&out, 2.0f, &a, &b);
    check(near(out.x, 3093.0f), "pose: a blend past one extrapolates");
    Gobjinst_InterpolatePoseTranslation(&out, NAN, &a, &b);
    check(isnan(out.x) && isnan(out.y) && isnan(out.z), "pose: a NaN blend stays NaN");
    Gobjinst_InterpolatePoseTranslation(&a, 0.5f, &a, &b);
    check(near(a.x, 459.0f), "pose: the output may alias a key");

    CQuatern left = {0.0f, 0.0f, 0.0f, 1.0f};
    CQuatern right = {1.0f, 0.0f, 0.0f, 0.0f};
    CQuatern mixed;
    Gobjinst_InterpolatePoseRotation(&mixed, 0.5f, &left, &right);
    check(mixed.x == 0.5f && mixed.w == 0.5f, "pose: rotation lerp");
}

static void test_bone_sampling(void) {
    static Pack_AnimBonePair bones[3] = {{-1, -1}, {0, 0}, {9, 9}};
    static Pack_AnimInitialOrientation initial[3] = {{{1.0f, 2.0f, 3.0f}, {0, 0, 32767, 0}}};
    static float translation[8] = {0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 20.0f, 30.0f, 0.0f};
    static float rotation[8] = {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f};
    static Pack_AnimChannel translations[1] = {{translation}};
    static Pack_AnimChannel rotations[1] = {{rotation}};
    Pack_AnimClip clip = {3, 2, 1, 1, bones, initial, translations, rotations, NULL};
    AnimInfo track;
    BoneRotationTrackView view;
    CVector3 position;
    CQuatern turn;
    const s32 missing[] = {-1, 3, INT32_MAX, INT32_MIN};

    memset(&track, 0, sizeof track);
    memset(&view, 0, sizeof view);
    for (unsigned i = 0; i < 4; i++) {
        track.boneIndexPairs = view.boneIndexPairs = &clip;
        Gobjinst_SampleBoneTranslation(&track, missing[i], &position);
        Gobjinst_SampleBoneRotation(&track, missing[i], &turn);
        check(position.x == 0.0f && turn.w == 1.0f, "bone: a joint outside the clip is identity");
        Gobjinst_SampleInterpolatedBoneRotation(&view, missing[i], &turn);
        check(turn.w == 1.0f && turn.x == 0.0f, "bone: interpolated identity outside the clip");
    }
    track.boneIndexPairs = view.boneIndexPairs = NULL;
    Gobjinst_SampleBoneTranslation(&track, 0, &position);
    Gobjinst_SampleInterpolatedBoneRotation(&view, 0, &turn);
    check(position.x == 0.0f && position.z == 0.0f && turn.w == 1.0f, "bone: no clip");

    track.boneIndexPairs = view.boneIndexPairs = &clip;
    Gobjinst_SampleBoneTranslation(&track, 0, &position);
    check(position.x == 1.0f && position.y == 2.0f && position.z == 3.0f, "bone: initial position");
    Gobjinst_SampleBoneRotation(&track, 0, &turn);
    check(near(turn.z, 1.0f) && turn.w == 0.0f, "bone: initial rotation");
    Gobjinst_SampleInterpolatedBoneRotation(&view, 0, &turn);
    check(near(turn.z, 1.0f), "bone: initial rotation, interpolated sampler");

    track.translationNext = view.rotationNext = track.rotationNext = 1;
    track.frameBlend = 0.5f;
    view.frameBlend = 1; /* the view holds the blend as an integer */
    Gobjinst_SampleBoneTranslation(&track, 1, &position);
    check(near(position.x, 5.0f) && near(position.z, 15.0f), "bone: blended translation");
    Gobjinst_SampleBoneRotation(&track, 1, &turn);
    check(near(turn.x, 0.5f) && near(turn.w, 0.5f), "bone: blended rotation");
    Gobjinst_SampleInterpolatedBoneRotation(&view, 1, &turn);
    check(near(turn.x, 1.0f) && near(turn.w, 0.0f), "bone: an arc at one is the next key");
    view.rotationNext = 0;
    Gobjinst_SampleInterpolatedBoneRotation(&view, 1, &turn);
    check(turn.w == 1.0f && turn.x == 0.0f, "bone: an arc between equal keys keeps the key");

    Gobjinst_SampleBoneTranslation(&track, 2, &position);
    Gobjinst_SampleBoneRotation(&track, 2, &turn);
    check(position.x == 0.0f && turn.w == 1.0f, "bone: a channel outside the clip is identity");
    track.translationFirst = track.rotationFirst = -1;
    Gobjinst_SampleBoneTranslation(&track, 1, &position);
    Gobjinst_SampleBoneRotation(&track, 1, &turn);
    check(position.x == 0.0f && turn.w == 1.0f, "bone: a frame outside the clip is identity");
}

static void test_matrix_words(void) {
    f32 source[16] = {0};
    PackedMatrixWords words;

    source[0] = 65538.0f;
    source[1] = 196612.0f;
    source[4] = NAN;
    source[5] = INFINITY;
    source[14] = 1.0f;
    Gobjinst_PackAffineMatrixWords(source, &words);
    check(words.upper[0] == 0x00010003u && words.lower[0] == 0x00020004u, "pack: halves are split");
    check(words.upper[2] == 0x7FFFFFFFu && words.lower[2] == 0xFFFFFFFFu,
          "pack: NaN and infinity saturate");
    check(words.upper[7] == 1u && words.lower[7] == 0x00010000u,
          "pack: the corner word keeps its low bit");

    f32 matrix[16] = {1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0.5f, 0, -419, 10984, 20000, 1};
    f32 back[16];
    Graphu64_ConvertMatrixToFixed(matrix, &words);
    Graphu64_ConvertMatrixToFloat(back, &words);
    bool same = true;
    for (int i = 0; i < 16; i++) {
        same = same && near(back[i], matrix[i]);
    }
    check(same, "fixed: an affine matrix survives the round trip");
    matrix[12] = NAN;
    matrix[13] = INFINITY;
    matrix[14] = -INFINITY;
    Graphu64_ConvertMatrixToFixed(matrix, &words);
    Graphu64_ConvertMatrixToFloat(back, &words);
    check(near(back[12], 32768.0f) && near(back[13], 32768.0f) && near(back[14], -32768.0f),
          "fixed: hostile translations saturate");
}

static void place_actor(f32 x, f32 y, f32 z, f32 scale) {
    memset(&actor, 0, sizeof actor);
    actor.position0 = (CVector3){x, y, z};
    actor.scale = (CVector3){scale, scale, scale};
    actor.rotation = (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
    Gobjinst_BuildActorTransform(&actor, NULL);
}

static void test_actor_transform(void) {
    place_actor(1.0f, 2.0f, 3.0f, 1.0f);
    check(actor.transform[0] == 1.0f && actor.transform[6] == 1.0f && actor.transform[9] == 1.0f &&
              actor.transform[5] == 0.0f,
          "transform: up and forward are swapped");
    check(actor.transform[12] == 1.0f && actor.transform[13] == 2.0f && actor.transform[14] == 3.0f,
          "transform: translation");
    place_actor(30000.0f, 0.0f, 0.0f, 0.0f);
    check(near(actor.position0.x, 20000.0f) && near(actor.transform[12], 20000.0f) &&
              actor.transform[0] == 0.0f,
          "transform: a far actor is pulled back and a zero scale is flat");
    place_actor(FLT_TRUE_MIN, -FLT_TRUE_MIN, 0.0f, 1.0f);
    check(actor.position0.x == FLT_TRUE_MIN, "transform: subnormal position is kept");
}

static void test_bone_bounds(void) {
    enum { ENTRY = 0x70 };
    static union {
        max_align_t align;
        u8 bytes[8 + 3 * ENTRY];
    } table;
    static PackedMatrixWords matrices[3];
    f32 identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    struct ActorAnimationEventTable *header = (void *)table.bytes;
    struct Shield out;
    static void *pack;
    const s32 counts[] = {0, -1, INT32_MIN};

    header->entrySize = ENTRY;
    header->entryCount = 3;
    for (int i = 0; i < 3; i++) {
        struct Shield shield;
        s32 mask = 1;
        f32 at = 100.0f * (f32)i;

        memset(&shield, 0, sizeof shield);
        for (int corner = 0; corner < 8; corner++) {
            shield.corners[corner] = (CVector3){at, 0.0f, 0.0f};
        }
        shield.effectKind = (char)i;
        shield.factor = 0.25f;
        u8 *entry = table.bytes + 8 + (size_t)i * (size_t)ENTRY;

        memcpy(entry, &shield, sizeof shield);
        memcpy(entry + sizeof shield, &mask, sizeof mask);
        Graphu64_ConvertMatrixToFixed(identity, &matrices[i]);
    }
    variant_entry = pack;
    hitbox_table = table.bytes;
    memset(&actor, 0, sizeof actor);
    actor.behavior.handle = 1;
    CVector3 point = {190.0f, 0.0f, 0.0f};

    check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 0,
          "bounds: no pose matrices");
    actor.alternateAnimationMatrices = matrices;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 1 && out.effectKind == 2 &&
              out.factor == 0.25f,
          "bounds: nearest box from the alternate buffer");
    actor.animationMatrices = matrices;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, (CVector3){-1.0e9f, 0, 0}, &out) == 1 &&
              out.effectKind == 0,
          "bounds: a far point picks the closest end");
    actor.flags = 0x100000;
    g_gameSettings.local = 0;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 1 && out.factor == 1.0f,
          "bounds: a controlled actor weighs one");
    actor.flags = 0;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, (CVector3){NAN, 0, 0}, &out) == 0,
          "bounds: a NaN point finds nothing");
    actor.behavior.handle = 2;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 0,
          "bounds: no mask matches");
    actor.behavior.handle = 1;
    for (unsigned i = 0; i < 3; i++) {
        header->entryCount = counts[i];
        check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 0,
              "bounds: empty or negative count");
    }
    hitbox_table = NULL;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 0,
          "bounds: no hit box table");
    variant_result = NULL;
    check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &out) == 0,
          "bounds: no model variant");
    variant_result = &variant_entry;
    check(locks == 0, "bounds: every locked resource is released");
}

static void test_placed_prop(void) {
    static PlacedProp prop;
    static PlacedPropRecord record;
    static char segments[8 * sizeof(struct Node75)];

    memset(&record, 0, sizeof record);
    record.position = (CVector3){1337.0f, -777.0f, 10984.0f};
    record.scale = (CVector3){1.0f, 1.0f, 1.0f};
    record.segment = 0xFFFF;
    record.flags = 0x40;
    prop_geometry.radius = 3.0f;
    g_staticObjectResourceSerial = 0x3FFFFE;
    g_gameFrameCounter = 0;
    Statinst_InitPlacedProp(&prop, &record, -1, NULL);
    check(prop.owner == -1 && prop.index == -1 && prop.fade == 16 && prop.segment == NULL,
          "prop: reset state");
    check(near(prop.min.x, 1234.6f) && near(prop.max.z, 11086.4f), "prop: fixed cube");
    check(prop_geometry.radiusSquared == 9u, "prop: cached radius");
    check(prop.colorFrame == 255, "prop: colour frame wraps behind frame zero");
    check((u32)prop.key == 0x380000u << 10u, "prop: the light serial wraps to its base");
    bool finite = true;
    for (int i = 0; i < 16; i++) {
        f32 value;

        memcpy(&value, prop.matrix + i * sizeof value, sizeof value);
        finite = finite && isfinite(value);
    }
    check(finite, "prop: a zero quaternion gives a finite matrix");

    record.flags = 0;
    record.value = INT32_MIN;
    record.segment = 7;
    record.rotation[3] = -128;
    for (int i = 0; i < 6; i++) {
        record.extents[i] = i < 3 ? 0xBF80 : 0x3F80;
    }
    prop_geometry.radius = 0.0f;
    Statinst_InitPlacedProp(&prop, &record, INT32_MAX, segments);
    check(near(prop.min.x, 1335.5f) && near(prop.max.y, -775.5f),
          "prop: extents from high half words");
    check(prop.surfaceType == INT32_MIN && prop.segment == segments + 7 * sizeof(struct Node75),
          "prop: surface and segment");
    check((u32)prop.key == 0x380001u << 10u, "prop: the serial advances");
}

/* A pack table is a section count, the section offsets and the total size, followed by the
 * sections. */
static size_t build_pack(void *out, unsigned count, void *const *sections, const size_t *sizes) {
    u32 *words = out;
    size_t offset = (count + 2) * sizeof(u32);

    offset = (offset + 15) & ~(size_t)15;
    words[0] = count;
    for (unsigned i = 0; i < count; i++) {
        words[1 + i] = (u32)offset;
        memcpy((u8 *)out + offset, sections[i], sizes[i]);
        offset += (sizes[i] + 15) & ~(size_t)15;
    }
    words[1 + count] = (u32)offset;
    return offset;
}

static void test_scene_bits(void) {
    enum { BYTES = 20000 / 8 };
    static _Alignas(16) u8 payload[BYTES], dummy[16];
    static _Alignas(16) u8 kind_pack[BYTES + 128], level_pack[3 * (BYTES + 128) + 128];
    static _Alignas(16) u8 levels[sizeof level_pack + 128], counter_pack[BYTES + 128];
    static _Alignas(16) u8 root[sizeof levels + sizeof counter_pack + 128];
    static Shared_World world;
    static LevelActor definition, actors[16];

    void *kind_sections[2] = {dummy, payload};
    const size_t kind_sizes[2] = {sizeof dummy, BYTES};
    size_t kind = build_pack(kind_pack, 2, kind_sections, kind_sizes);
    void *level_sections[3] = {kind_pack, kind_pack, kind_pack};
    const size_t level_sizes[3] = {kind, kind, kind};
    size_t level = build_pack(level_pack, 3, level_sections, level_sizes);
    void *levels_sections[1] = {level_pack};
    size_t levels_size = build_pack(levels, 1, levels_sections, &level);
    size_t counters = build_pack(counter_pack, 2, kind_sections, kind_sizes);
    void *root_sections[2] = {levels, counter_pack};
    const size_t root_sizes[2] = {levels_size, counters};
    build_pack(root, 2, root_sections, root_sizes);

    world.bitSections = root;
    world.level = 1; /* not level 0, so no actor definition is consulted */
    u8 *section = GetPackSection(GetPackSection(GetPackSection(root, 0), 0), 0);
    u8 *actor_bits = GetPackSection(section, 1);
    u8 *record_bits =
        GetPackSection(GetPackSection(GetPackSection(GetPackSection(root, 0), 0), 1), 1);
    u8 *trigger_bits =
        GetPackSection(GetPackSection(GetPackSection(GetPackSection(root, 0), 0), 2), 1);

    const s32 indices[] = {0, 1, 7, 8, 419, 1337, 10984, 19999};
    for (unsigned i = 0; i < sizeof indices / sizeof indices[0]; i++) {
        s32 n = indices[i];
        u8 bit = (u8)(1u << ((u32)n % 8u));

        Scene_SetLevelActorStateBit(&world, 0, n, 1);
        Scene_SetRecordBitForLevel(&world, 0, n, INT32_MIN);
        Scene_SetTriggerBitForLevel(&world, 0, n, -1);
        check((actor_bits[n / 8] & bit) && (record_bits[n / 8] & bit) &&
                  (trigger_bits[n / 8] & bit),
              "scene: any non zero value sets the bit");
        Scene_SetLevelActorStateBit(&world, 0, n, 0);
        Scene_SetRecordBitForLevel(&world, 0, n, 0);
        Scene_SetTriggerBitForLevel(&world, 0, n, 0);
        check(actor_bits[n / 8] == 0 && record_bits[n / 8] == 0 && trigger_bits[n / 8] == 0,
              "scene: bit cleared");
    }

    world.mode = 2;
    Scene_SetLevelActorStateBit(&world, 0, 3, 1);
    check(actor_bits[0] == 0, "scene: mode 2 writes no actor bits");
    world.mode = 0;
    world.level = 0;
    world.actors = (void *)actors;
    world.actorCount = 16;
    actors[3].definition = &definition;
    for (int kind_of = 8; kind_of <= 11; kind_of++) {
        bool held = kind_of == 9 || kind_of == 10;

        definition.kind = (u8)kind_of;
        definition.modelIndex = 0x200;
        Scene_SetLevelActorStateBit(&world, 0, 3, 1);
        check((actor_bits[0] == 0) == held,
              "scene: kinds 9 and 10 with the 0x200 bit are not recorded");
        actor_bits[0] = 0;
    }

    struct Record14 trigger;
    memset(&trigger, 0, sizeof trigger);
    const u8 bits[] = {0, 7, 8, 255};
    for (unsigned i = 0; i < 4; i++) {
        trigger.reserved13 = bits[i];
        check(Scene_TestTriggerStateBit(&world, &trigger) == 0, "trigger: starts clear");
        Scene_SetTriggerStateBit(&world, &trigger, 1);
        check(Scene_TestTriggerStateBit(&world, &trigger) == 1, "trigger: set");
        Scene_SetTriggerStateBit(&world, &trigger, 0);
        check(Scene_TestTriggerStateBit(&world, &trigger) == 0, "trigger: cleared");
    }

    const s32 slots[] = {0, 1337, BYTES - 1};
    for (unsigned i = 0; i < 3; i++) {
        check(Scene_TestTriggerCounterZero(&world, slots[i]) == 1, "counter: starts at zero");
        Scene_DecrementTriggerCounter(&world, slots[i]);
        check(Scene_TestTriggerCounterZero(&world, slots[i]) == 0, "counter: below zero wraps");
        for (int tick = 0; tick < 255; tick++) {
            Scene_DecrementTriggerCounter(&world, slots[i]);
        }
        check(Scene_TestTriggerCounterZero(&world, slots[i]) == 1, "counter: a whole turn is 256");
    }
}

int main(void) {
    test_animation_lifecycle();
    test_pose_interpolation();
    test_bone_sampling();
    test_matrix_words();
    test_actor_transform();
    test_bone_bounds();
    test_placed_prop();
    test_scene_bits();
    printf("world_instance_scene_stress: %u checks ok\n", checks);
    return 0;
}

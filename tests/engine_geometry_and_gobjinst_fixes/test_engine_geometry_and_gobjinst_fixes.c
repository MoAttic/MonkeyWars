/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the actor geometry and instance units: aim and tilt rotations of degenerate or
 * non-finite vectors, the bone parents and impact twist step of the pose builder, and checks of the
 * neighbouring helpers. The pose cases are built with POSE_SUITE: they run the one pose unit over
 * recording stubs. Each case is one run, named by argv[1]. */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

#include "game/include/COMMON/LEVEL_ACTOR.H"

#ifdef POSE_SUITE

#include "game/include/COMMON/ACTORRESOURCEHEADER.H"
#include "game/include/COMMON/GAMEPLAY_CAMERA.H"
#include "game/include/COMMON/GAME_SESSION.H"
#include "game/include/FX/ACTOR_POSE_ANGLE_TABLE.H"
#include "renderer/r_lights.h"

/* The names the pose unit links against. The headers above declare none of them, so a stub that
 * only has to exist takes no argument. */
#define IDLE(name)                                                                                 \
    void name(void);                                                                               \
    void name(void) {}

IDLE(Cache_UnlockResource)
IDLE(Gastate_SwitchRequestedAnimation)
IDLE(Gastate_ReleaseAnimationResource)
IDLE(Gobjinst_ApplyImpactBoneTwist)
IDLE(Gobjinst_ApplyTimedMatrixWobble)
IDLE(Gobjinst_GetActorHeight)
IDLE(Graphu64_ConvertMatrixToFloat)
IDLE(Graphu64_InterpolateQuaternionArc)
IDLE(Graphu64_ScaleVector)
IDLE(Graphu64_GetTrianglePlaneHeight)
IDLE(CopyMatrix)
IDLE(TranslateMatrix)
IDLE(ScaleMatrixLocal)
IDLE(Scene_SampleWorldLighting)
IDLE(R_InterpGlobalRecord)
IDLE(R_InterpGlobalRecordPlace)
IDLE(R_InterpGlobalStep)
IDLE(Geometry_StepSet)
IDLE(Geometry_PoseOwner)
IDLE(Geometry_PoseNameGet)
IDLE(Geometry_PoseNameSet)

unsigned char g_gameSettings[4096];
Shared_World g_world;
unsigned char g_actorParticleScene[65536];
int g_lightingBufferIndex;
int g_gameFrameCounter;
char g_actorRotationBlendAndResourceTuning[16];

/* What a pose did to the match: the numbers it drew, the effects it sent and the ribbons it grew. */
static int s_randoms, s_effects, s_ribbons;
int Graphu64_NextRandom(void);
int Graphu64_NextRandom(void) {
    return ++s_randoms;
}
void Ghot_DispatchAttachmentEffects(void);
void Ghot_DispatchAttachmentEffects(void) {
    ++s_effects;
}
void Fx_AddActorRibbonSamples(void);
void Fx_AddActorRibbonSamples(void) {
    ++s_ribbons;
}
void *Geometry_ModelAttachments(void);
void *Geometry_ModelAttachments(void) {
    static const int one_attachment[4] = {1, 1};
    return (void *)one_attachment;
}

#define PARTS 3
#define STRIDE 0x70

static _Alignas(8) unsigned char s_table[8 + PARTS * STRIDE];
static unsigned char s_matrices[128 * 64];
static const float *s_current[PARTS];
static const float *s_parent[PARTS];
static int s_multiplied;
static float s_angle;
static int s_twists;

int Geometry_ModelBlockKey(void *pack);
int Geometry_ModelBlockKey(void *pack) {
    (void)pack;
    return 1;
}
void *Geometry_ModelHitboxes(uint32_t key);
void *Geometry_ModelHitboxes(uint32_t key) {
    (void)key;
    return s_table;
}
void *Map_ReserveEntries(int count);
void *Map_ReserveEntries(int count) {
    (void)count;
    return s_matrices;
}
void *Cache_RequestResource(void);
void *Cache_RequestResource(void) {
    static void *pack = s_table;
    return (void *)&pack;
}
int Gastate_IsAnimationResourceRetained(void *anim);
int Gastate_IsAnimationResourceRetained(void *anim) {
    (void)anim;
    return 1;
}
void Gastate_PrepareAnimationFrames(void *state, AnimInfo *frames);
void Gastate_PrepareAnimationFrames(void *state, AnimInfo *frames) {
    (void)state;
    memset(frames, 0, sizeof *frames);
}
int Cinema_IsSequenceInWindow(void);
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
void Graphu64_MultiplyAffineMatrices(float *out, const float *part, const float *parent);
void Graphu64_MultiplyAffineMatrices(float *out, const float *part, const float *parent) {
    (void)part;
    if (s_multiplied < PARTS) { /* the twist multiplies again after the part itself */
        if (s_multiplied == 0 || out != s_current[s_multiplied - 1]) {
            s_current[s_multiplied] = out;
            s_parent[s_multiplied] = parent;
            ++s_multiplied;
        }
    }
    memset(out, 0, 16 * sizeof *out);
}
/* The axis follows the angle and is not read. */
void Graphu64_BuildAxisAngleMatrix(float *out, float angle);
void Graphu64_BuildAxisAngleMatrix(float *out, float angle) {
    s_angle = angle;
    ++s_twists;
    memset(out, 0, 16 * sizeof *out);
}

static void idle_pose(float (*matrix)[4], struct Shared_PoseContext *context) {
    (void)matrix;
    (void)context;
}

extern s32 Gobjinst_BuildActorPose(LevelActor *actor, void *modelPack, void *model);

static void build(const signed char parents[PARTS], unsigned char twist_step) {
    static unsigned char definition[0x200];
    static LevelActor actor;
    const int stride = STRIDE, count = PARTS;
    memset(s_table, 0, sizeof s_table);
    memcpy(s_table, &stride, sizeof stride);
    memcpy(s_table + 4, &count, sizeof count);
    for (int i = 0; i < PARTS; ++i)
        s_table[8 + i * STRIDE + 0x64] = (unsigned char)parents[i];
    memset(&actor, 0, sizeof actor);
    actor.definition = definition;
    actor.flags = 8;
    actor.behavior.state12 = twist_step;
    actor.behavior.state14[0] = 2;
    actor.behavior.state14[1] = 1;
    actor.behavior.state14[2] = -1;
    actor.behavior.state14[3] = -1;
    actor.behavior.updateAngle = idle_pose;
    s_multiplied = 0;
    s_twists = 0;
    Test_Check(Gobjinst_BuildActorPose(&actor, s_table, NULL) == 1, "the pose is built");
    Test_Check(s_multiplied == PARTS, "each part is posed");
}

extern void Gobjinst_PoseForPicture(bool on);

static bool s_authored = true; /* the step ends an authored frame */

bool Game_AuthoredFrameDue(void);
bool Game_AuthoredFrameDue(void) {
    return s_authored;
}

/* A pose with attachments, ribbons and a hit twist, built by the step or for a picture alone. Gives the twist steps left. */
static int build_lively(bool picture) {
    static unsigned char definition[0x200];
    static LevelActor actor;
    const int stride = STRIDE, count = PARTS;
    memset(s_table, 0, sizeof s_table);
    memcpy(s_table, &stride, sizeof stride);
    memcpy(s_table + 4, &count, sizeof count);
    memset(&actor, 0, sizeof actor);
    actor.definition = definition;
    actor.flags = 8;
    actor.renderFlags = 1;
    actor.state13B = 1;
    actor.behavior.handle = -1;
    actor.behavior.state12 = 5;
    actor.behavior.state14[0] = 2;
    actor.behavior.state14[1] = 1;
    actor.behavior.updateAngle = idle_pose;
    s_randoms = s_effects = s_ribbons = s_twists = 0;
    Gobjinst_PoseForPicture(picture);
    Test_Check(Gobjinst_BuildActorPose(&actor, s_table, NULL) == 1, "the pose is built");
    Gobjinst_PoseForPicture(false);
    return actor.behavior.state12;
}

/* The seams of the actor draw. The view holds what reaches under a height of 100. */
IDLE(Geometry_InvalidateMaterialKeys)
IDLE(TextLoad_ResetTextureCache)
IDLE(Graphu64_TransformBoundingBox)

GameSession g_gameSession;
static int s_drawn;
static int s_marked_draws;
static bool s_elevated;

void *GetPackSection(void *table, s32 index);
void *GetPackSection(void *table, s32 index) {
    (void)table;
    (void)index;
    return s_table;
}
void *Gobjinst_RequestAnimatedModelVariant(LevelActor *actor, s32 variant);
void *Gobjinst_RequestAnimatedModelVariant(LevelActor *actor, s32 variant) {
    static void *pack = s_table;
    (void)actor;
    (void)variant;
    return (void *)&pack;
}
s32 Visdata_TestBoxAgainstFrustum(void *planes, void *box);
s32 Visdata_TestBoxAgainstFrustum(void *planes, void *box) {
    (void)planes;
    return ((const f32 *)box)[1] < 100.0f;
}
static int s_shadow_quality = R_SHADOW_LOW;
int R_LightsShadowQuality(void) {
    return s_shadow_quality;
}
void R_ModelElevated(bool on);
void R_ModelElevated(bool on) {
    s_elevated = on;
}

static void counting_draw(LevelActor *actor, struct Dest *behavior, struct ActorRenderSettings *settings) {
    (void)actor;
    (void)behavior;
    (void)settings;
    ++s_drawn;
    s_marked_draws += s_elevated ? 1 : 0;
}

extern void Gobjinst_DrawVisibleCachedActor(LevelActor *object, GameplayCamera *camera);

static void draw_above_view(u16 type, f32 height) {
    static s32 definition[0x80];
    static LevelActor actor;
    static GameplayCamera camera;
    definition[0] = 2;
    memset(&actor, 0, sizeof actor);
    actor.definition = definition;
    actor.type = type;
    actor.flags = 0x42200; /* in play, shown, and posed already */
    actor.bounds.min.y = height;
    actor.bounds.max.y = height + 25.0f;
    actor.behavior.draw = counting_draw;
    s_drawn = 0;
    s_marked_draws = 0;
    Gobjinst_DrawVisibleCachedActor(&actor, &camera);
}

/* Draws a fighter beside the view that no step has posed, with attachments, a ribbon and a hit twist, and checks that the
 * match reads the same fighter afterwards. */
static void draw_beside_view(int shadow_quality) {
    static unsigned char before[sizeof(LevelActor)];
    static s32 definition[0x80];
    static LevelActor actor;
    static GameplayCamera camera;
    const int stride = STRIDE, count = PARTS;
    memset(s_table, 0, sizeof s_table);
    memcpy(s_table, &stride, sizeof stride);
    memcpy(s_table + 4, &count, sizeof count);
    definition[0] = 1;
    memset(&actor, 0, sizeof actor);
    actor.definition = definition;
    actor.flags = 0x42008; /* in play and shown */
    actor.bounds.min.y = 350.0f;
    actor.bounds.max.y = 450.0f;
    actor.eyeHeight = 3.0f;
    actor.renderFlags = 1;
    actor.state13B = 1;
    actor.behavior.handle = -1;
    actor.behavior.state12 = 5;
    actor.behavior.state14[0] = 2;
    actor.behavior.state14[1] = 1;
    actor.behavior.updateAngle = idle_pose;
    actor.behavior.draw = counting_draw;
    s_randoms = s_effects = s_ribbons = s_drawn = 0;
    s_shadow_quality = shadow_quality;
    memcpy(before, &actor, sizeof before);
    Gobjinst_DrawVisibleCachedActor(&actor, &camera);
    Test_Check(memcmp(before, (const unsigned char *)&actor, sizeof before) == 0, "the match reads the same fighter");
    Test_Check(s_randoms == 0 && s_effects == 0 && s_ribbons == 0, "it draws no number and sends nothing");
}

int main(int argc, char **argv) {
    const char *name = argc > 1 ? argv[1] : "";
    const signed char chain[PARTS] = {-1, 0, 1};
    if (strcmp(name, "bone_parent") == 0) {
        /* A parent at or after its part, or below the root, is not posed yet or lies outside the
         * matrices. */
        const signed char broken[PARTS] = {-1, 100, -90};
        build(broken, 0);
        const float *root = s_parent[0];
        for (int i = 0; i < PARTS; ++i)
            Test_Check((uintptr_t)s_parent[i] >= (uintptr_t)root &&
                           (uintptr_t)s_parent[i] < (uintptr_t)s_current[i],
                       "a bone parent is the root or an earlier part");
        build(chain, 0);
        Test_Check(s_parent[1] == s_current[0] && s_parent[2] == s_current[1],
                   "a sound chain keeps its parents");
    } else if (strcmp(name, "twist_step") == 0) {
        build(chain, 25);
        Test_Check(s_twists == 2 && fabsf(s_angle - 0.8f * 0.5f * 0.3f * 4.0f) < 1e-6f,
                   "the first twist step reads the first curve entry");
        Test_Check(sizeof g_boneTwistImpulseCurve / sizeof g_boneTwistImpulseCurve[0] == 25,
                   "the curve holds one entry for each twist step");
        build(chain, 1);
        Test_Check(s_twists == 2 && fabsf(s_angle - -0.017661f * 0.5f * 0.3f * 4.0f) < 1e-7f,
                   "the last twist step reads the last curve entry");
    } else if (strcmp(name, "picture_pose") == 0) {
        Test_Check(build_lively(false) == 4 && s_effects == 1 && s_ribbons == 1, "a step counts the twist and sends effects");
        const int twists = s_twists;
        s_authored = false;
        Test_Check(build_lively(false) == 5 && s_twists == twists, "a step inside an authored frame shows the twist and does not count it");
        s_authored = true;
        Test_Check(build_lively(true) == 5 && s_twists == twists, "a picture shows the twist and does not count it");
        Test_Check(s_effects == 0 && s_ribbons == 0 && s_randoms == 0, "a picture sends nothing and draws no number");
    } else if (strcmp(name, "platform_casts") == 0) {
        draw_above_view(1602, 550.0f);
        Test_Check(s_drawn == 1 && s_marked_draws == 1 && !s_elevated,
                   "a platform over the view casts into it, marked as elevated");
        draw_above_view(1602, 700.0f);
        Test_Check(s_drawn == 0, "a platform too high to reach the view is left out");
        draw_above_view(1601, 550.0f);
        Test_Check(s_drawn == 0, "another actor of that kind casts nothing from there");
    } else if (strcmp(name, "shadow_only") == 0) {
        draw_beside_view(R_SHADOW_OFF);
        Test_Check(s_drawn == 0, "without shadows a fighter beside the view is left out");
        for (int quality = R_SHADOW_LOW; quality <= R_SHADOW_HIGH; ++quality) {
            draw_beside_view(quality);
            Test_Check(s_drawn == 1, "with shadows it casts into the view");
        }
    } else {
        Test_Check(0, "unknown case");
    }
    return 0;
}

#else

#include "game/include/COMMON/GAME_SESSION.H"
#include "game/include/COMMON/PROBE.H"
#include "game/include/COMMON/SHAREDPLAYER.H"

extern CQuatern Gobjinst_BuildTargetAimOrientation(char *actor, CVector3 point);
extern CQuatern Gobjinst_BuildActorDirectionTilt(LevelActor *input);
extern f32 Gobjinst_GetActorHeight(LevelActor *actor);
extern void GameObject_BuildQuaternionTranslationMatrix(f32 *m, f32 *q, f32 *t);
extern s32 Gobjinst_FindNearestBoneBounds(char *obj, CVector3 point, struct Shield *out);

static bool near(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

static bool is(CQuatern q, float x, float y, float z, float w) {
    return near(q.x, x) && near(q.y, y) && near(q.z, z) && near(q.w, w);
}

static Resource_u1 s_definition;
static SharedPlayer s_target;

/* One player at the origin, the only candidate the aim can find. */
static void place_target(float eye_height) {
    s_definition.value1C = 0.0f;
    s_target.actor.definition = &s_definition;
    s_target.actor.eyeHeight = eye_height;
    g_gameSession.menu[0].m_ActiveList.head = (void *)&s_target;
}

static CQuatern aim_from(float x, float y, float z) {
    const CVector3 point = {x, y, z};
    return Gobjinst_BuildTargetAimOrientation(NULL, point);
}

static CQuatern tilt_to(float x, float y, float z) {
    static LevelActor actor;
    actor.kind = 1;
    actor.floorDirection.x = x;
    actor.floorDirection.y = y;
    actor.floorDirection.z = z;
    return Gobjinst_BuildActorDirectionTilt(&actor);
}

int main(int argc, char **argv) {
    const char *name = argc > 1 ? argv[1] : "";
    const float half = 0.70710678f;
    if (strcmp(name, "aim_non_finite") == 0) {
        place_target(NAN);
        Test_Check(is(aim_from(0.0f, 0.0f, -3.0f), 0, 0, 0, 1),
                   "a NaN target height turns nothing");
        place_target(INFINITY);
        Test_Check(is(aim_from(0.0f, 0.0f, -3.0f), 0, 0, 0, 1),
                   "an infinite target height turns nothing");
    } else if (strcmp(name, "aim_coincident") == 0) {
        place_target(0.0f);
        Test_Check(is(aim_from(0.0f, 0.0f, 0.0f), 0, 0, 0, 1),
                   "a target on the point turns nothing");
    } else if (strcmp(name, "aim_behind") == 0) {
        place_target(0.0f);
        Test_Check(is(aim_from(0.0f, 0.0f, 3.0f), 0, 1, 0, 0),
                   "a target straight behind is a half turn about up");
    } else if (strcmp(name, "aim_side") == 0) {
        place_target(0.0f);
        Test_Check(is(aim_from(-3.0f, 0.0f, 0.0f), 0, half, 0, half),
                   "a target to the side is a quarter turn");
        Test_Check(is(aim_from(0.0f, 0.0f, -3.0f), 0, 0, 0, 1), "a target ahead turns nothing");
    } else if (strcmp(name, "tilt_non_finite") == 0) {
        Test_Check(is(tilt_to(NAN, 1.0f, 0.0f), 0, 0, 0, 1), "a NaN floor direction tilts nothing");
        Test_Check(is(tilt_to(0.0f, INFINITY, 0.0f), 0, 0, 0, 1),
                   "an infinite floor direction tilts nothing");
        const CQuatern q = tilt_to(1.0f, 1.0e15f, 0.0f);
        Test_Check(isfinite(q.x) && isfinite(q.w),
                   "a huge floor direction stays inside the arc cosine table");
    } else if (strcmp(name, "tilt_degenerate") == 0) {
        Test_Check(is(tilt_to(0.0f, 0.0f, 0.0f), 0, 0, 0, 1), "no floor direction tilts nothing");
        Test_Check(is(tilt_to(0.0f, -1.0f, 0.0f), 0, 0, 0, 1),
                   "a direction with no tilt axis tilts nothing");
    } else if (strcmp(name, "tilt_floor") == 0) {
        Test_Check(is(tilt_to(0.0f, 1.0f, 0.0f), 0, 0, 0, 1), "a flat floor tilts nothing");
        Test_Check(is(tilt_to(1.0f, 0.0f, 0.0f), 0, 0, -half, half),
                   "a wall tilts by its whole slope");
    } else if (strcmp(name, "neighbours") == 0) {
        f32 quaternion[4] = {0, 0, 0, 1}, translation[3] = {1, 2, 3}, matrix[16];
        GameObject_BuildQuaternionTranslationMatrix(matrix, quaternion, translation);
        Test_Check(matrix[0] == 1.0f && matrix[5] == 1.0f && matrix[10] == 1.0f &&
                       matrix[14] == 3.0f,
                   "the identity rotation keeps the translation");

        static LevelActor actor;
        static Resource_u1 definition;
        definition.kind = 99;
        actor.definition = &definition;
        Test_Check(Gobjinst_GetActorHeight(&actor) == 0.0f, "an unknown actor kind has no height");

        struct Shield shield;
        const CVector3 point = {0, 0, 0};
        Test_Check(Gobjinst_FindNearestBoneBounds((char *)&actor, point, &shield) == 0,
                   "an actor with no bone matrices has no hit box");
    } else {
        Test_Check(0, "unknown case");
    }
    return 0;
}

#endif

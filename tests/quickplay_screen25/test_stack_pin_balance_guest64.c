/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every stack-local n64c_guest_pin call in GOBJINST_BUILDACTORPOSE.c, GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c,
 * PARTICLE_SPAWNCHILDEFFECT.c, and PLTFMCOL.c must be paired with n64c_guest_unpin on all exit paths so
 * long multi-match sessions never leak slots from the 2048-entry guest pin table. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "gbi.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "ANIM/RAY180.H"

extern s32 Gobjinst_BuildActorPose(Shared_PoseActor *actor, void *modelPack, s32 model);
extern void Gobjinst_DrawVisibleCachedActor(void *object, void *camera);
extern s32 Particle_SpawnEffectGroup(EffectSystem *sys, EffectActor *source, EffectActor *owner, s32 *refCount,
                                     s32 followTarget, s32 kind, CVector3 inheritedVelocity, CQuatern rotation,
                                     CVector3 pos, CVector3 *aim, s32 requestedMode, s32 spawnFlags);
extern void Particle_SpawnChildEffect(ParticleChildEffectActorView *actor, s32 model, s32 spawnMode, s32 flags);
extern void CPlatformCollision_PushActorFromBox(ActorCPlatformCollisionPushActorFromBox *actor,
                                                PlatformCollisionEntryOwner *owner, RayCornerBounds *bounds,
                                                SurfaceHit *query, CollisionProbe *input);
extern void CPlatformCollision_PushActorFromCylinder(ActorCPlatformCollisionPushActorFromBox *actor,
                                                     PlatformCollisionEntryOwner *owner, RayCornerBounds *bounds,
                                                     SurfaceHit *query, CollisionProbe *input);
extern void CPlatformCollision_LiftActorToSurface(PlatformSavedCollisionQueryView *actor, void *owner,
                                                  InputCPlatformCollisionLiftActorToSurface *input, SurfaceHit *query);

/* Pin-table tracker: asserts every pin is paired with a matching unpin. */
enum { PIN_CAP = 64 };
static void *pin_slots[PIN_CAP];
static int total_pins;
static int active_pins;

static const void *guest_slots[128];
static unsigned guest_slot_count;

static void *guest_to_host_answer;
static int draw_callback_calls;

unsigned int n64c_guest_pin(void *host)
{
    assert(host != NULL);
    for (unsigned i = 0; i < PIN_CAP; ++i)
        if (pin_slots[i] == host) return 0xCE000000u | (i + 1u);
    for (unsigned i = 0; i < PIN_CAP; ++i) {
        if (!pin_slots[i]) {
            pin_slots[i] = host;
            ++total_pins;
            ++active_pins;
            return 0xCE000000u | (i + 1u);
        }
    }
    assert(!"pin table full in test");
    return 0u;
}

void n64c_guest_unpin(unsigned int token)
{
    if ((token & 0xFF000000u) != 0xCE000000u) return;
    unsigned idx = token & 0x00FFFFFFu;
    assert(idx >= 1u && idx <= PIN_CAP && pin_slots[idx - 1u] != NULL);
    pin_slots[idx - 1u] = NULL;
    --active_pins;
}

unsigned int n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    for (unsigned i = 0; i < PIN_CAP; ++i)
        if (pin_slots[i] == host) return 0xCE000000u | (i + 1u);
    for (unsigned i = 0; i < guest_slot_count; ++i)
        if (guest_slots[i] == host) return 0x80100000u + (i << 3);
    assert(guest_slot_count < sizeof guest_slots / sizeof guest_slots[0]);
    guest_slots[guest_slot_count] = host;
    return 0x80100000u + (guest_slot_count++ << 3);
}

void *n64c_guest_pointer(unsigned int word)
{
    if ((word & 0xFF000000u) == 0xCE000000u) {
        unsigned idx = word & 0x00FFFFFFu;
        return (idx >= 1u && idx <= PIN_CAP) ? pin_slots[idx - 1u] : NULL;
    }
    if (word < 0x80100000u || (word & 7u)) return NULL;
    unsigned idx = (word - 0x80100000u) >> 3;
    return idx < guest_slot_count ? (void *)guest_slots[idx] : NULL;
}

void *n64c_guest_to_host(unsigned int word, unsigned int bytes)
{
    (void)word;
    (void)bytes;
    return guest_to_host_answer;
}

static void fake_draw_callback(void *obj, void *flags, void *ctx)
{
    (void)obj;
    (void)flags;
    (void)ctx;
    assert(active_pins > 0 && "offset pin must remain live during object->draw");
    ++draw_callback_calls;
}

void (*n64c_callback_resolve(unsigned int token))(void)
{
    if (token == 0xCA000001u) return (void (*)(void))fake_draw_callback;
    return NULL;
}

unsigned int n64c_callback_register(void (*fn)(void))
{
    (void)fn;
    return 0xCA000001u;
}

/* Globals for linked units. */
Shared_World g_world;
GameSession g_gameSession;
N64cGuestPtr g_displayListCursor;
N64cGuestPtr g_collisionCurrentActor;
char g_currentActorInstance[256];
char g_actorParticleEffectSystem[256];
char g_actorParticleScene;
char g_dynamicLightPool;
char g_effectCallbackFlags[4096];
char g_effectRenderDefaults[256];
char g_frontendScreenStatus[4096];
char g_gameSettings[4096];
char g_gameplayCameraList[256];
s32 g_lightingBufferIndex;
f32 g_particleAngularVelocityScale;
f32 g_particleInitialMotionValue;
f32 g_particleInitialVelocityScale;
f32 g_particleGravityStep;
f32 g_particleMotionStep;
CVector3 g_particleZeroVector;
struct Shared_GlobalRuntimeState g_transientPlayerList;
char g_actorMatrixPool;
struct { u32 start; u32 elapsed; } g_actorPoseTiming;
s32 g_actorRotationBlendAndResourceTuning[8];
char s_actorModelVariantResourceTag[16];
f32 g_platformCollisionHeightClearance;
f32 g_platformCollisionHeightOffsets[4];
#undef g_playerCollisionProbe
_Alignas(CollisionProbeState) unsigned char g_playerCollisionProbe[sizeof(CollisionProbeState)];
#define g_playerCollisionProbe STORAGE_VIEW(g_playerCollisionProbe, CollisionProbeState)
char g_supportingPlatformCollisionQuery[64];
f32 g_turretAimSine;

static struct { s32 count; u8 pad[128]; } fake_part_table;
static struct { s32 count; u8 entries[64]; } fake_effect_block;
static N64cGuestPtr fake_mem_handle;
static Gfx fake_dl[32];
static u32 fake_out_buf[64];

/* Stubs for GOBJINST_BUILDACTORPOSE.c. */
void *SetN64_GetPackSection(void *pack, s32 section)
{
    (void)pack;
    if (section == 5) return &fake_part_table;
    return &fake_effect_block;
}
s32 Map_ReserveEntries(void *pool, s32 count) { (void)pool; (void)count; return 0x80200000; }
void *Cache_RequestResource(s32 a, u32 b, u32 c, u32 d, u32 e, s32 f, void *g, const char *h, u32 i)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i;
    return &fake_mem_handle;
}
void Cache_UnlockResource(s32 a, void *b) { (void)a; (void)b; }
void Gastate_SwitchRequestedAnimation(void *a, s32 b, s32 c, s32 d, s32 e, s32 f)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
}
s32 Gastate_IsAnimationResourceRetained(void *a) { (void)a; return 1; }
void Gastate_PrepareAnimationFrames(void *a, void *b, void *c) { (void)a; (void)b; (void)c; }
void Gastate_ReleaseAnimationResource(void *a) { (void)a; }
s32 Cinema_IsSequenceInWindow(void) { return 0; }
u32 osGetCount(void) { return 0; }
void CopyMatrix(void *dst, void *src) { (void)dst; (void)src; }
void Fx_AddActorRibbonSamples(void *a, s32 b, void *c) { (void)a; (void)b; (void)c; }
void Ghot_DispatchAttachmentEffects(void *a, s32 b, void *c, void *d, void *e)
{
    (void)a; (void)b; (void)c; (void)d; (void)e;
}
f32 Gobjinst_GetActorHeight(void *a) { (void)a; return 1.0f; }
f32 Gobjinst_GetActorRadius(void *a) { (void)a; return 1.0f; }
f32 InstHdr_GetActorReach(void *a) { (void)a; return 1.0f; }
f32 InstHdr_GetActorBaseOffset(void *a) { (void)a; return 0.0f; }
void Scene_SampleWorldLighting(void *a, void *b, void *c) { (void)a; (void)b; (void)c; }
void Geometry_InvalidateMaterialKeys(void) {}
void TextLoad_ResetTextureCache(void) {}
void *Gobjinst_RequestAnimatedModelVariant(void *obj, s32 key) { (void)obj; (void)key; return &fake_mem_handle; }
s32 Visdata_TestBoxAgainstFrustum(void *a, void *b) { (void)a; (void)b; return 1; }
void Graphu64_TransformBoundingBox(f32 a[4][4], ModelBoundingBox *b, ModelBoundingBox *c)
{
    (void)a; (void)b; (void)c;
}
void Graphu64_ConvertMatrixToFloat(void *a, void *b) { (void)a; (void)b; }
void Graphu64_ConvertMatrixToFixed(void *a, void *b) { (void)a; (void)b; }
void Graphu64_MultiplyAffineMatrices(void *a, void *b, void *c) { (void)a; (void)b; (void)c; }
void Graphu64_InterpolateQuaternionArc(void *a, f32 b, void *c, void *d) { (void)a; (void)b; (void)c; (void)d; }
s32 Graphu64_NextRandom(void) { return 0; }
void n64c_anim_token_bone(void) {}
void n64c_anim_token_initial_position(void) {}
void n64c_anim_token_initial_rotation(void) {}
void n64c_anim_token_rotation(void) {}
void n64c_anim_token_translation(void) {}
u32 n64c_f32_to_u32(f32 value) { return (u32)(s32)value; }
s32 g_gameFrameCounter;
f32 g_boneTwistImpulseCurve[16];
void Graphu64_BuildAxisAngleMatrix(void) {}
void Gobjinst_ApplyTimedMatrixWobble(void) {}
f32 Graphu64_GetTrianglePlaneHeight(void) { return 0.0f; }
void Gobjinst_ApplyImpactBoneTwist(void) {}
s32 g_playerWeaponClassMode;
CVector3 g_particleSharedInitialDirection;
s32 CCollision_TestRayCylinder(void) { return 0; }

/* Stubs for GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c & PARTICLE_SPAWNCHILDEFFECT.c. */
s32 Defs_FindSortedGroupRange(void *a, s32 b, s32 c, s32 *d, s32 *e)
{
    (void)a; (void)b; (void)c; (void)d; (void)e;
    assert(active_pins > 0 && "target pin must remain live during Particle_SpawnEffectGroup");
    return 0;
}
CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *d) { CQuatern q = {0, 0, 0, 1}; (void)d; return q; }
void BuildRollMatrix(f32 *m, f32 a) { (void)m; (void)a; }
void Graphu64_TransformPoint(f32 *m, CVector3 *in, CVector3 *out) { (void)m; *out = *in; }
void *Particle_ParentTransform(void *a, s32 b) { (void)a; (void)b; return NULL; }
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b)
{
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}
void BuildDirectionMatrix(void) {}
void Fx_AttachActorRibbon(void) {}
void GameObject_ResetActorMotion(void) {}
void Gdynlight_AllocateWorldLight(void) {}
void Gobjinst_BuildTargetAimOrientation(void) {}
void Graphu64_BuildScaleMatrix(void) {}
void Graphu64_BuildTranslationMatrix(void) {}
void Graphu64_IdentityMatrix(void) {}
void Graphu64_InvertAffineMatrix(void) {}
void Graphu64_NormalizeVec3(void) {}
void Graphu64_ScaleVector(void) {}
void Graphu64_SubtractVectors(void) {}
void Graphu64_TransformDirection(void) {}
void Gregion_DarkenColor(void) {}
void Gregion_DesaturateColor(u8 a, u8 b, u8 c, u8 d, u8 *e, u8 *f, u8 *g)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g;
}
void Gregion_ShiftColorHue(void) {}
void List_AppendIntrusive(void) {}
void List_InsertBeforeIntrusive(void) {}
void List_PrependIntrusive(void) {}
void List_RemoveIntrusive(void) {}
void MatrixFromQuaternion(void) {}
void Menu_ExpandFloatHighWord(void) {}
void Particle_Attach(void) {}
void Particle_BuildMatrix(void) {}
void Particle_PlayAttachedSound(void) {}
void Particle_Release(void) {}
void Playerai_StartTransitionState(void) {}
void Rumble_SamplePackedFloatRange(void) {}
void ScaleMatrixLocal(void) {}
void SoundElement_PlaySoundAtPosition(void) {}
void Textload_LocateTextureResource(void) {}
void TranslateMatrix(void) {}

/* Stubs for PLTFMCOL.c. */
void Plane_BuildBoxFace0(void *a, void *b) { (void)a; (void)b; }
void Plane_BuildBoxFace1(void *a, void *b) { (void)a; (void)b; }
void Plane_BuildBoxFace2(void *a, void *b) { (void)a; (void)b; }
void Plane_BuildBoxFace3(void *a, void *b) { (void)a; (void)b; }
void Plane_BuildBoxFace4(void *a, void *b) { (void)a; (void)b; }
void Plane_BuildBoxFace5(void *a, void *b) { (void)a; (void)b; }
s32 CCollision_TestSegmentPolygon(void *a, void *b, s32 c) { (void)a; (void)b; (void)c; return 1; }
s32 CCollision_TestSegmentDisk(void *a, void *b, void *c, f32 d, s32 e)
{
    (void)a; (void)b; (void)c; (void)d; (void)e;
    return 1;
}
f32 CCollision_GetSurfaceHeight(void *a, f32 b, f32 c) { (void)a; (void)b; (void)c; return 5.0f; }
s32 Unicol_SweepActorMotion(void *a, CVector3 b, CVector3 c, void *d, f32 e, f32 f, f32 g, f32 h)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
    assert(active_pins > 0 && "collision pin must remain live during Unicol_SweepActorMotion");
    return 0;
}

static void check_balanced(const char *label, int before_total)
{
    assert(total_pins > before_total && "expected site to exercise n64c_guest_pin");
    if (active_pins != 0) {
        fprintf(stderr, "FAIL %s: active_pins=%d after return\n", label, active_pins);
        assert(active_pins == 0);
    }
}

int main(void)
{
    /* 1. Gobjinst_BuildActorPose: early return (!out) and normal return. */
    Shared_PoseActor pose_actor;
    Shared_PoseModel pose_model;
    memset(&pose_actor, 0, sizeof pose_actor);
    memset(&pose_model, 0, sizeof pose_model);
    GUEST_SET(pose_actor.model, &pose_model);
    fake_part_table.count = 0;

    int before = total_pins;
    guest_to_host_answer = NULL;
    assert(Gobjinst_BuildActorPose(&pose_actor, &fake_part_table, 0) == 0);
    check_balanced("Gobjinst_BuildActorPose early return", before);

    before = total_pins;
    guest_to_host_answer = fake_out_buf;
    assert(Gobjinst_BuildActorPose(&pose_actor, &fake_part_table, 0) == 1);
    check_balanced("Gobjinst_BuildActorPose normal return", before);

    /* 2. Gobjinst_DrawVisibleCachedActor (offset pin at line 1069). */
    u8 scene_obj[0x2A0];
    u8 fake_cam[0x100];
    memset(scene_obj, 0, sizeof scene_obj);
    memset(fake_cam, 0, sizeof fake_cam);
    *(u32 *)(scene_obj + 0x100) = 0x40000u | 0x2000u | 0x200000u | 0x200u; /* flags */
    *(u32 *)(scene_obj + 0x27C) = 0xCA000001u; /* draw callback token */
    GUEST_SET(g_displayListCursor, &fake_dl[0]);
    draw_callback_calls = 0;

    before = total_pins;
    Gobjinst_DrawVisibleCachedActor(scene_obj, fake_cam);
    assert(draw_callback_calls == 1);
    check_balanced("Gobjinst_DrawVisibleCachedActor", before);

    /* 3. Particle_SpawnEffectGroup (GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c:285). */
    EffectSystem sys;
    CVector3 zero_v = { 0.0f, 0.0f, 0.0f };
    CQuatern id_q = { 0.0f, 0.0f, 0.0f, 1.0f };
    memset(&sys, 0, sizeof sys);
    g_transientPlayerList.frozen = 0;

    before = total_pins;
    Particle_SpawnEffectGroup(&sys, NULL, NULL, NULL, 0, 1, zero_v, id_q, zero_v, NULL, 0, 0);
    check_balanced("Particle_SpawnEffectGroup", before);

    /* 4. Particle_SpawnChildEffect (PARTICLE_SPAWNCHILDEFFECT.c:214). */
    ParticleChildEffectActorView child_actor;
    ActorDefinitionFlagsView child_def;
    memset(&child_actor, 0, sizeof child_actor);
    memset(&child_def, 0, sizeof child_def);
    GUEST_SET(child_actor.def, &child_def);
    child_actor.offsetX = 1.0f;
    g_transientPlayerList.frozen = 1; /* short-circuit inner Particle_SpawnEffectGroup */

    before = total_pins;
    Particle_SpawnChildEffect(&child_actor, 1, 0, 0);
    check_balanced("Particle_SpawnChildEffect", before);

    /* 5. PLTFMCOL.c: PushActorFromBox, PushActorFromCylinder, LiftActorToSurface. */
    ActorCPlatformCollisionPushActorFromBox plat_actor;
    PlatformCollisionEntryOwner plat_owner;
    ActorDefinitionHeader plat_entries;
    RayCornerBounds plat_bounds;
    SurfaceHit plat_query;
    CollisionProbe plat_input;
    memset(&plat_actor, 0, sizeof plat_actor);
    memset(&plat_owner, 0, sizeof plat_owner);
    memset(&plat_entries, 0, sizeof plat_entries);
    memset(&plat_bounds, 0, sizeof plat_bounds);
    memset(&plat_query, 0, sizeof plat_query);
    memset(&plat_input, 0, sizeof plat_input);
    GUEST_SET(plat_owner.entries, &plat_entries);
    plat_actor.movement.y = 1.0f;

    before = total_pins;
    CPlatformCollision_PushActorFromBox(&plat_actor, &plat_owner, &plat_bounds, &plat_query, &plat_input);
    check_balanced("CPlatformCollision_PushActorFromBox", before);

    before = total_pins;
    CPlatformCollision_PushActorFromCylinder(&plat_actor, &plat_owner, &plat_bounds, &plat_query, &plat_input);
    check_balanced("CPlatformCollision_PushActorFromCylinder", before);

    PlatformSavedCollisionQueryView lift_actor;
    InputCPlatformCollisionLiftActorToSurface lift_input;
    memset(&lift_actor, 0, sizeof lift_actor);
    memset(&lift_input, 0, sizeof lift_input);

    before = total_pins;
    CPlatformCollision_LiftActorToSurface(&lift_actor, &plat_owner, &lift_input, &plat_query);
    check_balanced("CPlatformCollision_LiftActorToSurface", before);

    puts("test_stack_pin_balance_guest64: ok");
    return 0;
}

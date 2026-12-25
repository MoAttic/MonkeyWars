/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "SCENE/SIMPLE_INSTANCE_RECORD.H"
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "test_check.h"

s32 Statinst_UpdateDistanceFade(void *prop, void *camera);
void Statinst_DispatchAttachmentEvents(void *object, s32 all);
void Statinst_InitializePlacedProp(PlacedProp *prop, PackedPlacedPropDefinition *record, s32 owner,
                                   char *segments, f32 spacing);
void Statinst_InitPlacedProp(PlacedProp *prop, PlacedPropRecord *record, s32 owner, char *segments);
void Simple_InitSimpleInstance(StaticObject *inst, CROMSimpleInstance *rec, s32 owner,
                               char *segments);
void Particle_RecycleReleasedEffects(void *recycleSystem);
s32 Particle_HasKindZeroEntry(LevelActor *obj);

Shared_World g_world;
int g_gameFrameCounter;
int g_staticObjectResourceSerial;
int g_defaultCameraSurfaceType = 7;
const char g_statObjectIndexText[] = "stat object index";
char s_staticPropResourceTag[] = "static prop";
char g_actorParticleScene;
f32 g_particlePitchMatrixScratch[16];
f32 g_particleYawMatrixScratch[16];
EffectDefinitionBounds g_defaultEffectDefinition;
Shared_ParticleLighting g_playerModelLighting[1];
WeaponRecord *g_weaponInfoByType[22];

/* The model resource and attachment table the dispatch walks. */
static s32 s_modelWord;
static s32 *s_modelPointer = &s_modelWord;
static void *s_tableData;
static s32 s_tableSize;
static void *s_tableHandle;
static int s_resourceRequests;
static int s_delivered;
static int s_unlocked;
static PropGeometry s_geometry;

void *Cache_RequestResource(s32, u32, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    if (s_resourceRequests++ == 0) {
        return (void *)&s_modelPointer;
    }
    s_tableHandle = s_tableData;
    return (void *)&s_tableHandle;
}
void Cache_UnlockResource(void *pool, void *resource) {
    s_unlocked++;
}
s32 LocatePackSection(void *directory, s32 bank, s32 section, s32 *sizeOut) {
    *sizeOut = s_tableSize;
    return 1;
}
void Graphu64_TransformPoint(void *matrix, void *in, void *out) {
    memcpy(out, in, 12);
}
void Events_DeliverContactEffect(void *source, void *target, s32 effect, s32 delay,
                                 CVector3 position, ContactEffectStyle payload) {
    s_delivered++;
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}
u32 Game_F32ToU32(f32 value) {
    return value >= 0.0f && value < 4294967040.0f ? (u32)value : 0x7FFFFFFFu;
}

void Insthdr_ResetInstanceRenderIndices(PlacedProp *prop) {}
void *Scene_GetActorDefinition(void *world, s32 index) {
    return &s_geometry;
}
void BuildYawMatrix(void *matrix, f32 angle) {
    memset(matrix, 0, 64);
}
void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz) {}
void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z) {}
void SwapMatrixUpForward(void *matrix) {}
void CopyMatrix(void *out, void *in) {
    memcpy(out, in, 64);
}
void Graphu64_ConvertMatrixToFixed(void *in, void *out) {}
void Graphu64_NormalizeQuaternion(f32 *rotation) {}
void MatrixFromQuaternion(f32 *quaternion, f32 *matrix) {
    memset(matrix, 0, 64);
}
f32 Gobjinst_GetActorHeight(void *instance) {
    return 2.0f;
}
void BuildDirectionMatrix(void *matrix, CVector3 *direction) {}
f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z) {
    return 0.0f;
}
CQuatern *Region_GetPolygonUpQuat(CQuatern *out, Node75 *polygon) {
    return out;
}
CQuatern *Region_GetCachedUpQuat(CQuatern *out, Node75 *polygon) {
    return out;
}
f32 Region_GetTriangleEdgeAngle(void *triangle, s32 edge) {
    return 0.0f;
}
void Graphu64_MultiplyAffineMatrices(f32 *out, f32 *left, f32 *right) {}

void Particle_FinishActorEffects(void *actor) {}
void Particle_UpdateMatrix(void *particle) {}
void Fx_DetachParticleSwooshes(void *world, void *entity) {}
void Gdynlight_ReleaseLight(IntrusiveList *pool, struct CDLight_t *light) {}

/* A table of `records` attachments whose header claims `claimed`, in a block of exactly its section
 * size. */
static int dispatchTable(s32 claimed, s32 records) {
    static PlacedProp prop;
    const s32 size = 8 + records * (s32)sizeof(struct Attachment);
    s32 *table = calloc(1, (size_t)size);
    Test_Check(table != NULL, "table allocation");
    table[1] = claimed;
    s_tableData = table;
    s_tableSize = size;
    s_resourceRequests = 0;
    s_delivered = 0;
    s_unlocked = 0;
    Statinst_DispatchAttachmentEvents(&prop, 1);
    free(table);
    Test_Check(s_unlocked == 2, "both resources are released");
    return s_delivered;
}

static void testAttachmentCountStaysInItsSection(void) {
    Test_Check(dispatchTable(2, 2) == 2, "a whole table delivers every record");
    Test_Check(dispatchTable(0, 0) == 0, "an empty table delivers nothing");
    Test_Check(dispatchTable(-1, 1) == 0, "a negative count delivers nothing");
    Test_Check(dispatchTable(5, 2) == 2, "a count past the section stops at the last record");
    Test_Check(dispatchTable(INT32_MAX, 1) == 1, "a huge count stops at the last record");

    static PlacedProp prop;
    s32 *shortTable = calloc(1, 4);
    Test_Check(shortTable != NULL, "short table allocation");
    s_tableData = shortTable;
    s_tableSize = 4;
    s_resourceRequests = 0;
    s_delivered = 0;
    Statinst_DispatchAttachmentEvents(&prop, 1);
    free(shortTable);
    Test_Check(s_delivered == 0, "a section without a whole header delivers nothing");
}

static void testHugeFadePeriod(void) {
    static struct StaticModelAnimationDescriptor descriptor;
    static GameplayCamera camera;
    PlacedProp prop = {0};
    descriptor.key = 3;
    descriptor.key2 = -1;
    descriptor.period = INT32_MAX;
    prop.model = &descriptor;
    prop.fade = 8;
    camera.position.x = 10.0f;
    Test_Check(Statinst_UpdateDistanceFade(&prop, &camera) == 1,
               "the near model stays under a huge period");
    Test_Check(prop.animationTimer == 100 && prop.fade == 8,
               "the squared distance and full fade are kept");

    camera.position.x = NAN;
    Test_Check(Statinst_UpdateDistanceFade(&prop, &camera) == 1, "a NaN camera does not trap");
}

static void testPlacedPropInit(void) {
    PlacedProp prop = {0};
    PackedPlacedPropDefinition packed = {0};
    PlacedPropRecord full = {0};
    s_geometry.radius = 3.0f;

    g_staticObjectResourceSerial = 0x3FFFFE;
    packed.segment = 0xFFFF;
    packed.cellX = 2;
    packed.placement = 0x10;
    Statinst_InitializePlacedProp(&prop, &packed, 1, NULL, 4.0f);
    Test_Check(prop.segment == NULL, "segment 0xFFFF means none");
    Test_Check(prop.position.x == -8.0f, "flag 0x10 mirrors the cell");
    Test_Check(g_staticObjectResourceSerial == 0x380000,
               "the colour serial wraps before it overflows");

    full.segment = 0xFFFF;
    full.position.y = 5.0f;
    full.flags = 0x40;
    Statinst_InitPlacedProp(&prop, &full, 1, NULL);
    Test_Check(prop.segment == NULL && prop.surfaceType == 7,
               "a fixed cube takes the default surface");
    Test_Check(prop.max.y > prop.min.y && prop.position.y == 5.0f,
               "the box surrounds the position");
}

static void testSimpleInstanceInit(void) {
    StaticObject instance = {0};
    CROMSimpleInstance record = {0};
    record.variation = 0xFFFF;
    record.region = 0xFFFF;
    record.maxRadius = 1.0f;
    record.rotY = -127;
    Simple_InitSimpleInstance(&instance, &record, 1, NULL);
    Test_Check(instance.type == &g_defaultEffectDefinition.header,
               "variation 0xFFFF takes the default definition");
    Test_Check(instance.room == NULL, "region 0xFFFF means no room");
    Test_Check(isfinite(instance.angle) && instance.angle < 0.0f,
               "the signed yaw byte turns backwards");
}

static void testParticleWithoutCamera(void) {
    static Shared_Particle particle;
    particle.space = PARTICLE_ALIGN_BILLBOARD;
    Test_Check(Particle_ParentTransform(&particle, NULL) == NULL,
               "a billboard without a camera is in world space");
    particle.space = PARTICLE_ALIGN_BILLBOARD_UPRIGHT;
    Test_Check(Particle_ParentTransform(&particle, NULL) == NULL, "an upright billboard too");
    particle.space = PARTICLE_ALIGN_FLAT;
    Test_Check(Particle_ParentTransform(&particle, NULL) == g_particlePitchMatrixScratch,
               "a flat particle lies down");
}

static void testKindZeroWithEmptyRecords(void) {
    static WeaponRecord weapons[22];
    static LevelActor actor;
    for (int i = 0; i < 22; i++) {
        g_weaponInfoByType[i] = &weapons[i];
    }
    actor.modelIndex = 5;
    Test_Check(Particle_HasKindZeroEntry(&actor) == 0, "empty class lists match nothing");
    actor.modelIndex = 1063;
    Test_Check(Particle_HasKindZeroEntry(&actor) == 1, "id 1063 is always accepted");
}

static void testRecycleReturnsAnEffectOnce(void) {
    static EffectSystem system;
    Shared_Particle *effect = &system.effects[0];
    s32 references = 1;
    List_PrependIntrusive(&system.lists[1], effect);
    effect->list = &system.lists[1];
    effect->ownerId = &references;
    effect->flags = 0x100;
    Particle_RecycleReleasedEffects(&system);
    Particle_RecycleReleasedEffects(&system);
    Test_Check(references == 0, "the owner is released once");
    Test_Check(system.lists[1].head == NULL && system.free.head == (void *)effect,
               "the effect is back on the free list");
    Test_Check(effect->next == NULL && !((uint32_t)effect->flags & 0x100u),
               "the free list holds it once");
}

int main(void) {
    testHugeFadePeriod();
    testAttachmentCountStaysInItsSection();
    testPlacedPropInit();
    testSimpleInstanceInit();
    testParticleWithoutCamera();
    testKindZeroWithEmptyRecords();
    testRecycleReturnsAnEffectOnce();
    return 0;
}

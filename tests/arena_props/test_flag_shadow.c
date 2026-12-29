/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The shadow of the Capture the Flag flag. The real units spawn and draw it, and the test reads the draw they hand to the
 * renderer. The defects this guards against are a flag that is no pickup to the renderer, that names no body and so casts
 * nothing, or that stands on no contact shadow.
 */
#include <string.h>

#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/ACTOR_CALLS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "TYPES.H"
#include "WORLD/CONTACT_SHADOW.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"

#include "test_check.h"
#include "match_roles.h"

enum { FLAG = 3031, HEALTH = 0x06A6 };
static_assert(FLAG == 0x0BD7, "the pickup id of the flag");

extern void Effect_InitEffectPool(EffectSlotPool *pool);
extern void Simple_DrawCachedModel(StaticObject *object);

Shared_World g_world;
Shared_Game g_gameSettings;
EffectDefinitionBounds g_defaultEffectDefinition, g_boundedEffectDefinition;
s32 g_screenImageResourcesEnabled = 1;
s32 g_lightingBufferIndex;
float g_effectDefinitionDefaultBounds = 122.88f;

/** What one drawn object handed over. */
typedef struct Drawn {
    GeometryDraw draw;
    int sweeps, shadows;
    CVector3 base;
    void *floor;
    bool resting;
    f32 radius;
} Drawn;
static Drawn s_drawn;
static Node75 s_floor;
static void *s_resource = (void *)&s_resource;

void Geometry_DrawKeySweep(uint32_t key, const GeometryDraw *draw, int sweep, GeometryPartFilter filter,
                           void *context) {
    s_drawn.draw = *draw;
    s_drawn.sweeps++;
}
void ContactShadow_Add(CVector3 base, void *floor, bool resting, f32 radius) {
    s_drawn.shadows++;
    s_drawn.base = base;
    s_drawn.floor = floor;
    s_drawn.resting = resting;
    s_drawn.radius = radius;
}
uint32_t Geometry_ModelBlockKey(const void *pack) {
    return 1u;
}
void Geometry_BlendCurrent(GeometryDraw *draw) {}
void Geometry_PoseOwner(const void *owner) {}
void Effect_Begin(void) {}
/* No pickup of this arena gives a weapon. */
int InstHdr_GetActorType(void *prop) {
    return 0;
}
const PickupPowerupRow *Pickup_FindPowerup(s32 id) {
    return NULL;
}
void Cache_MarkResourceInUse(s32 pool, struct CacheResourceNode *resource) {}
void Cache_UnlockResource(void *pool, struct CacheResourceNode *resource) {}
void TextLoad_ResetTextureCache(void) {}
void **Simpinst_RequestModelVariant(StaticObject *object, s32 variant) {
    return &s_resource;
}
void Simpinst_BuildObjectTransform(void *object) {}
void Playerai_InitializeCompactAnimationState(void *definition) {
    memset(definition, 0, sizeof(ActorDefinitionHeader));
}
void GameObject_ResetActorMotion(void *actor) {}
void RecycleEffectNode(void *pool, void *node) {
    Test_Check(false, "a pool with free slots recycles none");
}
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id) {
    return id == FLAG ? 5 : 6;
}
s32 Scene_GetIndexedModelResource(Shared_World *world, s32 type) {
    return type;
}
void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out) {}
f32 Gobjinst_GetActorHeight(void *actor) {
    return 2.0f;
}

/** Spawns a pickup on the floor and draws it once at its full size. */
static Drawn draw_pickup(s32 id) {
    StaticObject *const object = (StaticObject *)SpawnModelEffect(
        &g_world.system11778, NULL, id, (CVector3){0.0f, 0.0f, 0.0f}, (CVector3){40.0f, 8.0f, -30.0f}, &s_floor, 0.0f);
    Test_Check(object != NULL, "the pickup spawns");
    object->scale = 0.35f;
    memset(&s_drawn, 0, sizeof s_drawn);
    Simple_DrawCachedModel(object);
    Test_Check(s_drawn.draw.matrix == object->matrices[0], "it is drawn in its own place");
    Test_Check(s_drawn.draw.caster == (uint64_t)(uintptr_t)object->matrices[0], "it is a body that casts");
    return s_drawn;
}

/** What the body draw of a carrier handed over: its draws, the matrix that names their caster and the flag's parts. */
static int s_body_draws;
static void *s_body_matrix;
static bool s_flag_part;

void Geometry_DrawResourceParts(void **resource, void *matrix, int segment, void *lights, int32_t variation,
                                const GeometryLook *look, GeometryPartFilter filter, void *context) {
    s_body_draws++;
    s_body_matrix = matrix;
    s_flag_part = filter(0x30u, 0u, context);
}

/** A carried flag is a part of its carrier's body draw, so it names the carrier's caster and takes no tile of its own.
 * This holds for a base body. A pack body draws it apart (PLAYERAI.c), with its own records. */
static void carried_flag(void) {
    Shared_PlayerSettingsRecord *const record = &g_gameSettings.playerSettings[0];
    static SharedPlayer carrier;
    static char bones[0x40];
    carrier.record = record;
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    for (unsigned carries = 0u; carries < 2u; ++carries) {
        Test_Check(carries == 0u || G_FlagClaim(record), "the carrier takes the flag");
        s_body_draws = 0;
        Geometry_DrawCharacterParts(&s_resource, &carrier, bones, 1, NULL, 0);
        Test_Check(s_body_draws == 1 && s_body_matrix == bones, "one draw, in the carrier's own records");
        Test_Check(s_flag_part == (carries != 0u), "which holds the flag while it is carried");
    }
}

int main(void) {
    carried_flag();
    /* A match has bounded pickups, any other level has the default ones. */
    for (int match = 0; match < 2; ++match) {
        memset(&g_world, 0, sizeof g_world);
        Effect_InitEffectPool(&g_world.system11778);
        g_gameSettings.local = match;
        const Drawn flag = draw_pickup(FLAG), health = draw_pickup(HEALTH);
        Test_Check(flag.draw.pickup && flag.sweeps == 3, "every part of the flag is drawn as a pickup");
        Test_Check(flag.shadows == 1 && flag.floor == &s_floor && !flag.resting,
                   "it has one contact shadow on the floor below it");
        Test_Check(flag.radius == 36.0f && flag.base.x == 40.0f && flag.base.z == -30.0f,
                   "of full size and right under it");
        Test_Check(health.draw.pickup && health.shadows == flag.shadows && health.radius == flag.radius &&
                       health.base.y == flag.base.y && health.floor == flag.floor,
                   "as every other pickup");
    }
    return 0;
}

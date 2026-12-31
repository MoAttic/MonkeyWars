/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Events_SpawnAttachedEffect sets up the actor it spawns in the world's pool: a turret learns its owner and the plane it
 * stands on, an attachment turns with the player who wears it, and a censored effect is never spawned. The real unit runs, its
 * calls are recorded here. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

extern void Events_SpawnAttachedEffect(void *source, void *host, s32 unused, CVector3 position, ContactEffectStyle params);

enum { TURRET = 1036, ATTACHMENT = 1140, PLAYER_ACTOR = 0x300000 };

Shared_World g_world;
CollisionResult *g_collisionCurrentActor;

static CollisionResult surface = {.point = {1.0f, 2.0f, 3.0f}, .normal = {0.6f, 0.8f, 0.0f}};
static SceneActor slot;
static SharedPlayer player;
static LevelActor source, host;
static int region, releases, spawns;
static int censored_kind; /* the kind the option drops, 0 for none */

int G_CensorsEffect(int kind) { return censored_kind != 0 && kind == censored_kind; }

SceneActor *Animpool_SpawnAnimationObject(struct CAnimPool *scene, s32 variant, void *owner, CVector3 position, f32 scale,
                                          CVector3 direction, CVector3 color, s32 *ref)
{
    (void)scale; (void)direction; (void)color; (void)ref;
    Test_Check(scene == &g_world.effectPool[0], "the actor comes from the world's pool");
    Test_Check(owner == &region, "the actor starts in the region of its source");
    Test_Check(variant != TURRET || (position.x == 1.0f && position.y == 2.0f && position.z == 3.0f),
               "a turret stands where the hit landed");
    memset(&slot, 0, sizeof slot);
    ++spawns;
    return &slot;
}
void *Particle_GetEffectResource(void *effect)
{
    Test_Check(effect == &host, "the owner is asked of the host");
    return &player;
}
s32 Animpool_ReleaseSceneEffect(void *effect)
{
    Test_Check(effect == &slot, "the spawned actor is the one released");
    return ++releases;
}

void Events_DeactivateActor(u8 *object, s32 second, s32 third, struct IntPair pair)
{
    (void)object; (void)second; (void)third; (void)pair;
    Test_Check(false, "an empty pool has no turret that gives way");
}

static void spawn(int kind)
{
    const struct Extra extra = {.id = kind, .scale = 1.0f};
    ContactEffectStyle params;

    memcpy(&params, &extra, sizeof params);
    Events_SpawnAttachedEffect(&source, &host, 0, (CVector3){0.0f, 0.0f, 0.0f}, params);
}

int main(void)
{
    g_collisionCurrentActor = &surface;
    source.model = &region;

    spawn(TURRET);
    Test_Check(slot.actor.behavior.animation == &player, "a turret knows the player who set it");
    Test_Check(slot.actor.behavior.tilt.x == surface.normal.x && slot.actor.behavior.tilt.y == surface.normal.y &&
                   slot.actor.behavior.tilt.z == surface.normal.z,
               "a turret stands on the plane of the surface");

    player.actor.yaw = 1.25f;
    host.kind = 1;
    host.flags = PLAYER_ACTOR;
    host.behavior.animation = &player;
    spawn(ATTACHMENT);
    Test_Check(player.attachedEffect == &slot && slot.actor.yaw == 1.25f, "an attachment turns with its player");
    Test_Check(releases == 0, "a worn attachment stays");

    host.flags = 0;
    spawn(ATTACHMENT);
    Test_Check(releases == 1, "an attachment nobody wears is released");

    const int before = spawns;
    player.attachedEffect = nullptr;
    host.flags = PLAYER_ACTOR;
    censored_kind = ATTACHMENT;
    spawn(ATTACHMENT);
    Test_Check(spawns == before && player.attachedEffect == nullptr && releases == 1, "a censored effect is never spawned");
    spawn(TURRET);
    Test_Check(spawns == before + 1, "another effect still is");
    censored_kind = 0;
    spawn(ATTACHMENT);
    Test_Check(spawns == before + 2 && player.attachedEffect == &slot, "with the option off the effect is back");
    puts("attached_effect: ok");
    return 0;
}

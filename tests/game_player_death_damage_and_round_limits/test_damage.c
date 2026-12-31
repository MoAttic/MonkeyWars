/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Events_ApplyDamageEvent. Its first argument is the actor that takes the damage, its second what
 * hit it: a player, or a projectile owned by the shooter. */
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "trace.h"

#include <math.h>

void Events_ApplyDamageEvent(LevelActor *source, LevelActor *target, s32 kind, CVector3 position,
                             Shared_DamageParameters params, s32 falloff, s32 knockback, s32 flags);

enum {
    CALL_HOOK = 1,
    CALL_PACKET,
    CALL_SHAKE,
    CALL_SPARK,
    CALL_CLIP,
    CALL_LINKS,
    CALL_TRANSFORM,
};
enum {
    DAMAGE = 200,
    RADIUS = 5000,
    IMPULSE = 50,
    MAX_HEALTH = 1000,
    HEALTH = 500,
    HIT_EVERYWHERE = 0x200
};
enum { SPECIAL_HIT = 0x2000, NORMAL_HIT = 0x4000 };

struct Shared_Game g_gameSettings;
Shared_World g_world;
CollisionResult g_currentActorInstance;
struct Shield g_damageBoneBoundsShield;
float k_damagePrimaryShakeScale = 1.0f, k_damagePrimaryShakeLevel = 20.0f;
float k_damageSecondaryShakeScale = 1.0f, k_damageSecondaryShakeLevel = 10.0f;
float k_damageEffectHeightOffset = 12.0f, k_damageTurnScale = 0.5f;
float k_damageEffectFirstScale = 10.24f, k_damageEffectSecondScale = 1.0f;
float k_damageDefaultScale = 1.0f;
float k_damageSpecialScale = 1.0f;
float k_damageEuropeanFalloffScale[2] = {102.399994f, 1.0f};
const f32 k_damageEventScaleConstants[16] = {0.5f,      0.04f,  1.0f,      1.0f,  1.0f,  1.0f,
                                             0.04f,     102.4f, 0.666667f, 0.25f, 75.0f, 11.0f,
                                             0.666667f, 0.25f,  75.0f,     11.0f};

static SharedPlayer g_victim, g_shooter;
static Shared_PlayerSettingsRecord g_records[2];
/* A particle that the damage code also reads as an actor, so it has the room of both. */
static union {
    Shared_Particle particle;
    LevelActor actor;
} g_shotRoom;
#define g_shot g_shotRoom.particle
static struct EffectEntry g_shotDefinition;
static struct ActorDefinitionStub {
    s32 kind;
} g_walking = {1};
static ControllerProfile g_profile;
static GameplayCamera g_camera;
static int g_protected;
static int g_hitsBounds;
static float g_shieldFactor;
static int g_shieldEffect;
static unsigned g_particleKinds; /* bit n: the projectile has a particle of kind n */

static long Who(const void *pointer) {
    if (pointer == &g_victim) {
        return 1;
    }
    if (pointer == &g_shooter) {
        return 2;
    }
    if (pointer == &g_shot) {
        return 3;
    }
    return pointer == 0 ? 0 : -1;
}

s32 InstHdr_CanActorReceiveInteraction(void *actor) {
    (void)actor;
    return !g_protected;
}
s32 Gobjinst_FindNearestBoneBounds(void *actor, CVector3 position, struct Shield *shield) {
    (void)actor;
    (void)position;
    memset(shield, 0, sizeof *shield);
    shield->factor = g_shieldFactor;
    shield->effectKind = (char)g_shieldEffect;
    return g_hitsBounds;
}
f32 Gobjinst_GetActorHeight(void *actor) {
    (void)actor;
    return 100.0f;
}
f32 Gobjinst_GetActorRadius(LevelActor *actor) {
    (void)actor;
    return 20.0f;
}
f32 Gobjinst_GetRootMeanSquareScale(void *actor) {
    (void)actor;
    return 1.0f;
}
f32 Graphu64_GetPointDistance(CVector3 *a, CVector3 *b) {
    const float x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    return sqrtf(x * x + y * y + z * z);
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}
void Graphu64_NormalizeVec3(f32 *v) {
    const float length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (length > 0.0f) {
        v[0] /= length;
        v[1] /= length;
        v[2] /= length;
    }
}
void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale) {
    *out = (CVector3){in->x * scale, in->y * scale, in->z * scale};
}
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x + b->x, a->y + b->y, a->z + b->z};
}
void Graphu64_InterpolateVector(CVector3 *out, f32 t, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x + (b->x - a->x) * t, a->y + (b->y - a->y) * t, a->z + (b->z - a->z) * t};
}
CQuatern Graphu64_BuildDirectionQuaternion(f32 *direction) {
    CQuatern result = {0};
    (void)direction;
    return result;
}
f32 Barrel_GetSignedAngleToPoint(LevelActor *actor, CVector3 point) {
    (void)actor;
    (void)point;
    return 2.0f;
}
void Barrel_FillDamagePacket(CDamageInfo *packet, void *source, s32 damage, f32 radius, s32 flags,
                             void *node) {
    *packet = (CDamageInfo){
        .target = source, .m_Hits = damage, .m_Radius = radius, .flags = flags, .m_pNode = node};
    Trace(CALL_PACKET, Who(source), damage, flags);
}
void Barrel_RunDamageHook(void *actor, struct Dest *behavior, CDamageInfo *packet) {
    (void)behavior;
    Trace(CALL_HOOK, Who(actor), packet->m_Hits, Who(packet->target));
}
void Gsky_StartScaledShake(struct GameplayCamera *, f32 level, f32 range, f32, f32, s32,
                           CVector3 position) {
    Trace(CALL_SHAKE, Float_Bits(level), Float_Bits(range), Float_Bits(position.x));
}
void Player_TransformPointByViewOrOwnerMatrix(void *player, f32 *point) {
    Trace(CALL_TRANSFORM, Who(player), Float_Bits(point[0]), 0);
}
void InstHdr_CopyActorPositionAndModel(LevelActor *actor, struct Triple position,
                                       CVector3 *out, void **model, s32 a, s32 b) {
    (void)actor;
    (void)a;
    (void)b;
    memcpy(out, &position, sizeof position);
    *model = 0;
}
s32 Particle_SpawnEffectGroup(struct EffectSystem *system, void *source, void *owner, s32 *count,
                              void *follow, s32 kind, CVector3 velocity, CQuatern rotation,
                              CVector3 position, CVector3 *aim, s32 mode, s32 flags) {
    (void)system;
    (void)owner;
    (void)count;
    (void)follow;
    (void)velocity;
    (void)rotation;
    (void)aim;
    (void)mode;
    Trace(CALL_SPARK, kind, flags, Float_Bits(position.y));
    Digest_Value(Who(source));
    return 1;
}
void CScene_StartEventClips(Shared_World *world, void *pool, s32 clip, CVector3 position, f32 a,
                            f32 b) {
    (void)pool;
    (void)position;
    (void)a;
    (void)b;
    Trace(CALL_CLIP, world == &g_world, clip, 0);
}
void Link_DispatchActorLinks(struct LevelActor *actor, s32 flags, void *eventActor) {
    Trace(CALL_LINKS, Who(actor), flags, Who(eventActor));
}
s32 Particle_HasKindZeroEntry(LevelActor *actor) {
    (void)actor;
    return (g_particleKinds & 1U) != 0;
}
s32 Particle_HasKindOneEntry(LevelActor *actor) {
    (void)actor;
    return (g_particleKinds & 2U) != 0;
}
s32 Particle_HasKindTwoEntry(LevelActor *actor) {
    (void)actor;
    return (g_particleKinds & 4U) != 0;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return MAX_HEALTH;
}

static void Seat(SharedPlayer *player, Shared_PlayerSettingsRecord *record, int type, float x) {
    player->actor.kind = 1;
    player->actor.type = (u16)type;
    player->actor.flags = 0x300000;
    player->actor.definition = &g_walking;
    player->actor.behavior.animation = player;
    player->actor.behavior.flags = 0;
    player->actor.behavior.entry_flags = 0;
    player->actor.position0 = (CVector3){x, 0.0f, 0.0f};
    player->actor.position1 = (CVector3){0.0f, 0.0f, 0.0f};
    player->actor.eyeHeight = 0.0f;
    player->actor.yaw = 0.0f;
    player->record = record;
    player->view = 0;
    player->controller = &g_profile;
    player->health = HEALTH;
    player->fxFlags = 0;
    player->jumpCooldown = 0.0f;
    player->impactTwistPending = 0;
    player->selectedWeapon = 3;
}

/* A multiplayer match, two players 100 apart and a shot of the shooter between them. */
static void Prepare(int poison, int hz) {
    Trace_Reset();
    memset(&g_victim, poison, sizeof g_victim);
    memset(&g_shooter, poison, sizeof g_shooter);
    memset(&g_shotRoom, poison, sizeof g_shotRoom);
    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    memset(&g_currentActorInstance, 0, sizeof g_currentActorInstance);
    g_currentActorInstance.matrixIndex = -1;
    g_protected = 0;
    g_hitsBounds = 0;
    g_shieldFactor = 1.0f;
    g_shieldEffect = 0;
    g_particleKinds = 0;
    g_world.visibilityEnabled = 0;
    g_gameSettings.local = 1;

    Seat(&g_victim, &g_records[0], 1120, 0.0f);
    Seat(&g_shooter, &g_records[1], 1120, 100.0f);
    g_victim.actor.position0.x += 300.0f / (float)hz;

    LevelActor *shot = &g_shotRoom.actor;
    shot->kind = 2;
    shot->type = 50;
    shot->modelIndex = 50;
    shot->position0 = (CVector3){50.0f, 0.0f, 0.0f};
    g_shotDefinition.flags = 0;
    g_shot.desc = &g_shotDefinition;
    g_shot.owner = &g_shooter;
}

static void Hit(LevelActor *dealer, s32 falloff, s32 knockback, s32 flags) {
    const Shared_DamageParameters params = {.radius = RADIUS, .damage = DAMAGE, .impulse = IMPULSE};
    Events_ApplyDamageEvent(&g_victim.actor, dealer, 0, g_victim.actor.position0, params, falloff,
                            knockback, flags);
}
static void Shoot(s32 flags) {
    Hit((LevelActor *)&g_shot, 0, 0, flags);
}
static void Melee(s32 flags) {
    Hit(&g_shooter.actor, 0, 0, flags);
}

static void Observe(void) {
    Digest_Value(g_victim.health);
    Digest_Value(g_shooter.health);
    Digest_Value((long)g_victim.fxFlags);
    Digest_Value((long)g_shooter.fxFlags);
    Digest_Value(Float_Bits(g_victim.jumpCooldown));
    Digest_Value(g_victim.impactTwistPending);
    Digest_Value(Float_Bits(g_victim.actor.position1.x));
    Digest_Value(Float_Bits(g_victim.actor.yaw));
    Digest_Value((long)g_victim.actor.behavior.flags);
}

/* The damage the victim's hook received. */
static long Dealt(void) {
    for (int i = 0; i < g_traceCount; ++i) {
        if (g_trace[i].id == CALL_HOOK && g_trace[i].first == 1) {
            return g_trace[i].second;
        }
    }
    return 0;
}

static void RunPermissions(int poison, int hz) {
    Prepare(poison, hz);
    Shoot(0);
    Test_Check(Dealt() == DAMAGE, "a shot lands");
    Observe();

    Prepare(poison, hz);
    Melee(0);
    Test_Check(g_shooter.actor.behavior.flags & 0x8000U, "a player dealer is flagged by its hit");
    Observe();

    /* Without the multiplayer override the same type is never hurt. */
    Prepare(poison, hz);
    g_gameSettings.local = 0;
    Melee(0);
    Test_Check(Trace_Count(CALL_HOOK) == 0, "friendly fire is off outside multiplayer");
    Observe();

    Prepare(poison, hz);
    Melee(0);
    Test_Check(Dealt() == DAMAGE, "friendly fire is on in multiplayer");
    Observe();

    Prepare(poison, hz);
    Hit(&g_victim.actor, 0, 0, 0);
    Test_Check(g_traceCount == 0, "an actor never hits itself through the event");
    Observe();

    Prepare(poison, hz);
    g_protected = 1;
    Shoot(0);
    Test_Check(g_traceCount == 0, "a victim that refuses interaction takes nothing");
    Observe();

    /* The event has no health test: a dead victim still reaches the damage hook, which rejects it.
     */
    Prepare(poison, hz);
    g_victim.health = 0;
    Shoot(0);
    Test_Check(Dealt() == DAMAGE && g_victim.health == 0, "the hook decides about the dead");
    Observe();

    /* A lethal hit is passed whole, not cut to the health left. */
    Prepare(poison, hz);
    g_victim.health = DAMAGE / 4;
    Shoot(0);
    Test_Check(Dealt() == DAMAGE, "a lethal hit keeps its size");
    Observe();
}

static void RunArmor(int poison, int hz) {
    Prepare(poison, hz);
    g_hitsBounds = 1;
    g_shieldFactor = 0.5f;
    Shoot(0);
    Test_Check(Dealt() == DAMAGE / 2, "the bounds hit scales the damage");
    Observe();

    Prepare(poison, hz);
    g_hitsBounds = 1;
    g_shieldFactor = 0.5f;
    Shoot(HIT_EVERYWHERE);
    Test_Check(Dealt() == DAMAGE, "a multiplayer hit with flag 0x200 ignores the bounds factor");
    Observe();

    Prepare(poison, hz);
    g_hitsBounds = 1;
    g_shieldFactor = 0.0f;
    Shoot(0);
    Test_Check(g_traceCount == 0, "a zero factor blocks the hit");
    Observe();

    /* Invulnerability on the victim. */
    Prepare(poison, hz);
    g_victim.fxFlags = 0x400;
    Shoot(0);
    Test_Check(Trace_Count(CALL_HOOK) == 0, "an invulnerable victim ignores a shot");
    Observe();

    Prepare(poison, hz);
    g_victim.fxFlags = 0x400;
    Melee(0);
    Test_Check(Trace_Count(CALL_HOOK) == 0, "an invulnerable victim ignores a blow");
    Observe();

    for (int kind = 0; kind < 3; ++kind) {
        Prepare(poison, hz);
        g_victim.fxFlags = 0x800;
        g_particleKinds = 1U << (unsigned)kind;
        Shoot(0);
        Test_Check(Trace_Count(CALL_HOOK) == (kind == 1), "0x800 stops particle kinds 0 and 2");
        Observe();
    }

    Prepare(poison, hz);
    g_victim.fxFlags = 0x1000;
    g_particleKinds = 2;
    Shoot(0);
    Test_Check(Trace_Count(CALL_HOOK) == 0 && g_victim.health == HEALTH + DAMAGE,
               "0x1000 turns particle kind 1 into health");
    Test_Check(g_victim.actor.behavior.health == g_victim.health &&
                   g_victim.weapon.behavior.health == g_victim.health,
               "every health copy agrees");
    Observe();

    Prepare(poison, hz);
    g_shooter.fxFlags = 0x40;
    g_shooter.health = MAX_HEALTH - 1;
    Melee(0);
    Test_Check(g_shooter.health == MAX_HEALTH && g_victim.health == HEALTH,
               "a draining blow stops at the maximum");
    Observe();
}

static void RunPowerups(int poison, int hz) {
    Prepare(poison, hz);
    g_shooter.fxFlags = 0x40;
    Shoot(0);
    Test_Check(g_shooter.health == HEALTH + 133, "a draining shooter gains two thirds");
    Observe();

    Prepare(poison, hz);
    g_shooter.fxFlags = 0x200;
    Shoot(0);
    Test_Check(Dealt() == (long)DAMAGE * 11, "a powered shooter deals eleven times");
    Observe();

    Prepare(poison, hz);
    g_shooter.fxFlags = 0x200;
    Melee(0);
    Test_Check(Dealt() == (long)DAMAGE * 11, "a powered player deals eleven times by blow");
    Observe();

    Prepare(poison, hz);
    g_shooter.fxFlags = 8;
    Shoot(0);
    Test_Check((g_victim.fxFlags & 0x4000U) && g_victim.jumpCooldown == 75.0f,
               "a stunning shooter stuns the victim");
    Observe();

    /* Reflect: a shot is returned at double damage to its owner. */
    Prepare(poison, hz);
    g_victim.fxFlags = 0x10;
    Shoot(0);
    Test_Check(Trace_Count(CALL_HOOK) == 2, "a reflected shot hits both");
    Test_Check(g_trace[1].id == CALL_PACKET && g_trace[1].second == (long)DAMAGE * 2,
               "the returned packet is doubled");
    Observe();

    /* A blow is returned to the player that dealt it at a quarter. */
    Prepare(poison, hz);
    g_victim.fxFlags = 0x10;
    Melee(0);
    Test_Check(Trace_Count(CALL_HOOK) == 2 && g_trace[2].id == CALL_HOOK && g_trace[2].first == 2 &&
                   g_trace[2].second == DAMAGE / 4,
               "a blow is partly reflected");
    Observe();

    Prepare(poison, hz);
    Shoot(0);
    Test_Check(g_victim.impactTwistPending == 0, "a shot does not toggle the victim's twist");
    Melee(0);
    Test_Check(g_victim.impactTwistPending == 1, "a blow toggles the twist");
    Observe();
}

static void RunKnockback(int poison, int hz) {
    Prepare(poison, hz);
    Hit((LevelActor *)&g_shot, 0, 1, 0);
    const float push = g_victim.actor.position1.x;
    Test_Check(push < 0.0f, "a shot pushes the victim away from itself");
    Test_Check(g_victim.actor.position1.y == 0.0f && g_victim.actor.position1.z == 0.0f,
               "the push follows the line of the shot");
    Test_Check(g_victim.actor.yaw == 1.0f, "a turning hit turns the victim half the angle");
    Observe();

    /* A player that deals a blow gives no impulse. */
    Prepare(poison, hz);
    Melee(0);
    Test_Check(g_victim.actor.position1.x == 0.0f, "a blow does not push");
    Observe();

    Prepare(poison, hz);
    const Shared_DamageParameters params = {.radius = RADIUS, .damage = DAMAGE, .impulse = IMPULSE};
    Events_ApplyDamageEvent(&g_victim.actor, (LevelActor *)&g_shot, 0,
                            ((LevelActor *)&g_shot)->position0, params, 1, 1, 0);
    Test_Check(Dealt() > 0 && Dealt() < DAMAGE, "distance weakens a shot with falloff");
    Observe();

    Prepare(poison, hz);
    ((LevelActor *)&g_shot)->position0.x = 5000.0f;
    const CVector3 far = {5000.0f, 0.0f, 0.0f};
    Events_ApplyDamageEvent(&g_victim.actor, (LevelActor *)&g_shot, 0, far, params, 1, 1, 0);
    Test_Check(g_traceCount == 0, "a burst out of reach does nothing");
    Observe();
}

/* A blow from a player's weapon hull: the hit point moves toward the player and a reflect shield
 * sparks. */
static void RunShieldWeapon(int poison, int hz) {
    static const int weapons[] = {0, 16, 17, 3};
    for (int i = 0; i < 4; ++i) {
        for (int effect = 4; effect <= 5; ++effect) {
            Prepare(poison, hz);
            memset(&g_camera, 0, sizeof g_camera);
            g_shooter.view = &g_camera;
            g_shooter.weapon = g_shooter.actor;
            g_shooter.selectedWeapon = (s16)weapons[i];
            g_hitsBounds = 1;
            g_shieldEffect = effect;
            Hit(&g_shooter.weapon, 0, 1, 0);
            const int shielded = i < 3;
            Test_Check(Trace_Count(CALL_SPARK) == shielded && Trace_Count(CALL_CLIP) == shielded,
                       "only the shield weapons spark");
            if (shielded) {
                Test_Check(Trace_Last(CALL_SPARK)->second == (effect == 5 ? 3 : 1),
                           "the spark matches the shield");
                Test_Check(Trace_Last(CALL_SPARK)->third == Float_Bits(62.0f),
                           "the spark stands at half the player's height");
            }
            Observe();
        }
    }
}

static void RunShakeAndLinks(int poison, int hz) {
    static const s32 entries[] = {NORMAL_HIT, SPECIAL_HIT, 0};
    for (int i = 0; i < 3; ++i) {
        Prepare(poison, hz);
        g_shooter.view = (struct GameplayCamera *)&g_camera;
        g_shooter.actor.behavior.entry_flags = entries[i];
        g_victim.view = 0;
        /* A blow: the dealer is a player, so the victim's view shakes by the dealer's entry. */
        g_victim.view = (struct GameplayCamera *)&g_camera;
        Melee(HIT_EVERYWHERE);
        Test_Check(Trace_Count(CALL_SHAKE) == (i < 2), "the dealer's entry picks the shake");
        Test_Check(Trace_Count(CALL_LINKS) == 1 && Trace_Last(CALL_LINKS)->second == 16,
                   "a player dealer with flag 0x200 fires the victim's links");
        Observe();
    }
}

/* A shot owned by a stand-in: modelIndex 1063 with a powered carrier. */
static void RunStandIn(int poison, int hz) {
    Prepare(poison, hz);
    g_shooter.actor.flags = 0;
    g_shooter.actor.type = 1036;
    g_shooter.fxFlags = 0x200;
    ((LevelActor *)&g_shot)->modelIndex = 1063;
    Shoot(0);
    Test_Check(Dealt() == (long)DAMAGE * 11, "a powered carrier scales its mine");
    Observe();
}

static void Suite(int poison, int hz) {
    RunPermissions(poison, hz);
    RunArmor(poison, hz);
    RunPowerups(poison, hz);
    RunKnockback(poison, hz);
    RunShieldWeapon(poison, hz);
    RunShakeAndLinks(poison, hz);
    RunStandIn(poison, hz);
}

int main(void) {
    Trace_CheckDeterminism(Suite);
    puts("game_player_damage: ok");
    return 0;
}

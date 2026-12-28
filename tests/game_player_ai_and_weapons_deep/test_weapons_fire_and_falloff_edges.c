/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weapon helpers of the game library at their edges: the rounds each weapon needs, the spin and
 * shake timers at awkward frame rates, the falloff of a blast from its centre past its edge, its
 * push, and the count of a player's projectiles in an empty and a full pool. */
#include "COMMON/FIXED_STEP.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/TARGET.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    u16 value;
    u16 pad;
} PushStrength;
typedef struct {
    s8 value;
} PushScale;

extern float k_damageRadiusScale;
extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon);
extern s32 Weapon_IsPrimarySwitchGroup(s32 weapon);
extern void Weapon_ApproachSpinPhaseAndRelease(struct LevelActor *actor, struct Dest *state);
extern u32 Weapon_UpdateShakeAxis(struct CShakeAxis_t *axis);
extern f32 Events_ComputeDamageScale(LevelActor *self, LevelActor *target, CVector3 position,
                                     f32 radius, s32 falloff, s32 flags, struct Shield **found);
extern void Events_ComputeRadialImpulse(SharedPlayer *actor, u8 *other, PushStrength strength,
                                        PushScale scale, CVector3 *out);
extern s32 Particle_CountOwnerListOneEffects(struct EffectSystem *effects, void *owner);

enum { WEAPONS = 22, AMMO_SLOTS = 7, POOL = 256, BODY_HEIGHT = 100, BODY_RADIUS = 10 };

static const unsigned rates[] = {1, 37, 984};

static int s_releases;

/** Counts the states a weapon asks for. */
s32 Actor_RequestActorState(void *actor, void *stateController, s32 state) {
    (void)actor;
    (void)stateController;
    Test_Check(state == 2, "a spun down weapon returns to idle");
    s_releases++;
    return 1;
}

/** Stands in for the shields: the body under test has none. */
s32 Gobjinst_FindNearestBoneBounds(LevelActor *actor, CVector3 position, struct Shield *shield) {
    (void)actor;
    (void)position;
    (void)shield;
    return 0;
}

f32 Gobjinst_GetActorHeight(LevelActor *actor) {
    (void)actor;
    return (f32)BODY_HEIGHT;
}

f32 Gobjinst_GetActorRadius(LevelActor *actor) {
    (void)actor;
    return (f32)BODY_RADIUS;
}

static f32 frame_units(unsigned hz) {
    return (f32)GAME_TIME_UNITS_PER_SECOND / (f32)hz;
}

static void check_rounds_needed(void) {
    static SharedPlayer player;
    s16 *ammo = player.ammo;

    memset(&g_world, 0, sizeof g_world);
    for (int weapon = 0; weapon < WEAPONS; weapon++) {
        const bool always = weapon == 0 || weapon >= 18;
        const bool never = weapon == 16 || weapon == 17;
        for (int slot = 0; slot < AMMO_SLOTS; slot++)
            ammo[slot] = SHRT_MAX;
        Test_Check((Playerai_PlayerHasAmmoForWeapon(&player, weapon) != 0) == !never,
                   "full slots arm every weapon but the two bites");
        for (int slot = 0; slot < AMMO_SLOTS; slot++)
            ammo[slot] = 0;
        Test_Check((Playerai_PlayerHasAmmoForWeapon(&player, weapon) != 0) == always,
                   "empty slots arm only the weapons that never ask");
    }
    ammo[0] = 2;
    Test_Check(!Playerai_PlayerHasAmmoForWeapon(&player, 3),
               "the burst pistol refuses one round short");
    ammo[0] = 3;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, 3),
               "the burst pistol takes its three rounds");
    ammo[0] = 4;
    Test_Check(!Playerai_PlayerHasAmmoForWeapon(&player, 4), "the shotgun refuses one round short");
    ammo[0] = 5;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, 4), "the shotgun takes its five rounds");

    Test_Check(!Weapon_IsPrimarySwitchGroup(2) && Weapon_IsPrimarySwitchGroup(3),
               "the switch group starts at three");
    Test_Check(Weapon_IsPrimarySwitchGroup(6) && !Weapon_IsPrimarySwitchGroup(7),
               "the switch group ends at six");
    Test_Check(!Weapon_IsPrimarySwitchGroup(INT_MIN) && !Weapon_IsPrimarySwitchGroup(INT_MAX),
               "no extreme id is in the switch group");
}

static void check_spin_release(void) {
    for (size_t i = 0; i < sizeof rates / sizeof *rates; i++) {
        static LevelActor actor;
        static SharedPlayer owner;
        struct Dest *state = &actor.behavior;
        f32 rate;
        memcpy(&rate, &g_weaponReleaseSpinApproachRate, sizeof rate);
        memset(&actor, 0, sizeof actor);
        actor.behavior.animation = &owner;
        s_releases = 0;
        g_frameElapsedTime = frame_units(rates[i]);
        const f32 expected = g_weaponReleaseSpinTarget / rate / g_frameElapsedTime;
        int frames = 0;
        while (s_releases == 0 && frames < 100000) {
            Weapon_ApproachSpinPhaseAndRelease(&actor, state);
            Test_Check(state->pitch <= g_weaponReleaseSpinTarget,
                       "the spin never passes its target");
            frames++;
        }
        Test_Check(fabsf((f32)frames - expected) <= expected * 0.01f + 1.0f,
                   "the spin lasts the same at every rate");
        g_frameElapsedTime = 0.0f;
        state->pitch = 0.0f;
        Weapon_ApproachSpinPhaseAndRelease(&actor, state);
        Test_Check(state->pitch == 0.0f, "a frame of no time turns nothing");
        g_frameElapsedTime = 1e30f;
        Weapon_ApproachSpinPhaseAndRelease(&actor, state);
        Test_Check(state->pitch == g_weaponReleaseSpinTarget, "a huge frame stops on the target");
    }
}

static void check_shake(void) {
    const f32 kick = 30.0f;

    for (size_t i = 0; i < sizeof rates / sizeof *rates; i++) {
        for (s32 mode = 0; mode < 2; mode++) {
            struct CShakeAxis_t axis = {.mode = mode, .value = kick};
            g_frameElapsedTime = frame_units(rates[i]);
            int frames = 1;
            while (!Weapon_UpdateShakeAxis(&axis) && frames < 100000) {
                Test_Check(axis.value >= 0.0f && axis.m_Amp >= 0.0f,
                           "a kick decays without going below zero");
                Test_Check(isfinite(axis.m_Angle), "the shake angle stays finite");
                frames++;
            }
            Test_Check(frames < 100000 && axis.m_Amp == 0.0f,
                       "a kick ends at every rate in both modes");
        }
        struct CShakeAxis_t still = {0};
        Test_Check(Weapon_UpdateShakeAxis(&still) && still.value == 0.0f,
                   "no kick is over at once");
    }
}

/* The falloff of a blast on a body standing on the origin, seen from a point. */
static f32 scale_at(f32 x, f32 y, f32 radius, s32 falloff) {
    static LevelActor self;
    static LevelActor target;
    struct Shield *found = (struct Shield *)&target;
    const CVector3 position = {x, y, 0.0f};

    memset(&self, 0, sizeof self);
    memset(&target, 0, sizeof target);
    target.kind = 1;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    const f32 scale =
        Events_ComputeDamageScale(&self, &target, position, radius, falloff, 0, &found);
    Test_Check(found == nullptr, "a body without shields reports none");
    return scale;
}

static void check_falloff(void) {
    const f32 radius = 90.0f; /* reaches 100 with the body radius */

    Test_Check(scale_at(0.0f, 50.0f, radius, 1) == 1.0f, "a blast inside the body does full harm");
    Test_Check(fabsf(scale_at(50.0f, 50.0f, radius, 1) - 0.5f) < 1e-6f,
               "halfway out does half harm");
    Test_Check(scale_at(100.0f, 50.0f, radius, 1) == 0.0f, "the edge of the reach does none");
    Test_Check(scale_at(100.01f, 50.0f, radius, 1) == 0.0f, "past the edge does none");
    Test_Check(scale_at(1e30f, 50.0f, radius, 1) == 0.0f, "a huge distance does none");
    Test_Check(scale_at(INFINITY, 50.0f, radius, 1) == 0.0f, "an endless distance does none");
    Test_Check(scale_at(0.0f, 500.0f, radius, 1) == 0.0f,
               "far overhead measures from the top of the body");
    Test_Check(fabsf(scale_at(0.0f, -50.0f, radius, 1) - 0.5f) < 1e-6f,
               "underfoot measures from the feet");
    Test_Check(scale_at(0.0f, 50.0f, -20.0f, 1) == 0.0f, "a negative reach harms nothing");
    Test_Check(scale_at(1e30f, 50.0f, radius, 0) == 1.0f,
               "without falloff the distance does not count");
}

static CVector3 push_at(f32 distance, u16 strength, s8 scale) {
    static SharedPlayer victim;
    static SharedPlayer blast;
    CVector3 out = {123.0f, 123.0f, 123.0f};

    memset(&victim, 0, sizeof victim);
    memset(&blast, 0, sizeof blast);
    blast.actor.kind = 2;
    victim.actor.position0.x = distance;
    Events_ComputeRadialImpulse(&victim, (u8 *)&blast, (PushStrength){strength, 0},
                                (PushScale){scale}, &out);
    return out;
}

static void check_push(void) {
    const f32 radius = 1000.0f * k_damageRadiusScale * k_damageDefaultScale;
    const CVector3 near = push_at(radius * 0.25f, 1000, 1);
    const CVector3 far_push = push_at(radius * 0.75f, 1000, 1);

    Test_Check(near.x > far_push.x && far_push.x > 0.0f && near.y == 0.0f && near.z == 0.0f,
               "the push points away and weakens outwards");
    Test_Check(push_at(radius * 0.25f, 1000, -1).x == -near.x, "a negative scale pulls");
    Test_Check(push_at(radius, 1000, 1).x == 0.0f, "the edge is not pushed");
    Test_Check(push_at(1e30f, 1000, 1).x == 0.0f, "a huge distance is not pushed");
    Test_Check(push_at(10.0f, 0, 127).x == 0.0f, "no strength pushes nothing");
    const CVector3 centre = push_at(0.0f, 1000, 127);
    Test_Check(centre.x == 0.0f && centre.y == 0.0f && centre.z == 0.0f,
               "the centre has no direction to push");
    Test_Check(isfinite(push_at(1.0f, UINT16_MAX, SCHAR_MIN).x), "the strongest pull stays finite");
}

static void check_projectile_pool(void) {
    static Shared_Particle pool[POOL];
    static struct EffectSystem effects;
    static int owner, stranger;

    memset(pool, 0, sizeof pool);
    memset(&effects, 0, sizeof effects);
    Test_Check(Particle_CountOwnerListOneEffects(&effects, &owner) == 0,
               "an empty pool holds no projectile");
    for (int i = 0; i < POOL; i++) {
        pool[i].inst.type = i % 2 ? 1054 : 1007;
        pool[i].owner = (void *)&owner;
        pool[i].next = i + 1 < POOL ? (void *)&pool[i + 1] : nullptr;
    }
    effects.lists[1].head = (void *)&pool[0];
    Test_Check(Particle_CountOwnerListOneEffects(&effects, &owner) == POOL,
               "a full pool is counted to its end");
    Test_Check(Particle_CountOwnerListOneEffects(&effects, &stranger) == 0,
               "another owner has none of them");
    Test_Check(Particle_CountOwnerListOneEffects(&effects, nullptr) == 0,
               "nobody owns none of them");
    pool[0].inst.type = 1006;
    pool[POOL - 1].inst.type = UINT16_MAX;
    Test_Check(Particle_CountOwnerListOneEffects(&effects, &owner) == POOL - 2,
               "other effect types do not count");
}

int main(void) {
    check_rounds_needed();
    check_spin_release();
    check_shake();
    check_falloff();
    check_push();
    check_projectile_pool();
    puts("weapons_fire_and_falloff_edges: ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A projectile of type 1044 or 1069 that touches an actor hands its speed to the contact effect in three signed bytes. The
 * cartridge truncates each speed to a word and keeps the low byte, so a fast projectile wraps around. The real box test runs
 * here over a box the projectile flies through. The sanitizer build also proves that no conversion is out of range. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/VECTOR4F.H"
#include "CONTACTFX/INSTCOL_PROCESSENTITYCONTACTS.H"
#include "test_check.h"

#include <string.h>

static int delivered;
static ContactEffectStyle seen;

void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) { *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z}; }
void Graphu64_InterpolateVector(CVector3 *out, f32 amount, void *a, void *b) { (void)amount; (void)b; *out = *(CVector3 *)a; }
s32 CCollision_TestSegmentPolygon(ActorMotion *ray, BoxContactPolygon *polygon, s32 keep) { (void)ray; (void)polygon; (void)keep; return 1; }
int InstHdr_UsesDefaultDefinitionHandling(LevelActor *actor) { (void)actor; return 0; }
void Player_ReleaseObjectHandles(struct ItemsHandleOwner *owner) { (void)owner; Test_Check(false, "the projectile did not come back to its owner"); }
void *Particle_GetEffectResource(void *particle) { (void)particle; Test_Check(false, "the actor is not of the pushed kind"); return NULL; }
void Player_AddSlowMotion(void *actor, f32 scale) { (void)actor; (void)scale; Test_Check(false, "the actor is not of the pushed kind"); }
void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 delay, CVector3 position, ContactEffectStyle style) {
    (void)target; (void)source; (void)position;
    Test_Check(effect == 2 && delay == -1, "the contact delivers effect 2 at once");
    seen = style;
    ++delivered;
}

_Noreturn void G_Fatal(const char *format, ...) { (void)format; exit(EXIT_FAILURE); }

/** Flies one projectile through the middle of a box and returns how many faces took it. */
static s32 fly(u16 type, CVector3 speed, const void **lastHit, const void **target) {
    static CVector3 box[8] = {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}, {-1, 1, -1}, {1, 1, -1}, {1, 1, 1}, {-1, 1, 1}};
    static Shared_Particle projectile;
    static LevelActor actor;
    static CCollisionInfo2_t settings;
    static ActorMotion ray;
    s32 definition[2] = {1, 0};
    CVector3 origin = {speed.x * -0.5f, speed.y * -0.5f, speed.z * -0.5f};

    memset(&projectile, 0, sizeof projectile);
    memset(&actor, 0, sizeof actor);
    memset(&ray, 0, sizeof ray);
    projectile.inst.kind = 2;
    projectile.inst.type = type;
    projectile.inst.velocity = speed;
    actor.definition = (void *)definition;
    ray.actor = (LevelActor *)&projectile;
    ray.motionSettings = &settings;
    ray.velocity = speed;
    ray.blend = 1.0f;
    delivered = 0;
    const s32 found = CInstanceCollision_TestBoxFaces(&ray, &actor, &origin, box, NULL, -1);
    *lastHit = projectile.lastHit;
    *target = &actor;
    return found;
}

/** Checks the bytes the speed of a projectile leaves in the effect. */
static void check_speed(u16 type, CVector3 speed, s8 red, s8 green, s8 blue) {
    const void *lastHit, *actor;
    Test_Check(fly(type, speed, &lastHit, &actor) == 1, "the projectile touches the box");
    Test_Check(delivered == 1 && lastHit == actor, "one touch delivers one effect");
    Test_Check(seen.kind == 5 && seen.flags == 0x2300 && seen.mode == 5, "the effect keeps its kind, flags and mode");
    Test_Check(seen.red == red && seen.green == green && seen.blue == blue, "each speed is the low byte of its whole part");
}

int main(void) {
    check_speed(1044, (CVector3){12.75f, -12.75f, 100.0f}, 12, -12, 100);
    check_speed(1044, (CVector3){127.9f, -128.9f, 90.0f}, 127, -128, 90);
    check_speed(1069, (CVector3){300.9f, -200.9f, 130.5f}, 44, 56, -126);
    check_speed(1069, (CVector3){-1000.0f, 256.0f, 70000.0f}, 24, 0, 112);
    /* A speed that is not a number, is endless or is zero touches nothing, so no byte is taken from it. */
    static const CVector3 hostile[] = {
        {0.0f, 0.0f, 0.0f}, {__builtin_nanf(""), 0.0f, 0.0f}, {__builtin_inff(), 0.0f, 0.0f}, {0.0f, 0.0f, -__builtin_inff()}};
    for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i) {
        const void *lastHit, *actor;
        Test_Check(fly(1069, hostile[i], &lastHit, &actor) == 0 && delivered == 0 && lastHit == NULL,
                   "a hostile speed touches nothing");
    }
    puts("contact_effect: ok");
    return 0;
}

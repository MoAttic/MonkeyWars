/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Razor Wind thrown again and again at one fighter hurts it on every throw. The real spawn of an effect, the real release of
 * its slot to the pool and the real box test of the contact run here, over a pool of the size the game has and a fake effect
 * pack. A Razor Wind remembers the last fighter it struck and passes through that fighter. The pool hands the slot of the last
 * throw back first, so a throw that keeps what the throw before it struck deals nothing to the fighter that throw hit. The
 * sanitizer build also proves that no pool slot is read before it is set. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "CONTACTFX/INSTCOL_PROCESSENTITYCONTACTS.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "SYSTEM/LIST.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "test_check.h"

#include <stddef.h>
#include <string.h>

enum {
    RAZOR_WIND = 1044,
    RAZOR_WIND_CHARGED = 1069,
    BLOW = 35,     /* health points of one contact: the effect carries 0x2300 in 256ths */
    FIGHTERS = 2,
    THROWS = 12,
    POOL = 128,
    LIST_OF_RAZOR_WIND = 2
};

Shared_World g_world;
CollisionResult g_currentActorInstance;
CollisionResult *g_collisionCurrentActor = &g_currentActorInstance;
Shared_Game g_gameSettings;
GameSession g_gameSession;
s32 g_lightingBufferIndex;
struct RibbonWorld g_actorParticleScene;
EffectCallbackRow g_effectCallbackFlags[37];

void Particle_Release(EffectSystem *, Shared_Particle *);

/* What the fake pack of effects holds. Every record of section 0 sits at an offset of its own. */
enum { GENERAL = 0x000, IMPACT = 0x040, OFFSET = 0x140, ROTATION = 0x180, SCALE = 0x1C0, DIRECTION = 0x200, WAVE = 0x240,
       PHYSICS = 0x280, COLOR = 0x2C0, RECORDS = 0x300 };
static u8 s_records[RECORDS];
static struct {
    s32 header, count;
    EffectEntry entries[1];
} s_entries = {.count = 1};
static struct {
    s32 header, count;
    u32 keys[2];
} s_keys = {.count = 2, .keys = {RAZOR_WIND, RAZOR_WIND_CHARGED}};
static void *s_pack[3] = {s_records, &s_keys, &s_entries};
static EffectSystem s_pool;

static struct {
    LevelActor actor;
    s32 definition[2];
    s32 health; /* in points */
    int hits;
} s_fighter[FIGHTERS];
static LevelActor s_owner;

static void fake_pack(void) {
    struct EffectParams *general = (struct EffectParams *)&s_records[GENERAL];
    *general = (struct EffectParams){.lifeBase = 100, .chance = 100, .groupMode = 3, .countBase = 1, .listIndex = LIST_OF_RAZOR_WIND,
                                     .attachmentMode = 6};
    struct EffectModel *impact = (struct EffectModel *)&s_records[IMPACT];
    impact->callbackKind = 0xFFFF;
    s_entries.entries[0] = (EffectEntry){.ribbonId = -1, .lightId = -1, .playerMask = 3, .impactRef = IMPACT, .offsetRef = OFFSET,
                                         .rotationRef = ROTATION, .scaleRef = SCALE, .directionRef = DIRECTION, .sineWaveRef = WAVE,
                                         .physicsRef = PHYSICS, .colorRef = COLOR, .generalRef = GENERAL};
}

/** Fills the pool as the game does at the start of a match: every slot is free and the first one leads. */
static void fill_pool(void) {
    memset(&s_pool, 0, sizeof s_pool);
    for (int i = 0; i < POOL; ++i)
        s_pool.effects[i].inst.kind = 2;
    List_InitializeIntrusive(&s_pool.free, offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    for (int i = 0; i < POOL; ++i)
        List_AppendIntrusive(&s_pool.free, &s_pool.effects[i]);
    List_InitializeIntrusive(&s_pool.groups, offsetof(Shared_Particle, drawLast), offsetof(Shared_Particle, groupNext));
    for (int i = 0; i < 3; ++i)
        List_InitializeIntrusive(&s_pool.lists[i], offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    s_pool.resource = (void *)s_pack;
}

static void fill_world(void) {
    memset(&s_owner, 0, sizeof s_owner);
    s_owner.kind = 1;
    for (int i = 0; i < FIGHTERS; ++i) {
        memset(&s_fighter[i], 0, sizeof s_fighter[i]);
        s_fighter[i].definition[0] = 1;
        s_fighter[i].actor.definition = s_fighter[i].definition;
        s_fighter[i].actor.kind = 1;
        s_fighter[i].health = 100 * BLOW;
    }
}

void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) { *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z}; }
void Graphu64_InterpolateVector(CVector3 *out, f32 amount, void *a, void *b) { (void)amount; (void)b; *out = *(CVector3 *)a; }
s32 CCollision_TestSegmentPolygon(ActorMotion *ray, BoxContactPolygon *polygon, s32 keep) { (void)ray; (void)polygon; (void)keep; return 1; }
int InstHdr_UsesDefaultDefinitionHandling(LevelActor *actor) { (void)actor; return 0; }
void Player_ReleaseObjectHandles(struct ItemsHandleOwner *owner) { (void)owner; Test_Check(false, "the Razor Wind did not come back to its owner"); }
void *Particle_GetEffectResource(void *particle) { (void)particle; Test_Check(false, "the actor is not of the pushed kind"); return NULL; }
void Player_AddSlowMotion(void *actor, f32 scale) { (void)actor; (void)scale; Test_Check(false, "the actor is not of the pushed kind"); }
void Particle_FinishActorEffects(void *effect) { (void)effect; }

/** The direct damage of a contact effect, as the handler of the effect takes it from the style the contact passes. */
void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 delay, CVector3 position, ContactEffectStyle style) {
    (void)source; (void)position;
    Test_Check(effect == 2 && delay == -1, "the contact delivers the direct damage at once");
    for (int i = 0; i < FIGHTERS; ++i) {
        if (target == &s_fighter[i].actor) {
            Shared_DamageParameters damage;
            memcpy(&damage, &style, sizeof damage);
            s_fighter[i].health -= damage.damage / 256;
            ++s_fighter[i].hits;
            return;
        }
    }
    Test_Check(false, "the contact hurts one of the fighters");
}

s32 Defs_FindSortedGroupRange(u32 *keys, s32 count, u32 group, s32 *first, s32 *last) {
    (void)keys;
    for (s32 i = 0; i < count; ++i) {
        if (s_keys.keys[i] == group) {
            *first = *last = 0;
            return 1;
        }
    }
    return 0;
}
void *GetPackSection(void *table, s32 index) { return ((void **)table)[index]; }
s32 Graphu64_NextRandom(void) { return 0; }
f32 Rumble_SamplePackedFloatRange(s32 cell) { (void)cell; return 0.0f; }
f32 Menu_ExpandFloatHighWord(u16 word) { (void)word; return 0.0f; }
void Graphu64_NormalizeVec3(f32 *vector) { (void)vector; }
void Graphu64_TransformPoint(void *matrix, void *in, void *out) { (void)matrix; memcpy(out, in, sizeof(CVector3)); }
void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale) { *out = (CVector3){in->x * scale, in->y * scale, in->z * scale}; }
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) { *out = (CVector3){a->x + b->x, a->y + b->y, a->z + b->z}; }
void MatrixFromQuaternion(f32 *quaternion, f32 *matrix) { (void)quaternion; (void)matrix; }
void Textload_LocateTextureResource(u32 *bits, s32 texture) { (void)bits; (void)texture; }
void GameObject_ResetActorMotion(Shared_Particle *effect) { (void)effect; }
void R_InterpGlobalCutOwner(uint64_t owner) { (void)owner; }
void Particle_Attach(Shared_Particle *effect, s32 a, s32 b) { (void)effect; (void)a; (void)b; }
void Fx_DetachParticleSwooshes(void *world, void *effect) { (void)world; (void)effect; }
void Gdynlight_ReleaseLight(IntrusiveList *pool, struct CDLight_t *light) { (void)pool; (void)light; }

/** Throws a Razor Wind of a kind from the owner and tells which pool slot it took. */
static Shared_Particle *throw_razor_wind(s32 kind) {
    const CVector3 still = {0.0f, 0.0f, 0.0f};
    const CQuatern turn = {0.0f, 0.0f, 0.0f, 1.0f};
    CVector3 place = {0.0f, 0.0f, 0.0f};
    Test_Check(Particle_SpawnEffectGroup(&s_pool, &s_owner, &s_owner, NULL, NULL, kind, still, turn, place, NULL, -3, 1) == 1,
               "a throw spawns its one effect");
    Shared_Particle *razor = s_pool.last;
    Test_Check(razor != NULL && razor->inst.type == kind && razor->owner == &s_owner, "and it is the Razor Wind of the owner");
    return razor;
}

/** Flies a Razor Wind once through the box of a fighter and tells how many faces took it. */
static s32 fly_through(Shared_Particle *razor, int fighter) {
    static CVector3 box[8] = {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}, {-1, 1, -1}, {1, 1, -1}, {1, 1, 1}, {-1, 1, 1}};
    static CCollisionInfo2_t settings;
    static ActorMotion ray;
    const CVector3 speed = {0.0f, 0.0f, 100.0f};
    CVector3 origin = {0.0f, 0.0f, -50.0f};

    memset(&ray, 0, sizeof ray);
    razor->inst.velocity = speed;
    ray.actor = (LevelActor *)razor;
    ray.motionSettings = &settings;
    ray.velocity = speed;
    ray.blend = 1.0f;
    return CInstanceCollision_TestBoxFaces(&ray, &s_fighter[fighter].actor, &origin, box, NULL, -1);
}

/** Ends a throw: the owner has caught it or it burst, and its slot goes back to the pool. */
static void end_throw(Shared_Particle *razor) {
    const void *free_head = s_pool.free.head;
    Particle_Release(&s_pool, razor);
    Test_Check(s_pool.free.head == razor && free_head != razor, "the slot goes back to the head of the pool");
}

/** Spams the Razor Wind at one fighter. Each throw takes the slot of the last one and must hurt the fighter once. */
static void test_rapid_throws_at_one_fighter(void) {
    Shared_Particle *last = NULL;

    fill_pool();
    fill_world();
    for (int throw_no = 0; throw_no < THROWS; ++throw_no) {
        const s32 kind = throw_no % 3 == 2 ? RAZOR_WIND_CHARGED : RAZOR_WIND;
        Shared_Particle *razor = throw_razor_wind(kind);
        const int before = s_fighter[0].hits;

        Test_Check(throw_no == 0 || razor == last, "the throw takes the slot the throw before it gave back");
        Test_Check(fly_through(razor, 0) == 1, "the throw touches the fighter");
        Test_Check(s_fighter[0].hits == before + 1, "and hurts it");
        Test_Check(razor->lastHit == &s_fighter[0].actor, "the throw remembers the fighter it struck");
        Test_Check(fly_through(razor, 0) == 1 && s_fighter[0].hits == before + 1, "the way back through the same fighter hurts it no more");
        last = razor;
        end_throw(razor);
    }
    Test_Check(s_fighter[0].hits == THROWS, "every throw hurt the fighter");
    Test_Check(s_fighter[0].health == (100 - THROWS) * BLOW, "and its health fell by a blow for each");
}

/** A throw that strikes one fighter, then another, then the first again hurts each of them. The next throw does the same. */
static void test_throw_through_two_fighters(void) {
    fill_pool();
    fill_world();
    for (int throw_no = 0; throw_no < THROWS; ++throw_no) {
        Shared_Particle *razor = throw_razor_wind(RAZOR_WIND);
        const int pass[3] = {0, 1, 0};

        for (int step = 0; step < 3; ++step)
            Test_Check(fly_through(razor, pass[step]) == 1, "the throw touches the fighter of the pass");
        end_throw(razor);
    }
    Test_Check(s_fighter[0].hits == 2 * THROWS && s_fighter[1].hits == THROWS, "each pass at another fighter than the last one hurts");
}

/** A pack may name a contact effect the table has no row for. The effect spawns as one without a callback. */
static void test_effect_number_past_the_table(void) {
    struct EffectModel *impact = (struct EffectModel *)&s_records[IMPACT];
    const s32 rows = sizeof g_effectCallbackFlags / sizeof g_effectCallbackFlags[0];
    const s32 numbers[] = {-1, rows, 0xFFFE, 0xFFFF};

    g_effectCallbackFlags[rows - 1].flags = 5U;
    Test_Check(Events_CallbackFlags(rows - 1) == 5U, "the last row has its flags");
    g_effectCallbackFlags[rows - 1].flags = 0U;
    fill_pool();
    fill_world();
    for (size_t i = 0; i < sizeof numbers / sizeof numbers[0]; ++i) {
        Test_Check(Events_CallbackFlags(numbers[i]) == 0U, "a number without a row has no flags");
        impact->callbackKind = (u16)numbers[i];
        end_throw(throw_razor_wind(RAZOR_WIND));
    }
    impact->callbackKind = 0xFFFF;
}

int main(void) {
    fake_pack();
    test_effect_number_past_the_table();
    test_rapid_throws_at_one_fighter();
    test_throw_through_two_fighters();
    puts("razor_wind_hits: ok");
    return 0;
}

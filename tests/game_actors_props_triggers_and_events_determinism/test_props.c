/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Destructible props. The real damage hook takes hits, the real state request destroys a prop, and
 * the destroyed state sends the real area damage at the other props, so one hit can set off a
 * chain. The body sizes are stood in here. */
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "harness.h"

extern void Events_ApplyDamageEvent(LevelActor *source, LevelActor *target, s32 kind,
                                    CVector3 position, Shared_DamageParameters params, s32 falloff,
                                    s32 knockback, s32 flags);
extern void Scene_ApplyDamageToTypeOneActors(Shared_World *world, s32 damage, s32 flags);

enum { PROPS = 4, FULL_HEALTH = 100, TAKES_ALL_HITS = 3, BLAST_FLAGS = 0x200 };

f32 Gobjinst_GetActorHeight(void *actor) {
    (void)actor;
    return 10.0f;
}

f32 Gobjinst_GetActorRadius(LevelActor *actor) {
    (void)actor;
    return 5.0f;
}

f32 Events_GetActorSizeScale(u8 *kind) {
    (void)kind;
    return 1.0f;
}

s32 Gobjinst_FindNearestBoneBounds(void *actor, CVector3 position, struct Shield *bounds) {
    (void)actor;
    (void)position;
    (void)bounds;
    return 0;
}

static struct Descriptor s_definition;
static LevelActor *s_props;
static int s_exploded[PROPS];
static int s_order[PROPS];
static int s_blasts;

static void explode(LevelActor *prop, struct Dest *behavior) {
    const int index = (int)(prop - s_props);
    const Shared_DamageParameters blast = {.radius = 500, .damage = 200, .impulse = 0};
    (void)behavior;
    s_exploded[index]++;
    s_order[s_blasts++] = index;
    for (int other = 0; other < PROPS; other++) {
        if (other != index) {
            Events_ApplyDamageEvent(&s_props[other], prop, 0, prop->position0, blast, 1, 0,
                                    BLAST_FLAGS);
        }
    }
}

/* One table: the header row, the intact state, the destroyed state and the end row. */
static union {
    struct ActorStateTable table;
    StateEntry rows[4];
} s_states;

static void build_tables(void) {
    memset(&s_states, 0, sizeof s_states);
    s_states.rows[1] = (StateEntry){.id = 0};
    s_states.rows[2] = (StateEntry){.id = 1, .enter = explode};
    s_states.rows[3] = (StateEntry){.id = -1};

    memset(&s_definition, 0, sizeof s_definition);
    const s32 definitionKind = 5;
    memcpy(s_definition.pad0, &definitionKind, sizeof definitionKind);
    s_definition.damage.flags = TAKES_ALL_HITS;
    for (int stage = 0; stage < 4; stage++) {
        static const u8 thresholds[4] = {75, 50, 25, 10};
        s_definition.damage.threshold[stage] = thresholds[stage];
        s_definition.damage.model[stage] = (u8)(stage + 1);
        s_definition.damage.time[stage] = (u8)(stage + 5);
    }
}

/* Every field the units read is set here over the fill. */
static void spawn(LevelActor *prop, float x) {
    prop->kind = 0;
    prop->team = 0;
    prop->renderPass = 0;
    prop->flags = 0;
    prop->type = 0;
    prop->definition = &s_definition;
    prop->position0 = (CVector3){x, 0.0f, 0.0f};
    prop->position1 = (CVector3){0.0f, 0.0f, 0.0f};
    prop->eyeHeight = 0.0f;
    prop->renderFlags = 0;
    prop->behavior.hit = NULL;
    DamageAI_InitializeDispatch(prop, &prop->behavior);
    prop->behavior.table = &s_states;
    prop->behavior.entry = NULL;
    prop->behavior.state = -1;
    prop->behavior.flags = 0;
    prop->behavior.busy = 0;
    prop->behavior.sound = 0;
    prop->behavior.health = FULL_HEALTH;
    prop->behavior.maxHealth = FULL_HEALTH;
    Test_Check(Actor_RequestActorState(prop, &prop->behavior, 0) == 1, "a prop spawns intact");
}

static void hash_prop(Digest *digest, const LevelActor *prop) {
    Digest_Int(digest, prop->behavior.health);
    Digest_Int(digest, (uint8_t)prop->behavior.state);
    Digest_Int(digest, (uint8_t)prop->behavior.requestedState);
    Digest_Int(digest, prop->behavior.actionTimer);
    Digest_Int(digest, prop->behavior.actionDuration);
    Digest_Int(digest, prop->behavior.busy);
    Digest_Int(digest, (uint8_t)prop->team);
    Digest_Int(digest, prop->flags);
    Digest_Float(digest, prop->behavior.stateTimer);
}

/* The props stand so that the first reaches the second and third, the third the second and, weakly,
 * the fourth. */
static void build_row(unsigned char poison) {
    static const float places[PROPS] = {0.0f, 10.0f, 20.0f, 40.0f};
    Harness_FreshWorld(poison);
    g_gameSettings.local = 1;
    build_tables();
    s_props = Harness_Poisoned(PROPS * sizeof *s_props, poison);
    memset(s_exploded, 0, sizeof s_exploded);
    s_blasts = 0;
    for (int i = 0; i < PROPS; i++) {
        spawn(&s_props[i], places[i]);
        g_world.kind1[i] = &s_props[i];
    }
}

static uint64_t hash_row(void) {
    Digest digest;
    Digest_Start(&digest);
    for (int i = 0; i < PROPS; i++) {
        hash_prop(&digest, &s_props[i]);
        Digest_Int(&digest, s_exploded[i]);
    }
    for (int i = 0; i < s_blasts; i++) {
        Digest_Int(&digest, s_order[i]);
    }
    free(s_props);
    s_props = NULL;
    return digest.value;
}

/* Hits the first prop alone with the amount given, twice. */
static uint64_t run_accumulation(int amount, unsigned char poison) {
    build_row(poison);
    g_world.kind1Count = 1;
    Scene_ApplyDamageToTypeOneActors(&g_world, amount, 0);
    Test_Check(s_props[0].behavior.health == FULL_HEALTH - amount,
               "a hit lowers the health by its damage");
    Scene_ApplyDamageToTypeOneActors(&g_world, amount, BLAST_FLAGS);
    Test_Check(s_props[0].behavior.health == FULL_HEALTH - 2 * amount, "hits add up");
    for (int i = 1; i < PROPS; i++) {
        Test_Check(s_props[i].behavior.health == FULL_HEALTH,
                   "a hit on one prop leaves the others");
    }
    return hash_row();
}

static void check_damage_stages(void) {
    build_row(POISON_A);
    g_world.kind1Count = 1;
    Scene_ApplyDamageToTypeOneActors(&g_world, 25, 0);
    Test_Check(s_props[0].team == 1, "a threshold itself does not reach its stage");
    Scene_ApplyDamageToTypeOneActors(&g_world, 35, 0);
    Test_Check(s_props[0].team == 2 && s_props[0].behavior.actionDuration == 6,
               "below half is the second stage");
    Scene_ApplyDamageToTypeOneActors(&g_world, 35, 0);
    Test_Check(s_props[0].team == 4 && s_props[0].behavior.actionTimer == 4,
               "below a tenth is the last stage");

    s_definition.damage.flags = 1;
    Scene_ApplyDamageToTypeOneActors(&g_world, 100, BLAST_FLAGS);
    Test_Check(s_props[0].behavior.health == 5, "a prop without the blast flag ignores a blast");
    s_definition.damage.flags = 2;
    Scene_ApplyDamageToTypeOneActors(&g_world, 100, 0);
    Test_Check(s_props[0].behavior.health == 5, "a prop for blasts alone ignores a plain hit");

    g_world.kind1Count = 0;
    Scene_ApplyDamageToTypeOneActors(&g_world, 100, BLAST_FLAGS);
    Test_Check(s_props[0].behavior.health == 5 && s_blasts == 0, "no registered prop, no damage");
    hash_row();
}

static uint64_t run_chain(int firstHit, unsigned char poison) {
    build_row(poison);
    g_world.kind1Count = 1;
    Scene_ApplyDamageToTypeOneActors(&g_world, firstHit, 0);
    if (firstHit >= FULL_HEALTH) {
        Test_Check(s_blasts == 3 && s_order[0] == 0 && s_order[1] == 1 && s_order[2] == 2,
                   "the blast sets off its neighbours in turn");
        Test_Check(s_exploded[0] == 1 && s_exploded[1] == 1 && s_exploded[2] == 1 &&
                       s_exploded[3] == 0,
                   "each destroyed prop explodes once");
        Test_Check(s_props[0].behavior.health == 0 && s_props[2].behavior.health == 0,
                   "health stops at zero");
        Test_Check(s_props[3].behavior.health > 0 && s_props[3].behavior.health < FULL_HEALTH,
                   "the far prop is only damaged");
        const s32 farHealth = s_props[3].behavior.health;

        Scene_ApplyDamageToTypeOneActors(&g_world, firstHit, 0);
        Test_Check(s_blasts == 3, "a destroyed prop does not explode again");

        spawn(&s_props[1], 10.0f);
        Test_Check(s_props[1].behavior.health == FULL_HEALTH && s_props[1].behavior.state == 0,
                   "a respawned prop is whole");
        Test_Check(s_props[0].behavior.state == 1 && s_props[3].behavior.health == farHealth,
                   "a respawn leaves the other props");
        g_world.kind1[0] = &s_props[1];
        Scene_ApplyDamageToTypeOneActors(&g_world, FULL_HEALTH, 0);
        Test_Check(s_blasts == 4 && s_exploded[1] == 2, "a respawned prop can explode again");
    } else {
        Test_Check(s_blasts == 0, "a weak hit starts no chain");
    }
    return hash_row();
}

void Suite_Props(void) {
    check_damage_stages();
    const uint64_t light = Harness_Deterministic(run_accumulation, 7,
                                                 "accumulated damage does not depend on the fill");
    const uint64_t heavy = Harness_Deterministic(run_accumulation, 31,
                                                 "accumulated damage does not depend on the fill");
    Test_Check(light != heavy, "other damage gives another digest");
    const uint64_t chain =
        Harness_Deterministic(run_chain, FULL_HEALTH, "a chain does not depend on the fill");
    const uint64_t calm =
        Harness_Deterministic(run_chain, FULL_HEALTH - 1, "a weak hit does not depend on the fill");
    Test_Check(chain != calm, "a chain and a weak hit differ");
}

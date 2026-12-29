/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The world snapshot over a small world of the test, and one real MoTech session that carries it. */
#include <setjmp.h>
#include <stdarg.h>
#include <string.h>

#include "test_check.h"

#include "fighter/fighter_force.h"
#include "motech/session.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/WORLD_SNAPSHOT.H"

Shared_World g_world;
GameSession g_gameSession;

enum { POOL = 4, ACTORS = 900, PROJECTILE_A = 0, PROJECTILE_B = 5, HARMLESS = 9, ENTITIES = 6 };

static SharedPlayer s_players[POOL];
static Shared_PlayerSettingsRecord s_records[POOL];
static LevelActor s_actors[ACTORS];
static jmp_buf s_fatalJump;
static bool s_fatalExpected;

void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    (void)fputc('\n', stderr);
    va_end(args);
    if (s_fatalExpected) {
        longjmp(s_fatalJump, 1);
    }
    exit(EXIT_FAILURE);
}

/* Only its address is read: the actor that runs it is a platform or lift. */
void PlayerMatrix_UpdateTriggeredMotion(struct LevelActor *actor, struct Dest *behavior) {
    (void)actor;
    (void)behavior;
}

static void set_vector(CVector3 *out, float x, float y, float z) {
    out->x = x;
    out->y = y;
    out->z = z;
}

static void fill_fighter(SharedPlayer *player, float x, int health, int team) {
    set_vector(&player->actor.position0, x, 64.5f, -12.25f);
    set_vector(&player->actor.position1, 1.5f, -9.0f, 0.25f);
    player->actor.yaw = 1.25f;
    player->pitch = -0.5f;
    player->viewPitch = 0.125f;
    player->health = health;
    player->selectedWeapon = 7;
    player->actionState = 3;
    player->actor.team = (s8)team;
    player->actor.flags = 0x2100;
    player->inputFlags = 0x2000;
    player->record = &s_records[player - s_players];
    s_records[player - s_players] = (Shared_PlayerSettingsRecord){.score = 12};
}

static void fill_projectile(int slot, int type, const SharedPlayer *owner, float x) {
    Shared_Particle *particle = &g_world.batchSlotPool.effects[slot];
    particle->list = &g_world.batchSlotPool.lists[0];
    particle->inst.type = (u16)type;
    set_vector(&particle->inst.pos, x, 100.0f, 7.0f);
    set_vector(&particle->inst.velocity, -3.0f, 0.5f, 40.0f);
    particle->owner = (void *)owner;
    particle->desc = NULL;
    particle->time = 4.0f;
    particle->flags = 0;
}

static void fill_mover(int index, float y) {
    LevelActor *actor = &s_actors[index];
    actor->behavior.enter = (ActorStateCallback *)PlayerMatrix_UpdateTriggeredMotion;
    set_vector(&actor->position0, 500.0f, y, -500.0f);
    actor->yaw = -2.0f;
    actor->behavior.state = 3;
}

/* Two fighters in seats 0 and 3, two projectiles that hurt, one that does not and one lift. All memory the snapshot does
 * not read holds the fill byte. */
static void build_world(int fill) {
    memset(&g_world, fill, sizeof g_world);
    memset(&g_gameSession, fill, sizeof g_gameSession);
    memset(s_players, fill, sizeof s_players);
    memset(s_actors, fill, sizeof s_actors);
    CPlayerPool *pool = &g_gameSession.menu[0];
    pool->m_Players = s_players;
    pool->count = POOL;
    pool->m_ActiveList.head = &s_players[0];
    s_players[0].next = &s_players[3];
    s_players[3].next = NULL;
    fill_fighter(&s_players[0], 10.0f, 100, 1);
    fill_fighter(&s_players[3], 900.0f, 57, 2);
    for (int i = 0; i < WORLD_PROJECTILE_IDS; i++) {
        g_world.batchSlotPool.effects[i].list = NULL;
    }
    fill_projectile(PROJECTILE_A, 1009, &s_players[0], 20.0f);
    fill_projectile(PROJECTILE_B, 1004, &s_players[3], 6000.0f);
    fill_projectile(HARMLESS, 5, &s_players[0], 0.0f);
    for (int i = 0; i < ACTORS; i++) {
        s_actors[i].behavior.enter = NULL;
    }
    fill_mover(1, 32.0f);
    g_world.actors = s_actors;
    g_world.actorCount = 3;
}

static int gather(MoTechEntityRef *out) {
    const MoTechReplicationOps *ops = World_ReplicationOps();
    return ops->gather(ops->self, out, MOTECH_ENTITY_MAX);
}

static void test_tables(void) {
    Test_Check(motech_replication_ops_check(World_ReplicationOps()) == MOTECH_OK, "the replication table is accepted");
    const MoTechStateSet *state = World_StateSet();
    Test_Check(motech_state_check(state) == MOTECH_OK, "the state set is accepted");
    Test_Check(state->count == 1 && strcmp(state->parts[0].name, "random") == 0, "the one part is named random");
    size_t count = 0;
    const FighterForceRow *rows = FighterForce_Rows(&count);
    for (size_t i = 0; i < count; i++) {
        Test_Check(World_EffectHurts(rows[i].effect), "every shot and blast of a weapon is replicated");
    }
    Test_Check(World_EffectHurts(1034) && World_EffectHurts(1078) && World_EffectHurts(1035),
               "a mine is replicated from the throw to the blast");
    Test_Check(!World_EffectHurts(5) && !World_EffectHurts(1283), "an effect that hurts nobody is not");
}

static void test_random_part(void) {
    const MoTechStatePart *part = &World_StateSet()->parts[0];
    Com_RngReseed(7);
    uint8_t saved[COM_RNG_SNAPSHOT_BYTES];
    size_t size = 0;
    Test_Check(part->save(part->self, saved, sizeof saved, &size) == MOTECH_OK && size == sizeof saved, "saved");
    uint64_t before = 0;
    Test_Check(part->hash(part->self, &before) == MOTECH_OK, "hashed");
    uint32_t first[100];
    for (int i = 0; i < 100; i++) {
        first[i] = motech_rng_next_u32(Com_RngSharedAuthority());
    }
    Test_Check(part->restore(part->self, saved, size) == MOTECH_OK, "restored");
    uint64_t after = 0;
    Test_Check(part->hash(part->self, &after) == MOTECH_OK && after == before, "the hash is that of the save");
    for (int i = 0; i < 100; i++) {
        Test_Check(motech_rng_next_u32(Com_RngSharedAuthority()) == first[i], "the same numbers again");
    }
    Test_Check(part->save(part->self, saved, sizeof saved - 1, &size) == MOTECH_ERR_FULL, "no room is refused");
}

static void test_digest(void) {
    build_world(0xAA);
    const uint64_t first = World_SnapshotDigest();
    build_world(0x55);
    Test_Check(World_SnapshotDigest() == first, "equal state over different bytes gives one digest");
    s_players[3].actor.position0.x += 1.0f;
    Test_Check(World_SnapshotDigest() != first, "a moved fighter changes the digest");
}

static void test_entities(void) {
    build_world(0);
    const MoTechReplicationOps *ops = World_ReplicationOps();
    static MoTechEntityRef before[MOTECH_ENTITY_MAX], after[MOTECH_ENTITY_MAX];
    Test_Check(gather(before) == 5, "two fighters, two projectiles and one lift");
    Test_Check(before[0].id == 0 && before[1].id == 3 && before[2].id == WORLD_PROJECTILE_FIRST + PROJECTILE_A &&
                   before[3].id == WORLD_PROJECTILE_FIRST + PROJECTILE_B && before[4].id == WORLD_MOVER_FIRST,
               "the ids rise by kind");
    WorldProjectileState shot;
    Test_Check(ops->read(ops->self, &before[3], &shot) == MOTECH_OK && shot.owner == 3 && shot.type == 1004,
               "a projectile names the seat of its owner");

    s_players[0].health = 0;
    Test_Check(gather(after) == 5 && after[0].generation == before[0].generation, "a death keeps the generation");
    s_players[0].health = 100;
    Test_Check(gather(after) == 5 && after[0].generation == (uint8_t)(before[0].generation + 1) &&
                   after[1].generation == before[1].generation,
               "a respawn in one slot changes its generation alone");

    g_world.batchSlotPool.effects[PROJECTILE_A].list = NULL;
    Test_Check(gather(after) == 4, "a freed slot leaves");
    fill_projectile(PROJECTILE_A, 1009, &s_players[0], 20.0f);
    Test_Check(gather(after) == 5 && after[2].generation == (uint8_t)(before[2].generation + 1), "a reused slot");
    g_world.batchSlotPool.effects[PROJECTILE_A].time = 0.0f;
    Test_Check(gather(after) == 5 && after[2].generation == (uint8_t)(before[2].generation + 2),
               "a slot reused between two gathers");

    Test_Check(ops->priority(ops->self, &before[1], 0) == 255, "a fighter is most urgent");
    const uint8_t near = ops->priority(ops->self, &before[2], 0);
    const uint8_t far = ops->priority(ops->self, &before[3], 0);
    Test_Check(near > far && far > 0 && near < 255, "urgency falls with distance");
    Test_Check(ops->priority(ops->self, &before[2], 40) == 128, "a viewer without a fighter");

    size_t size = 1;
    Test_Check(ops->baseline_save(ops->self, NULL, 0, &size) == MOTECH_OK && size == 0, "the log is empty");
    Test_Check(ops->baseline_load(ops->self, NULL, 0) == MOTECH_OK, "an empty log loads");
    Test_Check(ops->baseline_load(ops->self, &size, 1) != MOTECH_OK, "a log with bytes is refused");
    Test_Check(ops->log_apply(ops->self, 1, &size, 1) != MOTECH_OK, "an entry is refused");
}

static void test_too_many(void) {
    build_world(0);
    for (int i = 0; i < ACTORS; i++) {
        fill_mover(i, 0.0f);
    }
    g_world.actorCount = ACTORS;
    s_fatalExpected = true;
    volatile bool stopped = true;
    if (setjmp(s_fatalJump) == 0) {
        (void)World_SnapshotDigest();
        stopped = false;
    }
    s_fatalExpected = false;
    Test_Check(stopped, "more ids than a snapshot holds stops the run");
}

/* ---- one real session: a host and a client over the loopback backend ---- */

enum { ENDPOINTS = 2, ROUNDS = 600, HOST_PORT = 1 };

static double s_now;
static MoTechNetLoopback *s_network;
static MoTechNetApi s_apis[ENDPOINTS];
static const MoTechNetApi *s_transports[ENDPOINTS][1];
static MoTechSession *s_sessions[ENDPOINTS];
static bool s_joined;

static double now_seconds(void *user) {
    (void)user;
    return s_now;
}

static int step_world(void *self, const MoTechSimInput *input) {
    (void)self;
    (void)input;
    return MOTECH_OK;
}

static int step_move(void *self, MoTechParticipantId participant, const MoTechMoveCmd *cmd, void *state) {
    (void)self;
    (void)participant;
    (void)cmd;
    (void)state;
    return MOTECH_OK;
}

static int participant_save(void *self, MoTechParticipantId participant, void *state) {
    (void)self;
    memset(state, (int)participant + 1, sizeof(uint32_t));
    return MOTECH_OK;
}

static int participant_load(void *self, MoTechParticipantId participant, const void *state) {
    (void)self;
    (void)participant;
    (void)state;
    return MOTECH_OK;
}

static MoTechSharedRandom *shared_random(void *self) {
    (void)self;
    return NULL;
}

static const MoTechSimOps s_sim = {
    .table = {(uint32_t)sizeof(MoTechSimOps), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
    .capabilities = MOTECH_SIM_CAP_STEP_WORLD | MOTECH_SIM_CAP_STEP_MOVE | MOTECH_SIM_CAP_PARTICIPANT_STATE |
                    MOTECH_SIM_CAP_SHARED_RANDOM,
    .participant_state_bytes = sizeof(uint32_t),
    .step_world = step_world,
    .step_move = step_move,
    .participant_save = participant_save,
    .participant_load = participant_load,
    .shared_random = shared_random,
};

static void session_open(uint32_t endpoint) {
    const bool host = endpoint == 0;
    MoTechSessionConfig config = {
        .table = {(uint32_t)sizeof(MoTechSessionConfig), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
        .role = host ? MOTECH_NET_HOST : MOTECH_NET_CLIENT,
        .transport_count = 1,
        .transports = s_transports[endpoint],
        .sim = &s_sim,
        .replication = World_ReplicationOps(),
        .clock = now_seconds,
        .name = host ? "host" : "guest",
        .rules = {.tick_rate = {60, MOTECH_NS_PER_SECOND}, .tier = MOTECH_SIM_TIER_PREDICT},
    };
    if (host) {
        config.match_seed = 99;
        config.max_peers = 1;
        config.max_participants = 4;
        config.snapshot_ticks = 1;
        config.bytes_per_second = MOTECH_SESSION_USUAL_BYTES_PER_SECOND;
    } else {
        config.seat_mask = 1;
    }
    Test_Check(motech_session_create(&config, &s_sessions[endpoint]) == MOTECH_OK, "a session is created");
}

static void network_round(void) {
    s_now += 1.0 / 60.0;
    motech_net_loopback_advance(s_network, 1000000000u / 60u);
    for (uint32_t i = 0; i < ENDPOINTS; i++) {
        Test_Check(motech_session_pump(s_sessions[i]) == MOTECH_OK, "pumped");
        MoTechSessionEvent event;
        while (motech_session_poll(s_sessions[i], &event) == 1) {
            s_joined = s_joined || event.kind == MOTECH_SESSION_EVENT_JOINED;
        }
    }
}

/* Every declared field of the entity on the client equals that of the host within its bits. */
static void check_view(const MoTechEntityView *view) {
    const MoTechReplicationOps *ops = World_ReplicationOps();
    const MoTechEntityClass *schema = &ops->classes[view->entity.entity_class];
    uint8_t host[MOTECH_ENTITY_STATE_MAX_BYTES];
    Test_Check(ops->read(ops->self, &view->entity, host) == MOTECH_OK, "the host holds the entity");
    for (uint16_t i = 0; i < schema->field_count; i++) {
        const MoTechFieldDef *field = &schema->fields[i];
        uint32_t sent = 0, received = 0;
        memcpy(&sent, host + field->offset, sizeof sent);
        memcpy(&received, (const uint8_t *)view->newer + field->offset, sizeof received);
        if (field->kind == MOTECH_FIELD_TURN) {
            sent >>= 32u - field->bits;
            received >>= 32u - field->bits;
        }
        Test_Check(sent == received, "a field arrives equal within its bits");
    }
}

static void test_session(uint32_t loss_per_10000) {
    build_world(0);
    s_players[3].health = -20;
    const MoTechNetLoopbackConfig link = {
        .table = {(uint32_t)sizeof(MoTechNetLoopbackConfig), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
        .seed = 3,
        .endpoint_count = ENDPOINTS,
        .loss_per_10000 = loss_per_10000,
    };
    s_now = 1.0;
    s_joined = false;
    Test_Check(motech_net_loopback_create(&link, &s_network) == MOTECH_OK, "a network");
    for (uint32_t i = 0; i < ENDPOINTS; i++) {
        Test_Check(motech_net_loopback_api(s_network, i, &s_apis[i]) == MOTECH_OK, "an endpoint");
        s_transports[i][0] = &s_apis[i];
        const MoTechNetConfig open = {
            .table = {(uint32_t)sizeof(MoTechNetConfig), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR},
            .role = i == 0 ? MOTECH_NET_HOST : MOTECH_NET_CLIENT,
            .max_peers = 1,
            .port = i == 0 ? HOST_PORT : 0,
        };
        Test_Check(s_apis[i].open(s_apis[i].self, &open) == MOTECH_OK, "an open link");
        session_open(i);
    }
    MoTechNetAddress address;
    Test_Check(s_apis[0].local_address(s_apis[0].self, MOTECH_NET_FAMILY_LOOPBACK, &address) == MOTECH_OK, "address");
    Test_Check(motech_session_join(s_sessions[1], 0, &address) == MOTECH_OK, "a join starts");
    for (int round = 0; round < ROUNDS && !s_joined; round++) {
        network_round();
    }
    Test_Check(s_joined, "the client joined");

    static MoTechEntityView views[MOTECH_ENTITY_MAX];
    uint64_t tick = 1;
    for (; tick <= 60; tick++) {
        Test_Check(motech_session_publish(s_sessions[0], tick) == MOTECH_OK, "published");
        network_round();
    }
    s_players[0].actor.position0.x = 77.0f; /* a change after the first snapshots arrives too */
    for (; tick <= 180; tick++) {
        Test_Check(motech_session_publish(s_sessions[0], tick) == MOTECH_OK, "published");
        network_round();
    }
    const MoTechTickTime time = {.tick = tick - 1};
    const int count = motech_session_entities(s_sessions[1], &time, views, MOTECH_ENTITY_MAX);
    Test_Check(count == ENTITIES - 1, "every entity reached the client");
    for (int i = 0; i < count; i++) {
        check_view(&views[i]);
    }
    Test_Check(World_SnapshotDigestOf(views, count) == World_SnapshotDigest(), "the received records have the digest of the host");
    for (uint32_t i = 0; i < ENDPOINTS; i++) {
        motech_session_destroy(s_sessions[i]);
    }
    motech_net_loopback_destroy(s_network);
}

int main(void) {
    test_tables();
    test_random_part();
    test_digest();
    test_entities();
    test_too_many();
    test_session(0);
    test_session(1000);
    return EXIT_SUCCESS;
}

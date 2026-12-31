/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pack_moa_level.c
 * @brief The level scripts of MoAExampleMods in the MoA plugin of MoTech: two switches, a platform, a lift and two sirens. The times in
 * the checks follow from the values below at 16 ticks a second, where every step is exact.
 */
#include "pack_moa_fixture.h"

enum { PLAYER = 1, BYSTANDER, SWITCH, ONCE, PLATFORM, LIFT, SIREN, RUNNER, OBJECTS };
enum { GROUP_SIREN = 2, GROUP_RUNNER = 3, GROUPS = 4 };
enum { CUE_SIREN, CUE_TRIGGER, CUE_LIFT_START, CUE_LIFT_STOP, CUE_LIFT_MOVE, CUES };
static constexpr MoTechTickRate RATE = {16, MOTECH_NS_PER_SECOND};
static const char *const CUE_NAMES[CUES] = {"siren", "trigger", "lift_start", "lift_stop", "lift_move"};

/** Who touches what, and when. */
static const struct {
    uint32_t tick;
    MoaEntity object, actor;
} TOUCHES[] = {{8, SWITCH, PLAYER},     /* starts the siren and calls the lift */
               {9, SWITCH, PLAYER},     /* the switch still waits */
               {20, SWITCH, BYSTANDER}, /* may not act */
               {60, SWITCH, PLAYER},    /* ends the siren, and the lift is on its way back */
               {100, ONCE, PLAYER},     /* starts the siren and ends the one that ran from the start */
               {130, ONCE, PLAYER},     /* it is spent */
               {140, LIFT, PLAYER}};    /* calls the lift */

/** Every member has 4 bytes. */
typedef struct Memory {
    uint32_t wrong;
    float rise[OBJECTS];
    uint32_t arrives[OBJECTS], trips[OBJECTS];
    float light[GROUPS];
} Memory;

typedef struct World {
    Stage stage;
    Memory memory;
    uint32_t heard[CUES];
} World;

static char g_root[64];

static uint32_t now(const World *world)
{
    return (uint32_t)world->stage.host->tick(world->stage.host);
}

/* ---- the scene ---- */

static bool alive(void *self, MoaEntity entity)
{
    (void)self;
    return entity >= PLAYER && entity < OBJECTS;
}

static bool may_act(void *self, MoaEntity actor, MoaEntity thing)
{
    (void)self;
    return actor == PLAYER && thing != PLAYER;
}

static bool at_goal(void *self, MoaEntity entity)
{
    const World *world = self;
    return now(world) >= world->memory.arrives[entity];
}

static void travel(void *self, MoaEntity entity, const MoTechMoaTravel *way)
{
    World *world = self;
    CHECK((entity == PLATFORM || entity == LIFT) && way->run_m == 0 && way->seconds == 2.0f);
    world->memory.rise[entity] = way->rise_m;
    world->memory.arrives[entity] = now(world) + (uint32_t)(way->seconds * (float)RATE.ticks);
    world->memory.trips[entity]++;
}

static void set_light(void *self, uint32_t group, float level)
{
    CHECK(group == GROUP_SIREN || group == GROUP_RUNNER);
    ((World *)self)->memory.light[group % GROUPS] = level;
}

static bool find_cue(void *self, uint32_t kind, const char *cue, uint32_t *value)
{
    (void)self;
    *value = 0;
    while (*value < CUES && strcmp(CUE_NAMES[*value], cue) != 0) ++*value;
    return kind == MF_SOUND && *value < CUES;
}

/* ---- the objects ---- */

static bool path(void *self, MoaEntity object, Pack_MoaPath *out)
{
    (void)self;
    *out = (Pack_MoaPath){.rise_m = 4.0f, .move_s = 2.0f, .go_delay_s = 0.25f, .return_delay_s = 0.25f};
    return object == PLATFORM || object == LIFT;
}

static bool zone(void *self, MoaEntity object, Pack_MoaZone *out)
{
    (void)self;
    *out = (Pack_MoaZone){.wait_s = 0.5f, .once = object == ONCE};
    return object == SWITCH || object == ONCE;
}

static bool lamp(void *self, MoaEntity object, Pack_MoaLamp *out)
{
    (void)self;
    *out = (Pack_MoaLamp){.light_group = object == SIREN ? GROUP_SIREN : GROUP_RUNNER,
                          .lit_level = 1.0f,
                          .dark_level = 0.25f,
                          .lit_s = 0.5f,
                          .dark_s = 0.25f,
                          .runs = object == RUNNER};
    return object == SIREN || object == RUNNER;
}

static size_t links(void *self, MoaEntity object, const MoaEntity **out)
{
    static const MoaEntity switched[] = {LIFT, SIREN}, once[] = {SIREN, RUNNER};
    (void)self;
    *out = object == ONCE ? once : switched;
    return 2;
}

/* ---- the world ---- */

static void *make(void)
{
    World *world = calloc(1, sizeof *world);
    if (!world) exit(2);
    world->stage.vfs = fx_mount(g_root, nullptr);
    world->stage.memory = &world->memory;
    world->stage.memory_bytes = world->stage.hashed_bytes = sizeof world->memory;
    world->stage.wrong = &world->memory.wrong;
    return world;
}

static int load(void *self)
{
    World *world = self;
    const Pack_MoaObjects objects = {.self = world, .path = path, .zone = zone, .lamp = lamp, .links = links};
    Pack_MoaConfig config = {.kind = PACK_MOA_LEVEL,
                             .host = world->stage.host,
                             .most = OBJECTS,
                             .scene = mf_scene(&world->stage),
                             .cues = {.self = world, .find = find_cue, .sound_kind = MF_SOUND, .light_kind = MF_FLASH},
                             .objects = &objects};
    config.scene.alive = alive;
    config.scene.may_act = may_act;
    config.scene.at_goal = at_goal;
    config.scene.travel = travel;
    config.scene.set_light = set_light;
    int status = Pack_MoaCreate(&config, &world->stage.moa);
    static const char *const scripts[] = {"trigger", "platform", "elevator", "siren"};
    for (size_t i = 0; status == MOTECH_OK && i < sizeof scripts / sizeof *scripts; i++)
        status = Pack_MoaLoad(world->stage.moa, world->stage.vfs, "turok3", scripts[i]);
    return status;
}

/** Sets the objects up inside the first tick, so the horn that sounds from the start is heard. */
static void attach_all(World *world)
{
    static const Pack_MoaPlace places[] = {{"turok3", "trigger", "Trigger", SWITCH}, {"turok3", "trigger", "Trigger", ONCE},
                                           {"turok3", "platform", "Platform", PLATFORM}, {"turok3", "elevator", "Elevator", LIFT},
                                           {"turok3", "siren", "Siren", SIREN},
                                           {"turok3", "siren", "Siren", RUNNER}};
    for (size_t i = 0; i < sizeof places / sizeof *places; i++) CHECK(Pack_MoaAttach(world->stage.moa, &places[i]) == MOTECH_OK);
}

/** The lift hums while it moves: from the ticks 11, 47 and 143 on until it arrives 32 ticks later. A load finds it humming. */
static void check_hum(const World *world)
{
    const uint32_t at = now(world);
    const bool moves = (at >= 11 && at < 43) || (at >= 47 && at < 79) || at >= 143;
    uint32_t count = 0;
    const MoTechMoaLoop *loops = motech_moa_loops(Pack_MoaPlugin(world->stage.moa), &count);
    CHECK(count == (moves ? 1 : 0));
    CHECK(count == 0 || (loops[0].entity == LIFT && loops[0].value == CUE_LIFT_MOVE));
}

static void tick(void *self)
{
    World *world = self;
    Pack_Moa *moa = world->stage.moa;
    if (now(world) == 0) attach_all(world);
    if (world->memory.wrong) { /* a guess that touches the switch and takes the platform away */
        CHECK(Pack_MoaTouch(moa, SWITCH, PLAYER) == MOTECH_OK);
        (void)motech_moa_detach(Pack_MoaPlugin(moa), PLATFORM);
    }
    for (size_t i = 0; i < sizeof TOUCHES / sizeof *TOUCHES; i++) {
        if (TOUCHES[i].tick == now(world)) CHECK(Pack_MoaTouch(moa, TOUCHES[i].object, TOUCHES[i].actor) == MOTECH_OK);
    }
    CHECK(motech_moa_tick(Pack_MoaPlugin(moa)) == MOTECH_OK);
    if (!world->stage.guessing) check_hum(world);
}

static void heard(void *self, const MoTechTickEvent *event)
{
    CHECK(event->value < CUES);
    ((World *)self)->heard[event->value % CUES]++;
}

static bool flag(const World *world, MoaEntity object, const char *behavior, const char *name)
{
    MoaValue out = {};
    const MoTechMoaField place = {object, behavior, name};
    CHECK(motech_moa_field(Pack_MoaPlugin(world->stage.moa), &place, &out) == MOTECH_OK);
    return out.as.boolean;
}

static void judge(const void *self, bool straight)
{
    const World *world = self;
    const Memory *memory = &world->memory;
    /* the platform leaves at the ticks 3, 39, 75, 111 and 147, the last time away from its place */
    CHECK(memory->trips[PLATFORM] == 5 && memory->rise[PLATFORM] == 4.0f && memory->arrives[PLATFORM] == 179);
    CHECK(flag(world, PLATFORM, "Platform", "away") && flag(world, PLATFORM, "Platform", "moving"));
    CHECK(memory->trips[LIFT] == 3 && memory->rise[LIFT] == 4.0f && memory->arrives[LIFT] == 175);
    CHECK(flag(world, SIREN, "Siren", "turning") && flag(world, SIREN, "Siren", "lit") && memory->light[GROUP_SIREN] == 1.0f);
    CHECK(!flag(world, RUNNER, "Siren", "turning") && memory->light[GROUP_RUNNER] == 0.25f);
    CHECK(flag(world, ONCE, "Trigger", "spent") && !flag(world, SWITCH, "Trigger", "spent"));
    if (!straight) return;
    /* 5 and 6 flashes of the switched siren, 9 of the other one, and three touches that count */
    CHECK(world->heard[CUE_SIREN] == 20 && world->heard[CUE_TRIGGER] == 3);
    CHECK(world->heard[CUE_LIFT_START] == 3 && world->heard[CUE_LIFT_STOP] == 2 && world->heard[CUE_LIFT_MOVE] == 0);
    CHECK(world->stage.lines == 0);
}

int main(void)
{
    static const Show level = {make, load, tick, heard, judge, RATE, 0x85974d2a63bdc0fc};
    fx_tree(g_root, sizeof g_root);
    mf_script(g_root, "turok3", "levels", "trigger");
    mf_script(g_root, "turok3", "levels", "platform");
    mf_script(g_root, "turok3", "levels", "elevator");
    mf_script(g_root, "turok3", "levels", "siren");
    mf_play(&level, "level");
    fx_drop(g_root);
    return failures != 0;
}

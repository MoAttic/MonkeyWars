/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pack_moa_weapon.c
 * @brief The weapon script of MoAExampleMods in the MoA plugin of MoTech, beside the hands in code/fighter/arms_trigger.c. Both
 * get the same buttons for every trigger, every second button, with and without a magazine, for people and for bots. In every
 * tick both have the same mode, shot, damage, rounds, clip and timers.
 */
#include <math.h>
#include <stddef.h>

#include "fighter/arms_trigger.h"
#include "pack_moa_fixture.h"

enum { HANDS = 40, BROKEN = HANDS + 1, SUPPLY_EVERY = 50, SUPPLY = 6, CUES = 6 };
static constexpr MoTechTickRate RATE = {30, MOTECH_NS_PER_SECOND};
static constexpr float STEP = 1.0f / 30.0f;

static const char *const CUE_NAMES[CUES] = {"fire", "alt_fire", "reload", "empty", "spin_up", "charge"};
enum { CUE_FIRE, CUE_ALT_FIRE, CUE_RELOAD, CUE_EMPTY, CUE_SPIN, CUE_CHARGE };

/** What a weapon did, by the script or by the C hands. Every member has 4 bytes. */
typedef struct Hand {
    int32_t rounds[PACK_WEAPON_MODES];
    uint32_t mode, shots;
    float damage, speed; /* of the last shot */
    uint32_t clips;      /* those of this tick, a bit each */
} Hand;

/** The C hands. */
typedef struct Twin {
    Hand did;
    ArmsHands hands;
    int32_t loaded;
    uint32_t cues[CUES];
} Twin;

typedef struct Memory {
    uint32_t wrong;
    Hand hands[HANDS];
    Twin twins[HANDS];
} Memory;

typedef struct World {
    Stage stage;
    Memory memory;
    Pack_WeaponSpec specs[HANDS];
    uint32_t heard[HANDS][CUES];
    bool bots;
} World;

static char g_root[64];

/* ---- the weapons ---- */

static Pack_WeaponMode mode_with(int trigger, uint32_t cost, float interval)
{
    return (Pack_WeaponMode){.trigger = (Pack_Trigger)trigger, .damage = 7.0f + (float)trigger, .interval = interval,
                             .windup = trigger >= PACK_TRIGGER_SPIN ? 0.25f : 0.0f, .cost = cost};
}

/** Makes one weapon of each kind. The place of an ammo_swap with a magazine, which no pack may have, goes to a melee weapon. */
static Pack_WeaponSpec spec_of(int i)
{
    const int trigger = i % PACK_TRIGGER_COUNT, second = i / PACK_TRIGGER_COUNT % 4;
    const bool full = i >= HANDS / 2, melee = full && second == PACK_SECOND_AMMO_SWAP;
    Pack_WeaponSpec spec = {.second_button = melee ? PACK_SECOND_NONE : (Pack_SecondButton)second,
                            .mode_count = melee || second == PACK_SECOND_NONE ? 1 : 2,
                            .ammo = {.store = melee ? PACK_AMMO_NONE : PACK_AMMO_POOL}};
    spec.modes[0] = mode_with(trigger, 1, 0.1f + 0.03f * (float)trigger);
    spec.modes[1] = mode_with((trigger + 2) % PACK_TRIGGER_COUNT, 2, 0.17f);
    if (full && !melee) {
        spec.ammo.magazine = 5;
        spec.ammo.reload_seconds = 0.4f;
    }
    return spec;
}

/* ---- the buttons ---- */

/** Draws a number that a weapon, a time and a salt fix, by the finalizer of splitmix64. A digest of so small a key hardly varies. */
static uint32_t draw(uint32_t hand, uint32_t when, uint32_t salt)
{
    uint64_t z = ((uint64_t)hand << 40U | (uint64_t)when << 8U | salt) + UINT64_C(0x9E3779B97F4A7C15);
    z = (z ^ z >> 30U) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ z >> 27U) * UINT64_C(0x94D049BB133111EB);
    return (uint32_t)(z ^ z >> 31U);
}

static bool second_at(uint32_t hand, uint32_t tick)
{
    return draw(hand, tick >> (1 + hand % 3), 2) % 3 == 0;
}

static Pack_MoaButtons buttons_of(const World *world, uint32_t hand)
{
    const uint32_t tick = (uint32_t)world->stage.host->tick(world->stage.host);
    Pack_MoaButtons out = {.is_bot = world->bots, .is_barred = draw(hand, tick >> 4, 3) % 6 == 0};
    if (out.is_barred) return out;
    out.primary = (draw(hand, tick >> (1 + hand % 3), 1) & 1U) != world->memory.wrong;
    if (world->bots) return out;
    out.second = second_at(hand, tick);
    out.second_pressed = out.second && (tick == 0 || !second_at(hand, tick - 1));
    return out;
}

/* ---- play::arms ---- */

static bool alive(void *self, MoaEntity entity)
{
    (void)self;
    return entity > 0 && entity <= BROKEN;
}

static Hand *hand_of(void *self, MoaEntity weapon)
{
    return &((World *)self)->memory.hands[weapon - 1];
}

static const Pack_WeaponSpec *arms_spec(void *self, MoaEntity weapon)
{
    return weapon <= HANDS ? &((const World *)self)->specs[weapon - 1] : nullptr;
}

static Pack_MoaButtons arms_buttons(void *self, MoaEntity weapon)
{
    return buttons_of(self, (uint32_t)weapon - 1);
}

static int32_t arms_rounds(void *self, MoaEntity weapon, uint32_t mode)
{
    return hand_of(self, weapon)->rounds[mode];
}

static void arms_spend(void *self, MoaEntity weapon, uint32_t mode, int32_t rounds)
{
    hand_of(self, weapon)->rounds[mode] -= rounds;
}

static void arms_fire(void *self, MoaEntity weapon, const Pack_MoaShot *shot)
{
    Hand *hand = hand_of(self, weapon);
    CHECK(shot->mode == hand->mode);
    hand->shots++;
    hand->damage = shot->damage;
    hand->speed = shot->speed_share;
}

static void arms_use_mode(void *self, MoaEntity weapon, uint32_t mode)
{
    hand_of(self, weapon)->mode = mode;
}

static void arms_show(void *self, MoaEntity weapon, Pack_ViewClipId clip)
{
    hand_of(self, weapon)->clips |= UINT32_C(1) << clip;
}

static const Pack_MoaArms ARMS = {.spec = arms_spec, .buttons = arms_buttons, .rounds = arms_rounds, .spend = arms_spend,
                                  .fire = arms_fire, .use_mode = arms_use_mode, .show = arms_show};

static bool find_cue(void *self, uint32_t kind, const char *cue, uint32_t *value)
{
    (void)self;
    *value = 0;
    while (*value < CUES && strcmp(CUE_NAMES[*value], cue) != 0) ++*value;
    return kind == MF_SOUND && *value < CUES;
}

/* ---- the C hands ---- */

/** Counts a cue and its clip. */
static void twin_cue(Twin *twin, int cue, int clip)
{
    twin->cues[cue]++;
    if (clip != PACK_VIEW_EMPTY) twin->did.clips |= UINT32_C(1) << clip; /* a click has a sound alone */
}

/** Steps the C hands as PackArms_Tick of the game does. */
static void twin_step(const World *world, uint32_t i, Twin *twin)
{
    const Pack_WeaponSpec *spec = &world->specs[i];
    const Pack_MoaButtons b = buttons_of(world, i);
    const ArmsButtons buttons = {.primary = b.primary, .second = b.second, .pressed = b.second_pressed, .bot = b.is_bot};
    const bool armed[PACK_WEAPON_MODES] = {Arms_Armed(&spec->ammo, &spec->modes[0], twin->did.rounds[0]),
                                           spec->mode_count == 2 && Arms_Armed(&spec->ammo, &spec->modes[1], twin->did.rounds[1])};
    const ArmsUse use = Arms_Use(&twin->hands, spec->second_button, twin->did.mode, armed, &buttons);
    const Pack_WeaponMode *mode = &spec->modes[use.mode];
    ArmsInput input = {.seconds = STEP, .held = use.held, .barred = b.is_barred, .repeat = b.is_bot,
                       .rounds = twin->did.rounds[use.mode], .loaded = twin->loaded};
    const bool builds = mode->trigger == PACK_TRIGGER_CHARGE || mode->trigger == PACK_TRIGGER_DRAW;
    if (b.is_bot && builds && twin->hands.wound >= mode->windup) input.held = false;
    const ArmsAnswer answer = Arms_Step(&twin->hands, &spec->ammo, mode, &input);
    twin->did.mode = use.mode;
    twin->did.rounds[use.mode] = answer.rounds;
    twin->did.clips = 0;
    twin->loaded = answer.loaded;
    if (use.refused) twin_cue(twin, CUE_EMPTY, PACK_VIEW_EMPTY);
    if (answer.cues & ARMS_CUE_RELOAD) twin_cue(twin, CUE_RELOAD, PACK_VIEW_RELOAD);
    if (answer.cues & ARMS_CUE_EMPTY) twin_cue(twin, CUE_EMPTY, PACK_VIEW_EMPTY);
    if (answer.cues & ARMS_CUE_SPIN) twin_cue(twin, CUE_SPIN, PACK_VIEW_SPIN_UP);
    if (answer.cues & ARMS_CUE_CHARGE) twin_cue(twin, CUE_CHARGE, PACK_VIEW_CHARGE);
    if (!answer.fired) return;
    twin_cue(twin, use.mode == 1 ? CUE_ALT_FIRE : CUE_FIRE, use.mode == 1 ? PACK_VIEW_ALT_FIRE : PACK_VIEW_FIRE);
    twin->did.shots++;
    twin->did.damage = mode->damage * answer.power;
    twin->did.speed = Arms_LaunchShare(mode, answer.power);
}

static MoaValue field(const World *world, uint32_t i, const char *name)
{
    MoaValue out = {};
    const MoTechMoaField place = {i + 1, "Weapon", name};
    CHECK(motech_moa_field(Pack_MoaPlugin(world->stage.moa), &place, &out) == MOTECH_OK);
    return out;
}

/** Holds what the script did in this tick to what the C hands did. */
static void compare(const World *world, uint32_t i)
{
    const Hand *script = &world->memory.hands[i];
    const Twin *twin = &world->memory.twins[i];
    const bool same = memcmp(script, &twin->did, sizeof *script) == 0;
    const bool phase = field(world, i, "phase").as.integer == (int64_t)twin->hands.phase;
    const bool times = field(world, i, "wait_s").as.f32 == twin->hands.wait && field(world, i, "wound_s").as.f32 == twin->hands.wound;
    const bool loaded = field(world, i, "loaded").as.integer == twin->loaded;
    if (same && phase && times && loaded) return;
    failures++;
    (void)fprintf(stderr, "tick %" PRIu64 ", weapon %u%s: script mode %u shots %u damage %g rounds %d %d clips %x wait %g, C mode %u "
                          "shots %u damage %g rounds %d %d clips %x wait %g\n",
                  world->stage.host->tick(world->stage.host), i, world->bots ? " of a bot" : "", script->mode, script->shots,
                  (double)script->damage, script->rounds[0], script->rounds[1], script->clips, (double)field(world, i, "wait_s").as.f32,
                  twin->did.mode, twin->did.shots, (double)twin->did.damage, twin->did.rounds[0], twin->did.rounds[1], twin->did.clips,
                  (double)twin->hands.wait);
}

/* ---- the world ---- */

static World *make_world(bool bots)
{
    World *world = calloc(1, sizeof *world);
    if (!world) exit(2);
    world->bots = bots;
    world->stage.vfs = fx_mount(g_root, nullptr);
    world->stage.memory = &world->memory;
    world->stage.memory_bytes = sizeof world->memory;
    world->stage.hashed_bytes = offsetof(Memory, twins);
    world->stage.wrong = &world->memory.wrong;
    for (int i = 0; i < HANDS; i++) {
        world->specs[i] = spec_of(i);
        const bool fed = world->specs[i].ammo.store != PACK_AMMO_NONE;
        world->memory.hands[i].rounds[0] = world->memory.hands[i].rounds[1] = fed ? 5 : -1;
        world->memory.twins[i].did = world->memory.hands[i];
    }
    return world;
}

static void *make_people(void)
{
    return make_world(false);
}

static void *make_bots(void)
{
    return make_world(true);
}

static Pack_MoaConfig config_of(World *world, Pack_MoaArms *arms)
{
    *arms = ARMS;
    arms->self = world;
    Pack_MoaConfig config = {.kind = PACK_MOA_WEAPON, .host = world->stage.host, .most = BROKEN + 1, .scene = mf_scene(&world->stage),
                             .cues = {.self = world, .find = find_cue, .sound_kind = MF_SOUND, .light_kind = MF_FLASH}, .arms = arms};
    config.scene.alive = alive;
    return config;
}

/** The refusals: what a weapon script may not use, what no pack has and a config with a gap. */
static void check_refusals(World *world)
{
    Pack_Moa *moa = world->stage.moa, *other = nullptr;
    const MoTechVfs *vfs = world->stage.vfs;
    CHECK(Pack_MoaLoad(moa, vfs, "turok1", "siren") == MOTECH_ERR_FORMAT); /* it asks for modules of a level */
    CHECK(Pack_MoaLoad(moa, vfs, "turok1", "none") == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_MoaLoad(moa, vfs, "turok1", "a-name-that-is-too-long-for-a-script") == MOTECH_ERR_INVALID);
    const Pack_MoaPlace unknown = {"turok3", "weapon", "Weapon", 1}, wrong = {"turok1", "weapon", "Lift", 1};
    CHECK(Pack_MoaAttach(moa, &unknown) == MOTECH_ERR_NOT_FOUND && Pack_MoaAttach(moa, &wrong) == MOTECH_ERR_NOT_FOUND);
    Pack_MoaArms arms;
    Pack_MoaConfig config = config_of(world, &arms);
    arms.fire = nullptr;
    CHECK(Pack_MoaCreate(&config, &other) == MOTECH_ERR_CONTRACT);
    config.kind = PACK_MOA_LEVEL;
    CHECK(Pack_MoaCreate(&config, &other) == MOTECH_ERR_CONTRACT && !other);
}

static int load(void *self)
{
    World *world = self;
    Pack_MoaArms arms;
    const Pack_MoaConfig config = config_of(world, &arms);
    int status = Pack_MoaCreate(&config, &world->stage.moa);
    if (status != MOTECH_OK) return status;
    /* two packs carry the same script, and each weapon finds it by its own pack */
    static const char *const packs[] = {"turok1", "turok2"};
    for (size_t i = 0; status == MOTECH_OK && i < 2; i++) status = Pack_MoaLoad(world->stage.moa, world->stage.vfs, packs[i], "weapon");
    CHECK(Pack_MoaLoad(world->stage.moa, world->stage.vfs, "turok1", "weapon") == MOTECH_OK);
    for (MoaEntity weapon = 1; status == MOTECH_OK && weapon <= BROKEN; weapon++) {
        const Pack_MoaPlace place = {packs[weapon % 2], "weapon", "Weapon", weapon};
        status = Pack_MoaAttach(world->stage.moa, &place);
    }
    const uint32_t lines = world->stage.lines;
    check_refusals(world);
    CHECK(world->stage.lines > lines);
    world->stage.lines = 0;
    return status;
}

static void tick(void *self)
{
    World *world = self;
    Memory *memory = &world->memory;
    const bool supplied = world->stage.host->tick(world->stage.host) % SUPPLY_EVERY == SUPPLY_EVERY - 1;
    for (uint32_t i = 0; i < HANDS; i++) {
        for (int m = 0; supplied && m < PACK_WEAPON_MODES && memory->hands[i].rounds[m] >= 0; m++) {
            memory->hands[i].rounds[m] += SUPPLY;
            memory->twins[i].did.rounds[m] += SUPPLY;
        }
        memory->hands[i].clips = 0;
        twin_step(world, i, &memory->twins[i]);
    }
    CHECK(motech_moa_tick(Pack_MoaPlugin(world->stage.moa)) == MOTECH_OK);
    for (uint32_t i = 0; i < HANDS; i++) compare(world, i);
}

static void heard(void *self, const MoTechTickEvent *event)
{
    World *world = self;
    CHECK(event->entity >= 1 && event->entity <= HANDS && event->value < CUES);
    world->heard[event->entity - 1][event->value]++;
}

/** Every trigger fired and every cue was heard as often as the C hands started it. */
static void judge(const void *self, bool straight)
{
    const World *world = self;
    uint32_t total[CUES] = {};
    for (int i = 0; i < HANDS; i++) {
        const Twin *twin = &world->memory.twins[i];
        if (world->memory.hands[i].shots == 0) (void)fprintf(stderr, "weapon %d never fired\n", i);
        CHECK(world->memory.hands[i].shots > 0);
        CHECK(!straight || memcmp(world->heard[i], twin->cues, sizeof twin->cues) == 0);
        for (int c = 0; c < CUES; c++) total[c] += twin->cues[c];
    }
    for (int c = 0; c < CUES; c++) {
        if (total[c] == 0) (void)fprintf(stderr, "no weapon played %s\n", CUE_NAMES[c]);
        CHECK(total[c] > 0);
    }
    /* the weapon without a document faults once and the others go on */
    CHECK(!straight || (world->stage.faults == 1 && world->stage.lines == 1));
}

int main(void)
{
    static const Show people = {make_people, load, tick, heard, judge, RATE, 0x7c18830d7a389a6a};
    static const Show bots = {make_bots, load, tick, heard, judge, RATE, 0x905b8dd11965122a};
    fx_tree(g_root, sizeof g_root);
    mf_script(g_root, "turok1", "weapons", "weapon");
    mf_script(g_root, "turok2", "weapons", "weapon");
    /* a level script where a weapon script belongs */
    char from[256], to[256];
    mf_script(g_root, "turok1", "levels", "siren");
    if (snprintf(from, sizeof from, "%s/base/data/turok1/scripts/levels/siren.bin", g_root) < 0) exit(2);
    if (snprintf(to, sizeof to, "%s/base/data/turok1/scripts/weapons/siren.bin", g_root) < 0) exit(2);
    CHECK(rename(from, to) == 0);
    mf_play(&people, "weapons of people");
    mf_play(&bots, "weapons of bots");
    fx_drop(g_root);
    return failures != 0;
}

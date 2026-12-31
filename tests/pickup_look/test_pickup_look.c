/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How the pickups of a match look, move and sound: a match of its own against a Trial, the theme of a Trials floor against the
 * pack of the arena, and the pickups of the game with no pack at all. The real game library runs. The arena, the sounds, the
 * models and the lights are recorded. */
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/PICKUP_LOOK.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "assets/pack_model.h"
#include "audio/s_events.h"
#include "level/level_build.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "test_check.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void Simpinst_BuildObjectTransform(void *object);

enum { VERSUS = 0, TRIAL = 1, TWO_PLAYER_TRIAL = 2, TRIALS_ROOM = 5 };
enum { HEALTH = 1722, ULTRA = 1704, FLAG = 3031, PRIZE = 5001 };
enum { PACK_SOUND = 70000, LEVEL_SOUND = 80000 };

static s32 item;
static const Pack_Arena *arena;
static bool level_cue;
static uint32_t placed, flat;
static int placed_count, flat_count;
static char asked[256];
static uint32_t held, drawn;
static char loaded[PACK_PICKUP_PATH_BYTES];
static bool broken;
static int lights;
static float light_radius, light_intensity;
static const char *themed = "";

const char *TrialsFlow_Theme(void) { return themed; }

int InstHdr_GetActorType(void *prop) {
    (void)prop;
    return item;
}
const Level *Level_InPlay(void) { return (const Level *)arena; }
const Pack_Arena *Level_ArenaOf(const Level *level) { return (const Pack_Arena *)level; }
bool G_PackLevelCue(const char *cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    Test_Check(strcmp(cue, "pickup") == 0, "an arena is asked for its pickup cue");
    placed = level_cue ? LEVEL_SOUND : placed;
    return level_cue;
}
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    Test_Check(kind == S_OWNER_PICKUP, "a pickup asks for cues of its own");
    Com_Text(asked, sizeof asked, "%s/%s/%s", pack, owner, cue);
    return strcmp(cue, "announce") == 0 ? 0 : PACK_SOUND; /* the pack leaves the announcement silent */
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    placed = cue;
    ++placed_count;
    return 1;
}
uint32_t G_SoundFlat(uint32_t cue) {
    flat = cue;
    ++flat_count;
    return 1;
}
MoTechVfs *Geometry_ModelsVfs(void) { return nullptr; }
bool Geometry_ModelHeld(uint32_t key) { return key == held; }
int Pack_ModelLoadPath(const MoTechVfs *vfs, const char *path, Pack_Model *out) {
    (void)vfs;
    *out = (Pack_Model){0};
    Com_Text(loaded, sizeof loaded, "%s", path);
    return broken ? MOTECH_ERR_FORMAT : MOTECH_OK;
}
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    (void)model;
    return (R_ModelHandle){1};
}
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, Pack_Model *model) {
    (void)handle;
    (void)model;
    held = key;
}
void Geometry_DrawPickupModel(void **resource, void *matrix, void *light, s32 variation) {
    (void)matrix;
    (void)light;
    (void)variation;
    drawn = Geometry_ModelBlockKey(*resource);
}
/* The parameters are those of the renderer. */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters) */
void R_LightsAddWorld(uintptr_t source, float x, float y, float z, float radius, float r, float g, float b, float intensity,
                      float falloff, float wrap, float spec, unsigned flags) {
    (void)source; (void)x; (void)y; (void)z; (void)r; (void)g; (void)b; (void)falloff; (void)wrap; (void)spec; (void)flags;
    ++lights;
    light_radius = radius;
    light_intensity = intensity;
}

/** Gives a pickup one look, whose model tells which one it is. */
static void dress(Pack_PickupLook *look, const char *pack, const char *id, const char *mode) {
    *look = (Pack_PickupLook){.there = true, .motion = {.spin = 150, .bob_height = 1, .bob_seconds = 2, .scale = 2},
                              .light = {.color = {1, 1, 1}, .radius = 4, .intensity = 1}};
    Test_Check(snprintf(look->model, sizeof look->model, "models/%s/%s.glb", pack, mode) > 0 &&
                   snprintf(look->voice, sizeof look->voice, "%s.%s", id, mode) > 0,
               "a look is named");
}

/** Registers a pack that dresses the 25 health with all three looks and the ultra health with the base one. */
static void add_pack(const char *pack) {
    char why[256] = "";
    Pack_PickupDef *const defs = calloc(2, sizeof(Pack_PickupDef));
    Test_Check(defs != nullptr, "a pack is made");
    Pack_PickupSet set = {.defs = defs, .count = 2};
    Test_Check(snprintf(set.pack, sizeof set.pack, "%s", pack) > 0, "a pack is made");
    set.defs[0] = (Pack_PickupDef){.id = "health_25", .role = PACK_ROLE_HEALTH};
    set.defs[1] = (Pack_PickupDef){.id = "health_ultra", .role = PACK_ROLE_HEALTH};
    dress(&set.defs[0].looks[PACK_PICKUP_BASE], pack, "health_25", "base");
    dress(&set.defs[0].looks[PACK_PICKUP_SINGLEPLAYER], pack, "health_25", "solo");
    dress(&set.defs[0].looks[PACK_PICKUP_MULTIPLAYER], pack, "health_25", "arena");
    dress(&set.defs[1].looks[PACK_PICKUP_BASE], pack, "health_ultra", "base");
    if (Pack_PickupsRegister(&set, why, sizeof why) != MOTECH_OK) (void)fprintf(stderr, "%s\n", why);
    Test_Check(set.defs == nullptr, "the registry takes the pack");
}

static void play(u8 mode, const Pack_Arena *in, const char *floor) {
    g_gameSettings.controllerMode = mode;
    arena = in;
    themed = floor;
    placed = flat = 0;
    placed_count = flat_count = 0;
    asked[0] = '\0';
}

static void expect(s32 id, const char *model) {
    Pack_PickupView view;
    Test_Check(Pickup_ViewOf(id, &view), "the item is a pickup");
    if (strcmp(view.look->model, model) != 0) (void)fprintf(stderr, "%s is not %s\n", view.look->model, model);
    Test_Check(strcmp(view.look->model, model) == 0, "the pickup shows the look of its theme and mode");
}

static const Pack_Arena yard = {.pack = "alpha", .id = "yard"};

static void test_modes_and_themes(void) {
    play(VERSUS, &yard, "");
    expect(HEALTH, "models/alpha/arena.glb");
    expect(ULTRA, "models/alpha/base.glb");
    expect(FLAG, "");
    play(TRIAL, &yard, "");
    expect(HEALTH, "models/alpha/solo.glb");
    expect(ULTRA, "models/alpha/base.glb");
    play(TWO_PLAYER_TRIAL, &yard, "");
    expect(HEALTH, "models/alpha/solo.glb");

    play(TRIALS_ROOM, &yard, "beta");
    expect(HEALTH, "models/beta/solo.glb");
    expect(ULTRA, "models/beta/base.glb");
    play(TRIALS_ROOM, nullptr, "beta");
    expect(HEALTH, "models/beta/solo.glb");
    play(TRIALS_ROOM, &yard, "");
    expect(HEALTH, "models/alpha/solo.glb");
    play(TRIALS_ROOM, nullptr, "");
    expect(HEALTH, "");
    play(VERSUS, &yard, "beta");
    expect(HEALTH, "models/alpha/arena.glb");
    play(VERSUS, nullptr, "beta");
    expect(HEALTH, "");
}

static void test_sounds(void) {
    const CVector3 here = {1, 2, 3};
    play(VERSUS, nullptr, "");
    Pickup_SoundTaken(HEALTH, here);
    Test_Check(placed == 3560 && placed_count == 1 && flat_count == 0, "a pickup of the game keeps its sound");
    Pickup_SoundTaken(ULTRA, here);
    Test_Check(placed == 1 && flat == 299 && flat_count == 1, "and its announcement");
    Test_Check(Pickup_Return(HEALTH, here) == 285 && Pickup_Return(PRIZE, here) == 285 && placed_count == 2,
               "and comes back by its effect alone, as an item outside of the registry does");
    play(VERSUS, nullptr, "");
    Pickup_SoundTaken(PRIZE, here);
    Test_Check(placed_count == 0 && flat_count == 0, "which is silent as it is taken");

    play(VERSUS, &yard, "");
    level_cue = true;
    Pickup_SoundTaken(FLAG, here);
    Test_Check(placed == LEVEL_SOUND && placed_count == 0, "an arena sounds for a pickup that its pack leaves alone");
    Pickup_SoundTaken(HEALTH, here);
    Test_Check(placed == PACK_SOUND && placed_count == 1 && flat_count == 0, "a pickup of the pack has a sound of its own");
    level_cue = false;
    play(TRIAL, &yard, "");
    Test_Check(Pickup_Return(HEALTH, here) == 0 && placed == PACK_SOUND &&
                   strcmp(asked, "alpha/health_25.solo/respawn") == 0,
               "and comes back with the cue of the look of its mode");
}

static void test_motion(void) {
    play(VERSUS, nullptr, "");
    for (int i = 0; i < 200; ++i) {
        const f32 clock = 0.37f * (f32)i;
        const PickupPose pose = Pickup_PoseOf(HEALTH, clock), prize = Pickup_PoseOf(PRIZE, clock);
        Test_Check(pose.yaw == clock && pose.lift == 0 && pose.scale == 1 && prize.yaw == clock && prize.lift == 0 &&
                       prize.scale == 1,
                   "a pickup of the game turns by the clock to the last bit and does nothing else");
    }
    play(VERSUS, &yard, "");
    const f32 second = 75.0f * 3.14159265f / 180.0f; /* what the clock counts in one */
    const PickupPose rest = Pickup_PoseOf(HEALTH, 0), top = Pickup_PoseOf(HEALTH, second);
    Test_Check(rest.lift == 0 && fabsf(top.lift - 50.0f) < 0.01f && fabsf(top.yaw - 2 * second) < 0.001f && top.scale == 2,
               "a pickup of a pack rises a metre in half a bob and turns at its own speed");
}

static void test_draw(void) {
    static PropGeometry definition;
    static StaticObject object;
    memset(&object, 0, sizeof object);
    definition.kind = 8;
    object.type = &definition;
    object.scale = 0.35f;
    g_world.elapsed = 0;
    item = HEALTH;
    play(VERSUS, nullptr, "");
    Simpinst_BuildObjectTransform(&object);
    Test_Check(!Pickup_DrawDressed(&object) && drawn == 0 && lights == 0 && !loaded[0], "the caller draws the model of the game");

    play(TRIAL, &yard, "");
    Pickup_LoadTheme();
    Test_Check(loaded[0], "a theme loads its models ahead");
    held = 0;
    Test_Check(Pickup_DrawDressed(&object) && strcmp(loaded, "models/alpha/solo.glb") == 0 && drawn == held && held != 0,
               "the model of the mode is drawn");
    Test_Check(lights == 1 && light_radius == 200 && fabsf(light_intensity - 2) < 0.001f, "and shines");

    held = 0;
    broken = true;
    drawn = 0;
    Test_Check(!Pickup_DrawDressed(&object) && drawn == 0, "a model that does not load leaves the one of the game");
    expect(HEALTH, "");
    broken = false;
    item = PRIZE;
    Test_Check(!Pickup_DrawDressed(&object), "an item outside of the registry keeps its model");
}

/** Every row that gives a fighter something has a look, and every look of the game has a row. */
static void test_rows(void) {
    const Pack_PickupSet *game = Pack_PickupsOf("");
    for (size_t i = 0; i < game->count; ++i) {
        const s32 id = (s32)game->defs[i].item;
        const Pack_PickupRole role = game->defs[i].role;
        const bool weapon = Pickup_FindPowerup(id) != nullptr;
        const bool ammo = Pickup_FindWeapon(id) != nullptr || Pickup_FindBundle(id) != nullptr;
        const bool health = Pickup_FindHealth(id) != nullptr;
        Test_Check(weapon == (role == PACK_ROLE_WEAPON) && ammo == (role == PACK_ROLE_AMMO) &&
                       health == (role == PACK_ROLE_HEALTH),
                   "the role of a pickup is what it does");
        Test_Check(weapon || ammo || health || Pickup_FindLife(id) || Pickup_FindTimed(id) || Pickup_FindSpecial(id),
                   "a look belongs to a pickup that does something");
    }
    constexpr size_t rows = PICKUP_POWERUP_COUNT + PICKUP_WEAPON_COUNT + PICKUP_HEALTH_COUNT + PICKUP_LIFE_COUNT +
                            PICKUP_BUNDLE_COUNT + PICKUP_TIMED_COUNT + PICKUP_SPECIAL_COUNT;
    Test_Check(game->count == rows,
               "and none is left out");
}

int main(void) {
    add_pack("alpha");
    add_pack("beta");
    test_rows();
    test_modes_and_themes();
    test_sounds();
    test_motion();
    test_draw();
    Pack_PickupsClose();
    puts("pickup_look: ok");
    return 0;
}

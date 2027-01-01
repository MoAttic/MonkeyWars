/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A PFM Mine on the ground shows a green lamp to the player who placed it and a red lamp to every other view. The real
 * draw of a model particle runs over a faked resource cache, and the model it queues is recorded here. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "ENGINE/PARTICLE.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "particle/MINE_LAMP.H"
#include "test_check.h"

#include <string.h>

/* The faked directory gives the model at a place the address DIRECTORY + place, and its section lies two further. */
enum { DIRECTORY = 1000, SECTION = 2, PLAYER_KIND = 1, PLAYER_ACTOR = 0x300000, EFFECT_MODEL = 5000, IN_FLIGHT = 1034 };
enum { GREEN = DIRECTORY + MINE_LAMP_GREEN + SECTION, RED = DIRECTORY + MINE_LAMP_RED + SECTION, DARK = EFFECT_MODEL + SECTION };

GameSession g_gameSession;
Shared_World g_world;
s32 g_lightingBufferIndex;
char s_particleModelResourceTag[1], g_simpPartModelsIndexText[1];
const char s_simpPartModelText[16] = "";

static u32 requested, queued;
static void *resident = (void *)&resident;
static s32 table = 1;

s32 Scene_GetIndexedModelResource(Shared_World *world, s32 type) {
    Test_Check(world == &g_world, "the directory of the world");
    return DIRECTORY + type;
}
void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag,
                            const char *spare, u32 direct) {
    (void)unused, (void)source, (void)size, (void)mode, (void)owner, (void)tag, (void)spare, (void)direct;
    requested = key;
    return (void *)&resident;
}
s32 GetDirectoryEntry(s32 *directory, s32 bank, s32 level) {
    (void)directory, (void)level;
    return bank + 1;
}
void **Cache_RequestWordCountedResource(s32 unused, void **out, s32 key, const void *tag, s32 direct) {
    (void)unused, (void)key, (void)tag, (void)direct;
    *out = &table;
    return &resident;
}
s32 LocatePackSection(void *directory, s32 bank, s32 index, s32 *size) {
    (void)directory;
    Test_Check(index == 0, "the first variant of a model");
    *size = 4;
    return bank + 1;
}
void Cache_ReleaseResource(void *cache, void *resource) { (void)cache, (void)resource; }
void Cache_UnlockResource(void *cache, void *resource) { (void)cache, (void)resource; }
void Geometry_ModelKeyRegisterIndexedVariant(uint32_t key, int32_t resource, uint32_t variant) {
    Test_Check(key == (uint32_t)resource + SECTION && variant == 0, "a section is registered under its model");
}
void Geometry_ExpandModelWithSentinel(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    (void)argument, (void)loadRequest;
}
void Geometry_QueueModelInstance(void **resource, void *matrix, s32 textures, void *lights, void *lit, s32 variation,
                                 uint64_t caster) {
    (void)resource, (void)matrix, (void)textures, (void)lights, (void)lit, (void)variation, (void)caster;
    queued = requested;
}
/* What a split screen needs for a matrix of its own, which one view never asks for. */
void Particle_BuildMatrix(void) {}
void Graphu64_TransformPoint(void) {}
void *Map_ReserveEntries(s32 count) {
    (void)count;
    return NULL;
}

static SharedPlayer placer, other;
static GameplayCamera placer_view, other_view;
static LevelActor body;
static EffectEntry effect;
static Shared_Particle particle;

static u32 draw(GameplayCamera *view) {
    queued = 0;
    Particle_DrawModel(&particle, view);
    return queued;
}

static void place(u16 type, void *owner) {
    memset(&particle, 0, sizeof particle);
    particle.inst.type = type;
    particle.desc = &effect;
    particle.owner = owner;
}

int main(void) {
    static const u16 placed[] = {1035, 1078};

    /* One view keeps the matrix of the particle: the matrix pool of a split screen plays no part in the lamp. */
    g_gameSession.players->active.count = 1;
    effect.rangeModeFlag = EFFECT_MODEL;
    body.kind = PLAYER_KIND;
    body.flags = PLAYER_ACTOR;
    body.behavior.animation = (void *)&placer;
    placer.view = (void *)&placer_view;
    other.view = (void *)&other_view;

    for (size_t i = 0; i < sizeof placed / sizeof placed[0]; ++i) {
        place(placed[i], &body);
        Test_Check(draw(&placer_view) == GREEN, "the placer sees green");
        Test_Check(draw(&other_view) == RED, "another view sees red in the same frame");
        Test_Check(draw(&placer_view) == GREEN, "no view leaves its lamp on the particle");
        Test_Check(particle.resource == 0, "a mine keeps no section");

        place(placed[i], NULL);
        Test_Check(draw(&placer_view) == RED, "a mine of nobody is red");
    }

    placer.view = NULL;
    place(1035, &body);
    Test_Check(draw(&other_view) == RED, "the mine of a bot, which has no view, is red");
    placer.view = (void *)&placer_view;

    place(IN_FLIGHT, &body);
    Test_Check(draw(&placer_view) == DARK && draw(&other_view) == DARK, "a mine in flight keeps the dark model");
    Test_Check(particle.resource == DARK, "another model particle keeps its section");
    return 0;
}

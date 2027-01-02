/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Light volume decoding, evaluation and queries, the light of a place in the world and the cached light of a placed
 * model.
 */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>

#include "LIGHTING/LIGHTING.H"
#include "LIGHTING/LIT_MODEL.H"

#include "COMMON/MANAGER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_SAMPLEWORLDLIGHTING.H"
#include "assets/pack_model.h"
#include "deep_check.h"

extern void Lighting_DecodeBoxTransform(u8 *self, u8 *src);
extern s32 Lighting_EvaluateLocalVolume(SceneLightVolume *volume, CVector3 position,
                                        CVector3 *direction, f32 *intensity);
extern s32 Lighting_QueryWorldLightVolumes(void *box, void **out, s32 *count);
extern s32 Lighting_QueryLightVolumes(void *bounds, void *table, void **out, s32 *count,
                                      u8 *wanted);
extern s8 g_lightAnimationOffsetTable[];
extern int g_vertexLightingMode;

enum { CELLS = 2000 };
static WorldSector s_cells[CELLS];
Shared_World g_world = {.sectors = s_cells};
f32 Link_GetLightAnimationOffset(void *volume) {
    (void)volume;
    return 0.0f;
}
struct Shared_Game g_gameSettings;
char s_litVerticesAllocationTag[] = "Lit Vertices";

static s32 g_placedKey;
s32 Statinst_FindPlacedPropIndex(void *wanted, void *table) {
    (void)wanted;
    (void)table;
    return g_placedKey;
}

static int g_serial;
int Statinst_AdvanceResourceKey(void) {
    return ++g_serial;
}

static Pack_Model g_model;
static uint32_t g_modelKey = 5;
uint32_t Geometry_ModelBlockKey(const void *pack) {
    (void)pack;
    return g_modelKey;
}
const struct Pack_Model *Geometry_ModelPack(uint32_t key) {
    (void)key;
    return &g_model;
}

static void *g_block;
static void *g_handle;
static int g_allocationFails;
void *Cache_AllocateResource(s32 unused, s32 size, u32 flags, const void *tag) {
    (void)unused;
    (void)flags;
    (void)tag;
    if (g_allocationFails) {
        return NULL;
    }
    free(g_block);
    g_block = malloc((size_t)size);
    if (!g_block)
        abort();
    g_handle = g_block;
    return (void *)&g_handle;
}

static CachedResource g_cached;
static int g_pairedFails;
static s32 g_pairedKey;
CachedResource *Cache_RequestPairedResource(s32 unused, s32 key, CachedResource *first,
                                            CachedResource *second, s32 mode, void *owner,
                                            void *tag, void *spare, s32 async) {
    (void)unused;
    (void)first;
    (void)second;
    (void)mode;
    (void)owner;
    (void)tag;
    (void)spare;
    (void)async;
    g_pairedKey = key;
    return g_pairedFails ? NULL : &g_cached;
}

static int g_used;
static int g_unlocked;
void Cache_MarkResourceInUse(s32 unused, struct CacheResourceNode *node) {
    (void)unused;
    (void)node;
    g_used++;
}
void Cache_UnlockResource(void *unused, struct CacheResourceNode *node) {
    (void)unused;
    (void)node;
    g_unlocked++;
}

static int near(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

/* A volume that lies on the unit box around the origin and lights everything in it with one colour.
 */
static SceneLightVolume volume_make(u8 shape) {
    SceneLightVolume v;
    (void)memset(&v, 0, sizeof v);
    v.falloff = 0.5f;
    v.value = 1.0f;
    v.direction = (CVector3){10.0f, 20.0f, 30.0f};
    v.axis = (CVector3){0.0f, -2.0f, 0.0f};
    for (int i = 0; i < 16; i += 5) {
        v.inverse[i] = 1.0f;
        v.transform[i] = 1.0f;
    }
    v.bounds.min = (CVector3){-1.0f, -1.0f, -1.0f};
    v.bounds.max = (CVector3){1.0f, 1.0f, 1.0f};
    v.shape = shape;
    return v;
}

static void local_volumes(void) {
    CVector3 dir;
    f32 amount;
    for (int shape = 0; shape < 4; shape++) {
        SceneLightVolume v = volume_make((u8)shape);
        const float outside[] = {1.0f, -1.0f, 2.0f, -FLT_MAX, FLT_MAX, INFINITY, -INFINITY};
        for (size_t i = 0; i < sizeof outside / sizeof *outside; i++) {
            for (int axis = 0; axis < 3; axis++) {
                float at[3] = {0.5f, 0.0f, 0.0f};
                at[axis] = outside[i];
                const CVector3 p = {at[0], at[1], at[2]};
                amount = 7.0f;
                CHECK(Lighting_EvaluateLocalVolume(&v, p, &dir, &amount) == 0);
                CHECK(amount == 0.0f && dir.x == 1.0f && dir.y == 0.0f && dir.z == 0.0f);
            }
        }
    }
    SceneLightVolume sphere = volume_make(0);
    CHECK(Lighting_EvaluateLocalVolume(&sphere, (CVector3){0.0f, 0.0f, 0.0f}, &dir, &amount) == 1 &&
          amount == 1.0f);
    CHECK(Lighting_EvaluateLocalVolume(&sphere, (CVector3){1e-45f, -0.0f, 0.0f}, &dir, &amount) ==
              1 &&
          amount == 1.0f);
    CHECK(Lighting_EvaluateLocalVolume(&sphere, (CVector3){0.9f, 0.9f, 0.0f}, &dir, &amount) == 0);
    CHECK(Lighting_EvaluateLocalVolume(&sphere, (CVector3){0.75f, 0.0f, 0.0f}, &dir, &amount) == 1);
    CHECK(near(amount, 0.267949f) && near(dir.x, 1.0f));

    SceneLightVolume box = volume_make(1);
    CHECK(Lighting_EvaluateLocalVolume(&box, (CVector3){-0.75f, 0.25f, -0.5f}, &dir, &amount) == 1);
    CHECK(near(amount, 0.5f) && near(dir.y, -1.0f) && dir.x == 0.0f);
    box.falloff = 0.0f;
    CHECK(Lighting_EvaluateLocalVolume(&box, (CVector3){0.0f, 0.0f, 0.0f}, &dir, &amount) == 1 &&
          amount == 1.0f);

    SceneLightVolume cone = volume_make(2);
    CHECK(Lighting_EvaluateLocalVolume(&cone, (CVector3){0.0f, 0.0f, 0.0f}, &dir, &amount) == 0);
    CHECK(Lighting_EvaluateLocalVolume(&cone, (CVector3){-0.5f, 0.0f, 0.0f}, &dir, &amount) == 0);
    CHECK(Lighting_EvaluateLocalVolume(&cone, (CVector3){0.25f, 0.5f, 0.0f}, &dir, &amount) == 0);
    CHECK(Lighting_EvaluateLocalVolume(&cone, (CVector3){0.5f, 0.0f, 0.0f}, &dir, &amount) == 1 &&
          amount == 1.0f);
}

static void volume_evaluation(void) {
    SceneLightVolume v = volume_make(3);
    CVector3 light;
    f32 weight;
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    for (int aligned = 0; aligned < 2; aligned++) {
        v.flagB9 = (u8)aligned;
        v.flagB8 = 0;
        v.value = 0.25f;
        /* Shape 3 takes the local position as its direction, so a point off centre faces the light.
         */
        const CVector3 point = {0.5f, 0.0f, 0.0f};
        CHECK(Lighting_EvaluateLightVolume(&v, point, (CVector3){-3.0f, 0.0f, 0.0f}, v.inverse,
                                           &light, &weight) == 1);
        CHECK(near(weight, 1.0f) && near(light.x, 10.0f) && near(light.z, 30.0f));
        CHECK(Lighting_EvaluateLightVolume(&v, point, (CVector3){3.0f, 0.0f, 0.0f}, v.inverse,
                                           &light, &weight) == 1);
        CHECK(near(weight, 0.25f) && near(light.y, 5.0f));
        v.flagB8 = 1;
        CHECK(Lighting_EvaluateLightVolume(&v, origin, origin, v.inverse, &light, NULL) == 1);
        CHECK(near(light.x, -2.5f));
        v.value = -4.0f;
        CHECK(Lighting_EvaluateLightVolume(&v, origin, origin, v.inverse, &light, &weight) == 1 &&
              weight == 0.0f);
        CHECK(Lighting_EvaluateLightVolume(&v, (CVector3){5.0f, 0.0f, 0.0f}, origin, v.inverse,
                                           &light, &weight) == 0);
    }
}

/* The stored form of a volume, as the level holds it. */
static void box_record(u8 *src, s32 x, s32 scale, u8 shape) {
    (void)memset(src, 0, 80);
    const s32 translation = x;
    (void)memcpy(src, &translation, 4);
    for (size_t i = 0; i < 3; i++) {
        (void)memcpy(src + 24 + i * 4, &scale, 4);
    }
    const s32 half = 0x20000000;
    (void)memcpy(src + 36, &half, 4);
    (void)memcpy(src + 40, &half, 4);
    const u32 colour = 1000000u;
    for (size_t i = 0; i < 3; i++) {
        (void)memcpy(src + 60 + i * 4, &colour, 4);
    }
    src[47] = shape;
    src[55] = 1;
    src[59] = 2;
    src[75] = 1;
}

static void box_decoding(void) {
    u8 src[80];
    SceneLightVolume v;
    const s32 unit = 41943;
    box_record(src, unit * 2, unit, 0);
    (void)memset(&v, 0, sizeof v);
    g_gameSettings.flags = 0;
    Lighting_DecodeBoxTransform((u8 *)&v, src);
    CHECK(v.shape == 0 && v.flagB8 == 1 && v.flagB9 == 1 && v.animatedLight == 2 &&
          v.reservedWord == 1);
    CHECK(near(v.falloff, 0.5f) && near(v.value, 0.5f) && near(v.direction.x, 2.37487257f));
    CHECK(near(v.bounds.min.x, 1.0f) && near(v.bounds.max.x, 3.0f) && near(v.bounds.min.y, -1.0f) &&
          near(v.bounds.max.z, 1.0f));
    CHECK(near(v.inverse[0], 1.0f) && near(v.inverse[12], -2.0f));

    g_gameSettings.flags = 0x4000;
    Lighting_DecodeBoxTransform((u8 *)&v, src);
    CHECK(v.direction.x == 0.0f && v.direction.y == 0.0f && v.direction.z == 0.0f);
    g_gameSettings.flags = 0;

    box_record(src, 0, unit, 1);
    Lighting_DecodeBoxTransform((u8 *)&v, src);
    CHECK(v.shape == 1 && v.flagB9 == 1 && near(v.axis.y, -1.0f));

    box_record(src, 0, unit, 0);
    const s32 turn = 0x08000000;
    (void)memcpy(src + 16, &turn, 4);
    Lighting_DecodeBoxTransform((u8 *)&v, src);
    CHECK(v.flagB9 == 0 && v.bounds.max.x > 1.2f && near(v.bounds.max.y, 1.0f));

    box_record(src, 0, 0, 0);
    Lighting_DecodeBoxTransform((u8 *)&v, src);
    CHECK(v.bounds.min.x == v.bounds.max.x);
}

enum { SECTOR_VOLUMES = 70 };

/* A sector model pack whose section 2 lists light volumes. */
typedef struct {
    WorldSectorModel model;
    WorldSectorExtent extent;
    uint32_t pack[(SECTOR_VOLUMES * sizeof(SceneLightVolume) + 256) / 4];
    LightVolumeList *list;
} Sector;

static void sector_build(Sector *s, int slot, s32 count, u32 signature) {
    uint8_t *sections[3];
    const uint32_t sizes[3] = {8, 8, 8 + SECTOR_VOLUMES * sizeof(SceneLightVolume)};
    Deep_Pack(s->pack, 3, sizes, sections);
    s->list = (LightVolumeList *)sections[2];
    s->list->stride = sizeof(SceneLightVolume);
    s->list->count = count;
    for (s32 i = 0; i < count; i++) {
        s->list->volumes[i] = volume_make(3);
        s->list->volumes[i].transform[1] = 0.0f;
        const u32 mark = signature + (u32)i;
        (void)memcpy(&s->list->volumes[i].transform[2], &mark, sizeof mark);
    }
    s->model.pack = s->pack;
    s->extent = (WorldSectorExtent){-5.0f, -5.0f, 5.0f, 5.0f};
    g_world.sectors[slot].resource = &s->model;
    g_world.sectors[slot].bounds = &s->extent;
}

static void world_query(void) {
    static Sector a;
    static Sector b;
    Box box = {.min = {-0.5f, -0.5f, -0.5f}, .max = {0.5f, 0.5f, 0.5f}};
    void *out[65];
    s32 count;
    out[64] = &count;

    g_world.sectorEntryCount = 0;
    count = -1;
    CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 0 && count == 0);

    const s32 sizes[] = {0, 1, 63, 64, 65, 70};
    g_world.sectorEntryCount = 1;
    for (int i = 0; i < 6; i++) {
        sector_build(&a, 0, sizes[i], 100);
        CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 0);
        CHECK(count == (sizes[i] < 64 ? sizes[i] : 64));
    }
    CHECK(out[64] == &count);
    a.list->volumes[3].animatedLight = 1;
    CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 1);

    Box nothing = box;
    nothing.max.y = NAN;
    CHECK(Lighting_QueryLightVolumes(&nothing, NULL, out, &count, NULL) == 0 && count == 0);
    Box away = {.min = {100.0f, 0.0f, 100.0f}, .max = {101.0f, 1.0f, 101.0f}};
    CHECK(Lighting_QueryWorldLightVolumes(&away, out, &count) == 0 && count == 0);

    g_world.sectorEntryCount = 2;
    sector_build(&a, 0, 3, 100);
    sector_build(&b, 1, 3, 102);
    CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 0 && count == 5);
    sector_build(&a, 0, 40, 1000);
    sector_build(&b, 1, 40, 5000);
    CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 0 && count == 64);
    CHECK(out[64] == &count);

    g_world.sectorEntryCount = CELLS;
    for (int i = 0; i < CELLS; i++) {
        g_world.sectors[i].resource = &a.model;
        g_world.sectors[i].bounds = &a.extent;
    }
    sector_build(&a, 0, 1, 7);
    CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 0 && count == 1);
    /* Only the last cell holds a light of its own. */
    sector_build(&b, CELLS - 1, 1, 9);
    CHECK(Lighting_QueryWorldLightVolumes(&box, out, &count) == 0 && count == 2);
    CHECK(out[1] == &b.list->volumes[0]);
    g_world.sectorEntryCount = 0;
}

/* Moves one volume of a sector to a place. */
static void volume_move(Sector *s, int at, CVector3 place) {
    SceneLightVolume *v = &s->list->volumes[at];
    const float to[3] = {place.x, place.y, place.z};
    for (int k = 0; k < 3; k++) {
        v->transform[12 + k] = to[k];
        v->inverse[12 + k] = -to[k];
    }
    v->bounds.min = (CVector3){place.x - 1.0f, place.y - 1.0f, place.z - 1.0f};
    v->bounds.max = (CVector3){place.x + 1.0f, place.y + 1.0f, place.z + 1.0f};
}

/* The light a fighter and the weapon in its hand take at a place, with the first cells of the world loaded. */
static Shared_ParticleLighting light_at(CVector3 place, int cells) {
    Shared_ParticleLighting light;
    (void)memset(&light, 0xAA, sizeof light);
    g_world.sectorCount = cells;
    g_world.sectorEntryCount = cells;
    Scene_SampleWorldLighting(&g_world, &place, &light);
    g_world.sectorCount = 0;
    g_world.sectorEntryCount = 0;
    return light;
}

static bool same_light(const Shared_ParticleLighting *a, const Shared_ParticleLighting *b) {
    return memcmp(a->ambient, b->ambient, 3) == 0 && memcmp(a->diffuse, b->diffuse, 3) == 0 &&
           memcmp(a->direction, b->direction, 3) == 0;
}

static bool black(const Shared_ParticleLighting *light) {
    return light->ambient[2] <= 5 && light->diffuse[2] <= 5;
}

/* The light of a place in the world. Which cells list a lamp, and in which order, never changes what it gives. */
static void world_light(void) {
    static Sector home;
    static Sector other;
    const CVector3 away = {0.0f, 50.0f, 0.0f};
    const CVector3 stand = {0.25f, 0.25f, 0.25f};
    g_gameSettings.lightingGamma = 0;
    g_gameSettings.flags = 0;
    g_vertexLightingMode = 1;

    sector_build(&home, 0, 1, 100);
    home.list->volumes[0].value = 0.5f;
    const Shared_ParticleLighting lit = light_at(stand, 1);
    CHECK(!black(&lit));

    /* The cell before it in the list reaches over the same place and lists another lamp alone. */
    sector_build(&other, 0, 1, 500);
    volume_move(&other, 0, away);
    sector_build(&home, 1, 1, 100);
    home.list->volumes[0].value = 0.5f;
    Shared_ParticleLighting overlapped = light_at(stand, 2);
    CHECK(!black(&overlapped) && same_light(&overlapped, &lit));

    /* A cell that lists no lamp at all hides none either. */
    sector_build(&other, 0, 0, 500);
    overlapped = light_at(stand, 2);
    CHECK(!black(&overlapped) && same_light(&overlapped, &lit));

    /* A lamp that both cells list shines once. */
    sector_build(&other, 0, 1, 100);
    other.list->volumes[0].value = 0.5f;
    overlapped = light_at(stand, 2);
    CHECK(same_light(&overlapped, &lit));

    /* Cones that hold the place in their box alone take no room from the lamp behind them in the list. */
    enum { CONES = 12 };
    sector_build(&home, 0, CONES + 1, 100);
    for (int i = 0; i < CONES; i++) {
        home.list->volumes[i].shape = 2;
    }
    home.list->volumes[CONES].value = 0.5f;
    const CVector3 behind = {-0.25f, 0.25f, 0.25f};
    const Shared_ParticleLighting crowded = light_at(behind, 1);
    sector_build(&home, 0, 1, 100);
    home.list->volumes[0].value = 0.5f;
    const Shared_ParticleLighting alone = light_at(behind, 1);
    CHECK(!black(&crowded) && same_light(&crowded, &alone));

    /* A place on the edge of its cell is in it, and on the edge of two cells in both. */
    const CVector3 edge = {5.0f, 0.25f, 5.0f};
    sector_build(&home, 0, 1, 100);
    volume_move(&home, 0, edge);
    const Shared_ParticleLighting cornered = light_at(edge, 1);
    CHECK(!black(&cornered));
    sector_build(&other, 0, 1, 500);
    volume_move(&other, 0, away);
    sector_build(&home, 1, 1, 100);
    volume_move(&home, 0, edge);
    home.extent = (WorldSectorExtent){5.0f, 5.0f, 15.0f, 15.0f};
    const Shared_ParticleLighting shared = light_at(edge, 2);
    CHECK(!black(&shared) && same_light(&shared, &cornered));

    /* The weapon in a hand is lit from one place. Where the lamps leave it at the floor of each channel, as outside every
     * lamp or every cell, or inside the box of a lamp whose shape misses it, it takes the light of the level. */
    const Shared_ParticleLighting room = {.ambient = {57, 58, 59}, .diffuse = {201, 202, 203}, .direction = {4, 5, 6}};
    g_playerModelLighting[0] = room;
    sector_build(&home, 0, 1, 100);
    sector_build(&other, 1, 1, 500);
    volume_move(&other, 0, away);
    const Shared_ParticleLighting unreached = light_at((CVector3){0.0f, 20.0f, 0.0f}, 2);
    CHECK(same_light(&unreached, &room));
    const Shared_ParticleLighting outside = light_at((CVector3){100.0f, 0.0f, 100.0f}, 2);
    CHECK(same_light(&outside, &room));
    home.list->volumes[0].shape = 2;
    const Shared_ParticleLighting missed = light_at(behind, 1);
    CHECK(same_light(&missed, &room));

    /* The brightness option brightens it as it brightens the light of a lamp, and the blanking cheat still blanks it. */
    g_gameSettings.lightingGamma = 255;
    const Shared_ParticleLighting bright = light_at((CVector3){0.0f, 20.0f, 0.0f}, 1);
    CHECK(bright.ambient[0] == 255 && bright.diffuse[0] == 255);
    g_gameSettings.lightingGamma = 0;
    g_gameSettings.flags = 0x4000;
    const Shared_ParticleLighting blanked = light_at((CVector3){0.0f, 20.0f, 0.0f}, 1);
    CHECK(blanked.ambient[0] == 0 && blanked.diffuse[0] == 0);
    g_gameSettings.flags = 0;

    /* A world without lamps, and one with them off, takes the light of the level. */
    const Shared_ParticleLighting level = {.ambient = {77, 78, 79}, .diffuse = {87, 88, 89}, .direction = {1, 2, 3}};
    g_playerModelLighting[0] = level;
    g_vertexLightingMode = 0;
    const Shared_ParticleLighting off = light_at(edge, 2);
    CHECK(same_light(&off, &level));
    g_vertexLightingMode = 1;
    sector_build(&home, 0, 0, 100);
    const Shared_ParticleLighting lampless = light_at(stand, 1);
    CHECK(same_light(&lampless, &level));
}

static void table_query(void) {
    static uint32_t table[(70 * sizeof(SceneLightVolume) + 512) / 4];
    uint8_t *sections[4];
    const uint32_t sizes[4] = {8, 8, 8 + 70 * sizeof(SceneLightVolume), 64};
    Deep_Pack(table, 4, sizes, sections);
    LightVolumeList *list = (LightVolumeList *)sections[2];
    list->count = 70;
    for (int i = 0; i < 70; i++) {
        list->volumes[i] = volume_make(3);
    }
    Box box = {.min = {-0.5f, -0.5f, -0.5f}, .max = {0.5f, 0.5f, 0.5f}};
    void *out[65];
    s32 count;
    u8 wanted = 0;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, NULL) == 0 && count == 64);
    list->volumes[0].animatedLight = 1;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, NULL) == 1);
    list->count = 0;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, NULL) == 0 && count == 0);

    /* A restricted volume is kept for the player, else only when the placed record is listed for
     * it. */
    list->count = 1;
    list->volumes[0] = volume_make(3);
    list->volumes[0].reservedWord = 1;
    uint32_t *ids = (uint32_t *)sections[3];
    const uint32_t idSizes[1] = {16};
    uint8_t *idSection[1];
    Deep_Pack(ids, 1, idSizes, idSection);
    u16 *entry = (u16 *)idSection[0];
    wanted = 1;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, &wanted) == 0 && count == 1);
    wanted = 0;
    g_placedKey = 5;
    const u16 listed[] = {5, 2005, 4005, 6005};
    for (int i = 0; i < 4; i++) {
        entry[0] = 1;
        entry[1] = listed[i];
        CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, &wanted) == 0 && count == 1);
    }
    entry[1] = 6;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, &wanted) == 0 && count == 0);
    entry[0] = 0;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, &wanted) == 0 && count == 0);
    ids[0] = 0;
    CHECK(Lighting_QueryLightVolumes(&box, table, out, &count, &wanted) == 0 && count == 0);
}

static void identity_words(PackedMatrixWords *words, float tx) {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    m[12] = tx;
    for (size_t k = 0; k < 8; k++) {
        const u32 a = (u32)(s32)(m[2 * k] * 65536.0f);
        const u32 b = (k & 1U) != 0U ? 0U : (u32)(s32)(m[2 * k + 1] * 65536.0f);
        words->upper[k] = (a & 0xFFFF0000U) | (b >> 16U);
        words->lower[k] = (a << 16U) | (b & 0xFFFFU);
    }
}

static R_Vertex g_vertices[20000];
static float g_normals[20000][3];
static float g_baked[20000][3];
static uint32_t g_slots[20000];
static uint16_t g_bones[20000];

static void model_reset(uint32_t vertices) {
    (void)memset(&g_model, 0, sizeof g_model);
    (void)memset(g_vertices, 0, sizeof g_vertices);
    (void)memset(g_normals, 0, sizeof g_normals);
    g_model.vertices = g_vertices;
    g_model.normals = g_normals;
    g_model.baked = g_baked;
    g_model.lit_slots = g_slots;
    g_model.vertex_count = vertices;
    g_model.lit_count = vertices;
    for (uint32_t i = 0; i < vertices; i++) {
        g_slots[i] = i;
        g_baked[i][0] = g_baked[i][1] = g_baked[i][2] = 100.0f;
    }
}

/* A block of exactly the size the model states, so a write past it is caught. */
static LitModel *lit_make(uint32_t count) {
    LitModel *lit = calloc(1, LitModel_Bytes(count));
    if (!lit)
        abort();
    lit->count = count;
    return lit;
}

static void model_light(void) {
    PackedMatrixWords matrices[2];
    identity_words(&matrices[0], 0.0f);
    identity_words(&matrices[1], 50.0f);
    (void)memset(g_sceneLightDirection, 0, sizeof g_sceneLightDirection);
    g_sceneLightDirection[2] = 127;
    g_gameSettings.flags = 0;
    g_gameSettings.lightingGamma = 0;

    CHECK(LitModel_Bytes(0) == offsetof(LitModel, bytes));
    CHECK(LitModel_Bytes(20000u * 10984u) == offsetof(LitModel, bytes) + 1537760000u);
#if SIZE_MAX > UINT32_MAX
    CHECK(LitModel_Bytes(UINT32_MAX) > (size_t)UINT32_MAX * 6u);
#endif

    const uint32_t sizes[] = {0, 1, 419, 1337, 1999, 10984, 20000};
    for (int i = 0; i < 7; i++) {
        model_reset(sizes[i]);
        LitModel *lit = lit_make(sizes[i]);
        Lighting_LightModel(&g_model, matrices, 0, NULL, 0, 0, lit);
        CHECK(!lit->animated);
        if (sizes[i] != 0) {
            CHECK(LitModel_Colors(lit)[sizes[i] - 1][2] == 100 &&
                  LitModel_Resting(lit)[0][0] == 100);
            CHECK(LitModel_Pulse(lit)[sizes[i] - 1] == 0);
        }
        free(lit);
    }

    const float baked[] = {-1000.0f, 0.0f, 1e-45f, 1e30f, INFINITY, -INFINITY};
    const uint8_t shown[] = {5, 5, 5, 255, 255, 5};
    model_reset(1);
    LitModel *lit = lit_make(1);
    for (int i = 0; i < 6; i++) {
        g_baked[0][0] = baked[i];
        Lighting_LightModel(&g_model, matrices, 0, NULL, 0, 0, lit);
        CHECK(LitModel_Colors(lit)[0][0] == shown[i]);
        CHECK(LitModel_Resting(lit)[0][0] == (shown[i] < 30    ? 30
                                              : shown[i] > 225 ? 225
                                                               : shown[i]));
    }
    g_baked[0][0] = 100.0f;

    g_normals[0][2] = 1.0f;
    Lighting_LightModel(&g_model, matrices, 0, NULL, 0, 1, lit);
    CHECK(LitModel_Colors(lit)[0][0] == 255);
    g_normals[0][2] = -1.0f;
    Lighting_LightModel(&g_model, matrices, 0, NULL, 0, 1, lit);
    CHECK(LitModel_Colors(lit)[0][0] >= 155 && LitModel_Colors(lit)[0][0] <= 156);

    const u32 gammas[] = {255, 256, UINT32_MAX};
    for (int i = 0; i < 3; i++) {
        g_gameSettings.lightingGamma = gammas[i];
        Lighting_LightModel(&g_model, matrices, 0, NULL, 0, 0, lit);
        CHECK(LitModel_Colors(lit)[0][0] == 255 && LitModel_Resting(lit)[0][0] == 225);
    }
    g_gameSettings.lightingGamma = 0;
    g_gameSettings.flags = 0x4000;
    Lighting_LightModel(&g_model, matrices, 0, NULL, 0, 0, lit);
    CHECK(LitModel_Colors(lit)[0][0] == 0 && LitModel_Resting(lit)[0][0] == 30);
    g_gameSettings.flags = 0;
    free(lit);

    /* An unlit vertex keeps its neighbours' slots and a skinned vertex follows its bone out of the
     * volume. */
    model_reset(3);
    g_slots[1] = PACK_LIT_NONE;
    g_slots[2] = 1;
    g_model.lit_count = 2;
    g_model.vertex_bones = g_bones;
    g_bones[0] = 0;
    g_bones[2] = 1;
    SceneLightVolume v = volume_make(3);
    SceneLightVolume *lights[1] = {&v};
    lit = lit_make(2);
    Lighting_LightModel(&g_model, matrices, 1, lights, 1, 0, lit);
    CHECK(LitModel_Colors(lit)[0][0] == 110 && LitModel_Colors(lit)[0][2] == 130);
    CHECK(LitModel_Colors(lit)[1][0] == 100);
    free(lit);

    model_reset(1);
    lit = lit_make(1);
    v.animatedLight = 1;
    v.animationSeed = 0;
    Lighting_LightModel(&g_model, matrices, 0, lights, 1, 0, lit);
    CHECK(lit->animated && LitModel_Pulse(lit)[0] == 0x10);
    v.animationSeed = 255;
    Lighting_LightModel(&g_model, matrices, 0, lights, 1, 0, lit);
    CHECK(LitModel_Pulse(lit)[0] == 0x40);
    v.animatedLight = 2;
    g_vertices[0].position[0] = -0.5f;
    Lighting_LightModel(&g_model, matrices, 0, lights, 1, 0, lit);
    CHECK(((unsigned)LitModel_Pulse(lit)[0] & (unsigned)LIT_PULSE_PHASE) != 0U);
    g_vertices[0].position[0] = NAN;
    Lighting_LightModel(&g_model, matrices, 0, lights, 1, 0, lit);
    CHECK(!lit->animated && LitModel_Pulse(lit)[0] == 0 && LitModel_Colors(lit)[0][0] == 100);
    free(lit);
}

/* The level 1 offset of phase 1 at a frame: half the table entry, rounded down. */
static int flicker(s32 frame) {
    const int byte = (uint8_t)g_lightAnimationOffsetTable[(unsigned)(frame + 4) % 64U];
    const int value = byte > 127 ? byte - 256 : byte;
    return value >= 0 ? value / 2 : -((1 - value) / 2);
}

static void model_animation(void) {
    LitModel *lit = lit_make(2);
    uint8_t (*colors)[3] = LitModel_Colors(lit);
    uint8_t (*resting)[3] = LitModel_Resting(lit);
    (void)memset(resting, 100, 6);
    (void)memset(colors, 1, 6);
    LitModel_Pulse(lit)[0] = 0x14; /* phase 1, level 1 */
    LitModel_Pulse(lit)[1] = 0;
    Lighting_AnimateModel(lit, 0);
    CHECK(colors[0][0] == 1);
    lit->animated = true;
    Lighting_AnimateModel(lit, 1);
    Lighting_AnimateModel(lit, -1);
    CHECK(colors[0][0] == 1);
    const s32 frames[] = {0, 2, 62, 64, -2, INT_MIN, INT_MAX - 7};
    for (int i = 0; i < 7; i++) {
        Lighting_AnimateModel(lit, frames[i]);
        const int offset = flicker(frames[i]);
        CHECK(colors[0][0] == 100 + offset && colors[1][0] == 1);
    }
    const int rates[] = {1, 37, 984};
    for (int r = 0; r < 3; r++) {
        for (s32 frame = 0; frame < rates[r]; frame++) {
            Lighting_AnimateModel(lit, frame);
        }
        const s32 last = (rates[r] - 1) - ((rates[r] - 1) % 2);
        CHECK(colors[0][0] == 100 + flicker(last));
    }
    free(lit);
}

static void model_resources(void) {
    PackedMatrixWords matrix;
    identity_words(&matrix, 0.0f);
    Box bounds = {.min = {-0.5f, -0.5f, -0.5f}, .max = {0.5f, 0.5f, 0.5f}};
    int modelResource = 0;
    g_world.sectorEntryCount = 0;
    model_reset(2);
    g_normals[0][2] = 1.0f;
    (void)memset(g_sceneLightDirection, 0, sizeof g_sceneLightDirection);
    g_sceneLightDirection[2] = 127;

    for (int mode = 0; mode < 2; mode++) {
        g_vertexLightingMode = mode;
        void **resource =
            (void **)Lighting_BuildLitModel(&modelResource, NULL, &bounds, &matrix, 0, NULL);
        LitModel *lit = *resource;
        CHECK(lit->model == g_modelKey && lit->count == 2 && LitModel_Colors(lit)[0][0] == 255);
    }
    static Sector s;
    sector_build(&s, 0, 1, 1);
    g_world.sectorEntryCount = 1;
    void **resource =
        (void **)Lighting_BuildLitModel(&modelResource, NULL, &bounds, &matrix, 0, NULL);
    CHECK(LitModel_Colors(*resource)[0][0] == 110);
    g_world.sectorEntryCount = 0;
    g_allocationFails = 1;
    CHECK_FATAL(Lighting_BuildLitModel(&modelResource, NULL, &bounds, &matrix, 0, NULL));
    g_allocationFails = 0;

    s32 serial = 77;
    u32 shown = 0;
    void *geometry = &modelResource;
    LitModel *cached = lit_make(2);
    cached->model = g_modelKey;
    g_cached.data = cached;
    g_model.lit_count = 0;
    CHECK(Lighting_RequestLitModel(&serial, &shown, &geometry, NULL, 0, NULL, NULL) == NULL &&
          shown == 0);
    g_model.lit_count = 2;
    CHECK(Lighting_RequestLitModel(&serial, &shown, &geometry, NULL, 0, NULL, NULL) == cached);
    CHECK(serial == 77 && shown == g_modelKey && g_pairedKey == 77 && g_used == 1 &&
          g_unlocked == 1);
    g_modelKey = 6;
    cached->model = 6;
    CHECK(Lighting_RequestLitModel(&serial, &shown, &geometry, NULL, 0, NULL, NULL) == cached);
    CHECK(serial == 0x400 && shown == 6);
    g_serial = 0x3FFFFF;
    g_modelKey = 7;
    cached->model = 7;
    Lighting_RequestLitModel(&serial, &shown, &geometry, NULL, 0, NULL, NULL);
    CHECK(serial == 0);
    cached->model = 8;
    CHECK_FATAL(Lighting_RequestLitModel(&serial, &shown, &geometry, NULL, 0, NULL, NULL));
    g_pairedFails = 1;
    CHECK_FATAL(Lighting_RequestLitModel(&serial, &shown, &geometry, NULL, 0, NULL, NULL));
    free(cached);
    free(g_block);
}

int main(void) {
    local_volumes();
    volume_evaluation();
    box_decoding();
    world_query();
    world_light();
    table_query();
    model_light();
    model_animation();
    model_resources();
    return Deep_Report("lighting");
}

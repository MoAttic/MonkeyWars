/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the record sort, the resource unpacker, the light volumes, the vertex light and the dynamic light pool.
 * The real units run here, the cache and the pack sections are faked. */
#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/OBJB.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "LIGHTING/LIT_MODEL.H"
#include "RENDER/CRESOURCE_UNPACKREQUEST.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/PARTICLE_SPAWNINTERPOLATEDTRAIL.H"
#include "assets/pack_model.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct SceneLightVolume SceneLightVolume;

typedef struct WorldBounds {
    f32 minX, minY, minZ, maxX, maxY, maxZ;
} WorldBounds;

extern s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed);
extern s32 Lighting_EvaluateLocalVolume(SceneLightVolume *volume, CVector3 localPosition, CVector3 *direction,
                                        f32 *intensity);
extern s32 Lighting_EvaluateLightVolume(SceneLightVolume *volume, CVector3 worldPoint, CVector3 surfaceNormal,
                                        f32 *transform, CVector3 *contribution, f32 *weight);
extern s32 Lighting_QueryLightVolumes(WorldBounds *bounds, void *table, void **out, s32 *count, u8 *wanted);
extern void Gdynlight_AccumulateLightDirections(CDLight **lights, CVector3 position, CVector3 *sum, f32 *remaining);
extern void *Gdynlight_AllocateLightNode(void *lists, void *descriptor);
extern void Gdynlight_ReleaseLight(IntrusiveList *lists, CDLight *light);
extern void *Gdynlight_GetFirstLight(void *list);
extern void *Gdynlight_GetNextLight(void *unused, void *node);
extern void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset);
extern void List_PrependIntrusive(void *list, void *node);
extern f32 g_lightVolumeSphereDistanceLookup[];
extern s8 g_lightAnimationOffsetTable[];
extern u8 g_sceneLightDirection[];

/* ---- fakes ------------------------------------------------------------------------------------------------------- */

static void *allocation;
static void *replaced;
static s32 requested_bytes;

void *Cache_AllocResourceBlock(s32 heap, void *handle, s32 bytes) {
    (void)heap;
    (void)handle;
    requested_bytes = bytes;
    return allocation;
}

void Cache_ReplaceResourceBlock(s32 heap, void **handle, void *block) {
    (void)heap;
    (void)handle;
    replaced = block;
}

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

u32 Game_F32ToU32(f32 value) { return value > 0.0f ? (u32)value : 0U; }

/* A pack is a table of its sections. */
void *GetPackSection(void *table, s32 index) { return ((void **)table)[index]; }

int Statinst_FindPlacedPropIndex(void *wanted, void *table) {
    (void)wanted;
    (void)table;
    return 7;
}

/* ---- record sort ------------------------------------------------------------------------------------------------- */

typedef struct Record {
    s32 key;
    s32 payload;
    s32 check;
} Record;

static int comparisons;

static int compare_records(void *left, void *right) {
    ++comparisons;
    const s32 a = ((const Record *)left)->key;
    const s32 b = ((const Record *)right)->key;
    return (a > b) - (a < b);
}

static void swap_records(void *left, void *right) {
    Record held = *(Record *)left;
    *(Record *)left = *(Record *)right;
    *(Record *)right = held;
}

enum { RECORDS = 1000 };

typedef enum Order { ASCENDING, DESCENDING, EQUAL, DUPLICATES, EXTREMES, SCATTERED, ORDERS } Order;

static s32 key_of(Order order, u32 i) {
    switch (order) {
    case ASCENDING: return (s32)i;
    case DESCENDING: return -(s32)i;
    case EQUAL: return 5;
    case DUPLICATES: return (s32)(i % 3U);
    case EXTREMES: return i % 2U != 0U ? INT_MAX : INT_MIN;
    default: return (s32)((i * 733U + 11U) % 1009U);
    }
}

static void check_sort(Order order, u32 count) {
    static Record records[RECORDS + 2];
    static bool seen[RECORDS];
    for (u32 i = 0; i < RECORDS + 2U; ++i)
        records[i] = (Record){.key = -12345, .payload = -1, .check = -1};
    for (u32 i = 0; i < count; ++i)
        records[i + 1U] = (Record){.key = key_of(order, i), .payload = (s32)i, .check = -(s32)i - 1};
    PpDecom_QuickSortRecords((char *)&records[1], count, sizeof records[0], compare_records, swap_records);
    memset(seen, 0, sizeof seen);
    for (u32 i = 0; i < count; ++i) {
        const Record *record = &records[i + 1U];
        Test_Check(record->payload >= 0 && (u32)record->payload < count && !seen[record->payload], "a permutation");
        seen[record->payload] = true;
        Test_Check(record->check == -record->payload - 1 && record->key == key_of(order, (u32)record->payload),
                   "a record moves whole");
        Test_Check(i == 0U || records[i].key <= record->key, "the keys ascend");
    }
    Test_Check(records[0].payload == -1 && records[count + 1U].payload == -1, "the neighbours are untouched");
}

static void test_sort(void) {
    Record pair[2] = {{.key = 2}, {.key = 1}};
    comparisons = 0;
    PpDecom_QuickSortRecords((char *)pair, 0U, sizeof pair[0], compare_records, swap_records);
    PpDecom_QuickSortRecords((char *)pair, 1U, sizeof pair[0], compare_records, swap_records);
    PpDecom_QuickSortRecords((char *)pair, 2U, 0U, compare_records, swap_records);
    Test_Check(comparisons == 0 && pair[0].key == 2, "no records, one record and no width do nothing");
    PpDecom_SelectionSortRange((char *)pair, (char *)pair, (s32)sizeof pair[0], compare_records, swap_records);
    Test_Check(comparisons == 0 && pair[0].key == 2, "a range of one record is sorted");

    const u32 counts[] = {0U, 1U, 2U, 8U, 9U, 17U, RECORDS};
    for (int order = ASCENDING; order < ORDERS; ++order)
        for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i)
            check_sort((Order)order, counts[i]);
}

/* ---- resource unpack ---------------------------------------------------------------------------------------------- */

static void test_unpack(void) {
    s32 stored[3] = {11, 22, 33};
    s32 destination[3] = {0};
    void *block = destination;
    struct ResourcePayloadSizeView source = {.payload = stored, .byteCount = (s32)sizeof stored};
    void *handle = &source;

    void *const blockAddress = (void *)&block;
    allocation = blockAddress;
    replaced = NULL;
    requested_bytes = -1;
    Test_Check(Ppdecom_UnpackResource(&handle, INT_MIN) == 1 && requested_bytes == -1 && replaced == NULL,
               "a retained resource is left as it is");
    Test_Check(Ppdecom_UnpackResource(&handle, 0) == 1, "a stored resource unpacks");
    Test_Check(requested_bytes == 12 && replaced == blockAddress && memcmp(destination, stored, sizeof stored) == 0,
               "the payload is copied and installed");

    source.byteCount = 0;
    destination[0] = 99;
    Test_Check(Ppdecom_UnpackResource(&handle, 0) == 1 && destination[0] == 99, "an empty payload copies nothing");

    allocation = NULL;
    replaced = blockAddress;
    Test_Check(Ppdecom_UnpackResource(&handle, 0) == 0 && replaced == NULL, "no memory installs an empty block");

    allocation = blockAddress;
    replaced = NULL;
    CResource_UnpackRequest(UINTPTR_MAX, (struct ResourceLoadRequest *)&handle);
    Test_Check(replaced == blockAddress,"the load callback unpacks its request");
}

/* ---- light volumes ------------------------------------------------------------------------------------------------ */

static void identity(f32 *matrix) {
    memset(matrix, 0, 16U * sizeof *matrix);
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
}

/* A box volume around the origin that lights fully from every side. */
static SceneLightVolume volume(void) {
    SceneLightVolume light;
    memset(&light, 0, sizeof light);
    light.value = 1.0f;
    light.direction = (CVector3){100.0f, 50.0f, 0.0f};
    light.axis = (CVector3){0.0f, 2.0f, 0.0f};
    identity(light.inverse);
    light.bounds.min = (CVector3){-1.0f, -1.0f, -1.0f};
    light.bounds.max = (CVector3){1.0f, 1.0f, 1.0f};
    light.shape = 1;
    return light;
}

static void test_local_volume(void) {
    SceneLightVolume light = volume();
    CVector3 direction;
    f32 intensity = -1.0f;
    const CVector3 outside[] = {{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
                                {0.0f, 0.0f, -1.0f}, {FLT_MAX, 0.0f, 0.0f}, {0.0f, -FLT_MAX, 0.0f}};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        Test_Check(Lighting_EvaluateLocalVolume(&light, outside[i], &direction, &intensity) == 0,
                   "the faces of the unit cube and beyond are outside");
        Test_Check(intensity == 0.0f && direction.x == 1.0f && direction.y == 0.0f && direction.z == 0.0f,
                   "outside gives the default direction and no light");
    }

    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    Test_Check(Lighting_EvaluateLocalVolume(&light, origin, &direction, &intensity) == 1, "the centre is inside");
    Test_Check(intensity == 1.0f && direction.y == 1.0f, "a box lights along its normalised axis");

    light.falloff = 1.0f;
    const CVector3 half = {-0.25f, 0.5f, -0.125f};
    Lighting_EvaluateLocalVolume(&light, half, &direction, &intensity);
    Test_Check(intensity == 0.5f, "a box fades with its largest axis distance");

    light.shape = 0;
    light.falloff = 0.0f;
    Test_Check(Lighting_EvaluateLocalVolume(&light, origin, &direction, &intensity) == 1 && intensity == 1.0f,
               "the centre of a sphere");
    Test_Check(direction.x == 0.0f && direction.y == 0.0f && direction.z == 0.0f, "the centre has no direction");
    const CVector3 corner = {0.9f, 0.9f, 0.0f};
    Test_Check(Lighting_EvaluateLocalVolume(&light, corner, &direction, &intensity) == 0, "a corner misses a sphere");

    light.shape = 2;
    const CVector3 behind = {0.0f, 0.0f, 0.0f};
    const CVector3 wide = {0.25f, 0.5f, 0.0f};
    const CVector3 ahead = {0.5f, 0.0f, 0.0f};
    Test_Check(Lighting_EvaluateLocalVolume(&light, behind, &direction, &intensity) == 0, "the tip of a cone");
    Test_Check(Lighting_EvaluateLocalVolume(&light, wide, &direction, &intensity) == 0, "outside the cone angle");
    Test_Check(Lighting_EvaluateLocalVolume(&light, ahead, &direction, &intensity) == 1, "on the cone axis");
    Test_Check(intensity == 1.0f && direction.x == 1.0f, "the axis of a cone is fully lit");

    light.shape = UINT8_MAX;
    Test_Check(Lighting_EvaluateLocalVolume(&light, ahead, &direction, &intensity) == 1 && intensity == 1.0f,
               "an unknown shape does not fade");
}

static void test_light_volume(void) {
    SceneLightVolume light = volume();
    f32 transform[16];
    identity(transform);
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    const CVector3 up = {0.0f, FLT_MIN, 0.0f};
    CVector3 contribution = {0};
    f32 weight = -7.0f;
    for (int scaled = 0; scaled < 2; ++scaled) {
        light.flagB9 = (u8)scaled;
        light.flagB8 = 0;
        Test_Check(Lighting_EvaluateLightVolume(&light, origin, up, transform, &contribution, &weight) == 1, "lit");
        Test_Check(weight == 1.0f && contribution.x == 100.0f && contribution.y == 50.0f, "full weight");
        light.flagB8 = 1;
        Test_Check(Lighting_EvaluateLightVolume(&light, origin, up, transform, &contribution, NULL) == 1, "no weight");
        Test_Check(contribution.x == -100.0f && weight == 1.0f, "a dark volume subtracts");
    }
    light.flagB8 = 0;
    light.value = 0.0f;
    const CVector3 along = {0.0f, 1.0f, 0.0f};
    const CVector3 inside = {0.0f, 0.5f, 0.0f};
    Lighting_EvaluateLightVolume(&light, inside, along, transform, &contribution, &weight);
    Test_Check(weight == 0.0f && contribution.x == 0.0f, "a face turned away gets no directed light");

    const CVector3 far = {FLT_MAX, 0.0f, 0.0f};
    weight = -7.0f;
    Test_Check(Lighting_EvaluateLightVolume(&light, far, along, transform, &contribution, &weight) == 0 &&
                   weight == -7.0f,
               "a miss writes no weight");
}

typedef struct VolumeTable {
    s32 stride;
    s32 count;
    SceneLightVolume volumes[70];
} VolumeTable;

static void test_volume_query(void) {
    static VolumeTable table;
    s32 ids = 0;
    void *entries[4] = {NULL, NULL, &table, &ids};
    void *const sections = (void *)entries;
    for (int i = 0; i < 70; ++i) {
        table.volumes[i] = volume();
        table.volumes[i].transform[0] = (f32)i;
    }
    WorldBounds bounds = {-0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 0.5f};
    void *out[64];
    u8 wanted = 0;
    s32 count = -1;

    table.count = 0;
    Test_Check(Lighting_QueryLightVolumes(&bounds, sections, out, &count, &wanted) == 0 && count == 0, "empty table");

    table.count = 1;
    table.volumes[0].animatedLight = 1;
    Test_Check(Lighting_QueryLightVolumes(&bounds, sections, out, &count, &wanted) == 1 && count == 1,
               "a flickering volume is reported");
    WorldBounds touching = {1.0f, -0.5f, -0.5f, 2.0f, 0.5f, 0.5f};
    Test_Check(Lighting_QueryLightVolumes(&touching, sections, out, &count, &wanted) == 0 && count == 0,
               "touching boxes do not meet");
    WorldBounds everything = {-FLT_MAX, -FLT_MAX, -FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX};
    table.count = 70;
    Lighting_QueryLightVolumes(&everything, sections, out, &count, &wanted);
    Test_Check(count == 64 && out[63] == &table.volumes[63], "the query holds at most 64 volumes");

    table.count = 1;
    table.volumes[0].reservedWord = 1;
    Lighting_QueryLightVolumes(&bounds, sections, out, &count, &wanted);
    Test_Check(count == 0, "a restricted volume without an id list is left out");
    wanted = 1;
    Lighting_QueryLightVolumes(&bounds, sections, out, &count, &wanted);
    Test_Check(count == 1, "a restricted volume is kept for a wanted byte of one");
    table.volumes[0].reservedWord = 0;

    static WorldSectorExtent extent = {-10.0f, -10.0f, 10.0f, 10.0f};
    static WorldSectorModel model;
    static WorldSector sectors[2];
    model.pack = sections;
    g_world.sectors = sectors;
    g_world.sectorEntryCount = 0;
    Test_Check(Lighting_QueryLightVolumes(&bounds, NULL, out, &count, &wanted) == 0 && count == 0, "no sector");
    for (int i = 0; i < 2; ++i) {
        g_world.sectors[i].resource = &model;
        g_world.sectors[i].bounds = &extent;
    }
    g_world.sectorEntryCount = 1;
    Test_Check(Lighting_QueryLightVolumes(&bounds, NULL, out, &count, &wanted) == 1 && count == 1, "one sector");
    g_world.sectorEntryCount = 2;
    Test_Check(Lighting_QueryLightVolumes(&bounds, NULL, out, &count, &wanted) == 1 && count == 1,
               "a volume two sectors share is taken once");
    table.count = 70;
    Lighting_QueryLightVolumes(&everything, NULL, out, &count, &wanted);
    Test_Check(count == 64, "the world query holds at most 64 volumes");
    g_world.sectorEntryCount = 0;
}

/* ---- vertex light ------------------------------------------------------------------------------------------------- */

typedef union LitBlock {
    LitModel lit;
    u8 storage[sizeof(LitModel) + 28U]; /* four lit slots */
} LitBlock;

static void test_animation(void) {
    static LitBlock block;
    LitModel *lit = &block.lit;
    Test_Check(LitModel_Bytes(0U) == offsetof(LitModel, bytes), "an empty block is its header");
    lit->count = 0U;
    lit->animated = true;
    Lighting_AnimateModel(lit, 0);

    lit->count = 3U;
    uint8_t(*colors)[3] = LitModel_Colors(lit);
    uint8_t(*resting)[3] = LitModel_Resting(lit);
    uint8_t *pulse = LitModel_Pulse(lit);
    memset(lit->bytes, 0, 21U);
    pulse[1] = 0x10;
    pulse[2] = (u8)(0x70U | (u32)LIT_PULSE_LEVEL);
    memset(resting[1], 255, 3U);
    memset(colors, 9, 9U);

    lit->animated = false;
    Lighting_AnimateModel(lit, 0);
    Test_Check(colors[1][0] == 9, "a block that does not flicker stays");
    lit->animated = true;
    Lighting_AnimateModel(lit, 1);
    Lighting_AnimateModel(lit, INT_MAX);
    Test_Check(colors[1][0] == 9, "odd frames do not move");

    const s32 frames[] = {INT_MIN, -2, 0, 2, 16, 62, 64, INT_MAX - 29};
    for (size_t f = 0; f < sizeof frames / sizeof frames[0]; ++f) {
        Lighting_AnimateModel(lit, frames[f]);
        Test_Check(colors[0][0] == 9, "a vertex without a phase rests");
        for (u32 i = 1; i < 3U; ++i) {
            const u32 bits = pulse[i];
            const u32 phase = (bits & (u32)LIT_PULSE_PHASE) >> 2U;
            const u32 level = (bits & (u32)LIT_PULSE_LEVEL) >> (u32)LIT_PULSE_LEVEL_SHIFT;
            const u8 raw = (u8)g_lightAnimationOffsetTable[((u32)frames[f] + phase) & 0x3FU];
            const s32 full = raw < 128U ? (s32)raw : (s32)raw - 256; /* the table holds signed bytes */
            /* Damping halves the offset once per level, rounding down. */
            const s32 offset = full >= 0 ? (s32)((u32)full >> level) : -(s32)((u32)(-full - 1) >> level) - 1;
            const s32 moved = (s32)resting[i][0] + offset;
            const s32 expected = moved < 0 ? 0 : moved > 255 ? 255 : moved;
            Test_Check((s32)colors[i][0] == expected && (s32)colors[i][2] == expected, "the flicker clamps to a byte");
        }
    }
}

typedef struct OneVertex {
    R_Vertex vertex;
    float normal[1][3];
    float baked[1][3];
    uint32_t slot;
    Pack_Model pack;
    PackedMatrixWords matrix;
} OneVertex;

static void one_vertex(OneVertex *model) {
    memset(model, 0, sizeof *model);
    model->pack.vertices = &model->vertex;
    model->pack.normals = model->normal;
    model->pack.baked = model->baked;
    model->pack.lit_slots = &model->slot;
    model->pack.lit_count = 1U;
    model->pack.vertex_count = 1U;
    model->normal[0][2] = 1.0f;
    model->matrix.upper[0] = 0x00010000U;
    model->matrix.upper[2] = 0x00000001U;
    model->matrix.upper[5] = 0x00010000U;
}

static void test_vertex_light(void) {
    static LitBlock block;
    LitModel *lit = &block.lit;
    static OneVertex model;
    one_vertex(&model);
    lit->count = 1U;
    uint8_t(*colors)[3] = LitModel_Colors(lit);
    uint8_t(*resting)[3] = LitModel_Resting(lit);
    g_gameSettings.flags = 0U;
    g_gameSettings.lightingGamma = 0U;

    model.baked[0][0] = -FLT_MAX;
    model.baked[0][1] = 100.0f;
    model.baked[0][2] = FLT_MAX;
    lit->animated = true;
    Lighting_LightModel(&model.pack, &model.matrix, 0, NULL, 0, 0, lit);
    Test_Check(colors[0][0] == 5 && colors[0][1] == 100 && colors[0][2] == 255, "a colour clamps to 5 through 255");
    Test_Check(resting[0][0] == 30 && resting[0][1] == 100 && resting[0][2] == 225, "a flicker centre clamps closer");
    Test_Check(!lit->animated && LitModel_Pulse(lit)[0] == 0, "no volume means no flicker");

    g_gameSettings.lightingGamma = UINT_MAX;
    Lighting_LightModel(&model.pack, &model.matrix, 0, NULL, 0, 0, lit);
    Test_Check(colors[0][0] == 255 && resting[0][0] == 225, "the brightest setting is white");
    g_gameSettings.flags = 0x4000U;
    Lighting_LightModel(&model.pack, &model.matrix, 0, NULL, 0, 0, lit);
    Test_Check(colors[0][2] == 0 && resting[0][2] == 30, "the black setting wins");
    g_gameSettings.flags = 0U;
    g_gameSettings.lightingGamma = 0U;

    memset(model.baked, 0, sizeof model.baked);
    memset(g_sceneLightDirection, 0, 3U);
    g_sceneLightDirection[2] = 127U;
    Lighting_LightModel(&model.pack, &model.matrix, 0, NULL, 0, 1, lit);
    Test_Check(colors[0][0] == 255, "a face toward the level light");
    g_sceneLightDirection[2] = 0x81U; /* minus 127 as a signed byte */
    Lighting_LightModel(&model.pack, &model.matrix, 0, NULL, 0, 1, lit);
    Test_Check(colors[0][0] >= 55 && colors[0][0] <= 56, "a face turned away keeps the ambient share");

    SceneLightVolume light = volume();
    SceneLightVolume *lights[1] = {&light};
    light.animatedLight = 1;
    light.animationSeed = 9;
    Lighting_LightModel(&model.pack, &model.matrix, 0, lights, 1, 0, lit);
    Test_Check(colors[0][0] == 100 && colors[0][1] == 50 && colors[0][2] == 5, "a volume adds its colour");
    Test_Check(lit->animated && LitModel_Pulse(lit)[0] == 0x30, "the seed gives the phase");
    light.animatedLight = 2;
    Lighting_LightModel(&model.pack, &model.matrix, 0, lights, 1, 0, lit);
    Test_Check(LitModel_Pulse(lit)[0] == 0x10, "the place gives the phase");

    model.vertex.position[0] = 1.0f;
    Lighting_LightModel(&model.pack, &model.matrix, 0, lights, 1, 0, lit);
    Test_Check(colors[0][0] == 5 && !lit->animated, "the far face of the bounds is outside");

    model.slot = PACK_LIT_NONE;
    colors[0][0] = 77;
    Lighting_LightModel(&model.pack, &model.matrix, 0, lights, 1, 0, lit);
    Test_Check(colors[0][0] == 77, "a vertex the game does not light is skipped");
    model.slot = 0U;
    model.pack.vertex_count = 0U;
    Lighting_LightModel(&model.pack, &model.matrix, 0, lights, 1, 0, lit);
    Test_Check(colors[0][0] == 77 && !lit->animated, "a model without vertices");
}

/* ---- dynamic lights ----------------------------------------------------------------------------------------------- */

static void test_light_pool(void) {
    static struct CGameDynamicLight_t pool;
    IntrusiveList *lists = &pool.m_ActiveList;
    List_InitializeIntrusive(&pool.m_ActiveList, (s32)offsetof(CDLight, m_pPrev), (s32)offsetof(CDLight, m_pNext));
    List_InitializeIntrusive(&pool.m_FreeList, (s32)offsetof(CDLight, m_pPrev), (s32)offsetof(CDLight, m_pNext));
    LightData data = {.falloff = 10};
    Test_Check(Gdynlight_AllocateLightNode(lists, &data) == NULL, "an empty free list gives no light");
    Test_Check(Gdynlight_GetFirstLight(&pool.m_ActiveList) == NULL, "no active light");

    for (int i = 0; i < 8; ++i)
        List_PrependIntrusive(&pool.m_FreeList, &pool.m_DLights[i]);
    CDLight *held[8];
    for (int i = 0; i < 8; ++i) {
        held[i] = Gdynlight_AllocateLightNode(lists, &data);
        Test_Check(held[i] != NULL && held[i]->m_pROMLight == &data && held[i]->m_bEnabled == 0, "a fresh light");
    }
    Test_Check(Gdynlight_AllocateLightNode(lists, &data) == NULL, "the ninth light does not exist");
    Test_Check(Gdynlight_GetFirstLight(&pool.m_ActiveList) == held[7], "the newest light is first");
    int walked = 0;
    for (CDLight *node = Gdynlight_GetFirstLight(&pool.m_ActiveList); node != NULL;
         node = Gdynlight_GetNextLight(NULL, node))
        ++walked;
    Test_Check(walked == 8 && pool.m_ActiveList.count == 8, "every light is walked");

    held[0]->m_bEnabled = 1;
    Gdynlight_ReleaseLight(lists, held[0]);
    Test_Check(held[0]->m_bEnabled == 0 && pool.m_ActiveList.count == 7 && pool.m_FreeList.count == 1, "released");
    Test_Check(Gdynlight_AllocateLightNode(lists, &data) == held[0], "a released light is reused");
}

static void test_light_directions(void) {
    LightData data = {.falloff = 10};
    CDLight light = {.m_pROMLight = &data, .m_bEnabled = 1};
    CDLight *head = NULL;
    CVector3 sum = {0};
    f32 remaining = 1.0f;
    const CVector3 centre = {0.0f, 0.0f, 0.0f};
    Gdynlight_AccumulateLightDirections(&head, centre, &sum, &remaining);
    Test_Check(remaining == 1.0f && sum.x == 0.0f, "no light changes nothing");

    head = &light;
    light.m_bEnabled = 0;
    Gdynlight_AccumulateLightDirections(&head, centre, &sum, &remaining);
    Test_Check(remaining == 1.0f, "a disabled light is skipped");
    light.m_bEnabled = 1;

    const CVector3 edge = {-5.0f, 3.0f, -2.0f};
    Gdynlight_AccumulateLightDirections(&head, edge, &sum, &remaining);
    Test_Check(remaining == 1.0f, "a light does not reach its own falloff distance");
    data.falloff = 0;
    Gdynlight_AccumulateLightDirections(&head, centre, &sum, &remaining);
    Test_Check(remaining == 1.0f, "a falloff of zero reaches nothing");

    data.falloff = 10;
    Gdynlight_AccumulateLightDirections(&head, centre, &sum, &remaining);
    Test_Check(remaining == 0.6f && sum.x == 0.0f && sum.y == 0.0f && sum.z == 0.0f, "at the light, no direction");
    remaining = 1.0f;
    const CVector3 half = {-5.0f, 0.0f, 0.0f};
    Gdynlight_AccumulateLightDirections(&head, half, &sum, &remaining);
    Test_Check(fabsf(sum.x - 0.2f) < 0.001f && fabsf(remaining - 0.8f) < 0.001f, "half way gives half the weight");

    data.falloff = UINT16_MAX;
    light.x = INT16_MAX;
    light.y = INT16_MIN;
    const CVector3 far = {0.0f, 0.0f, FLT_MAX};
    remaining = 1.0f;
    Gdynlight_AccumulateLightDirections(&head, far, &sum, &remaining);
    Test_Check(remaining == 1.0f, "an extreme distance is out of reach");
}

int main(void) {
    test_sort();
    test_unpack();
    test_local_volume();
    test_light_volume();
    test_volume_query();
    test_animation();
    test_vertex_light();
    test_light_pool();
    test_light_directions();
    return 0;
}

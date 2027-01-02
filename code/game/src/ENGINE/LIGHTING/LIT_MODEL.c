/**
 * @module The vertex light of placed models: baked colours, light volumes, the flicker and the cache resource of both.
 */
#include <string.h>

#include "LIGHTING/LIGHTING.H"
#include "LIGHTING/LIT_MODEL.H"

#include "COMMON/MANAGER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "assets/pack_model.h"

struct CacheResourceNode;
struct CacheResourceBlockView;
extern void Graphu64_ConvertMatrixToFloat(f32 *, PackedMatrixWords *);
extern void Graphu64_TransformPoint(void *, void *, void *);
extern void Graphu64_TransformDirection(void *, void *, void *);
extern void Graphu64_NormalizeVec3(f32 *);
extern struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, const void *);
extern void Cache_MarkResourceInUse(s32, struct CacheResourceNode *);
extern void Cache_UnlockResource(void *, struct CacheResourceNode *);
extern u32 Game_F32ToU32(f32);
extern s32 Lighting_QueryLightVolumes(void *bounds, void *table, void **out, s32 *countOut, u8 *wanted);
extern int Statinst_AdvanceResourceKey(void);

extern char s_litVerticesAllocationTag[];
extern int g_vertexLightingMode;
extern s32 g_litGeometryResourceKeyFlags;
extern s32 g_gameLoopFrameCount;
extern s8 g_lightAnimationOffsetTable[];

enum {
    LIT_VOLUME_LIMIT = 64,        /* the volumes one query returns at most */
    LIT_SETTING_BLACK = 0x4000,   /* setting flag: lit vertices are black */
    LIT_RESTING_LOW = 30,         /* a flicker moves around a colour clamped to this span */
    LIT_RESTING_HIGH = 225,
    LIT_FLICKER_BY_PLACE = 2      /* animatedLight: the phase follows the position, else the seed of the volume */
};

/** The ambient share of the directional light, 56 of 255. */
static const f32 k_directionalAmbient = 0.2196078598f;

/**
 * Clamps a light channel to a byte.
 * @param value Channel value.
 * @param low Lowest result.
 * @param high Highest result.
 * @return The byte.
 */
static u8 channel(f32 value, f32 low, f32 high) {
    if (value < low)
        return (u8)low;
    return (u8)(value > high ? high : value);
}

/**
 * Shifts a signed offset down, rounding towards negative infinity as the arithmetic shift does.
 * @param value Offset.
 * @param places Bit places, below 32.
 * @return The shifted offset.
 */
static s32 shift_down(s32 value, u32 places) {
    return value < 0 ? -(s32)((u32)(-(value + 1)) >> places) - 1 : (s32)((u32)value >> places);
}

/**
 * Tells whether a coordinate lies in the span of a volume on one axis.
 * @param low Lowest coordinate, inside the span.
 * @param high Highest coordinate, outside the span.
 * @param value Coordinate.
 * @return Non zero when it does.
 */
static s32 axis_holds(f32 low, f32 high, f32 value) {
    return high > value && low <= value;
}

/**
 * Tells whether a point lies in the bounds of a volume.
 * @param volume Light volume.
 * @param point World position.
 * @return Non zero when it does.
 */
static s32 volume_holds(const SceneLightVolume *volume, const CVector3 *point) {
    return axis_holds(volume->bounds.min.x, volume->bounds.max.x, point->x) &&
           axis_holds(volume->bounds.min.y, volume->bounds.max.y, point->y) &&
           axis_holds(volume->bounds.min.z, volume->bounds.max.z, point->z);
}

/**
 * Adds the light volumes around a vertex to its colour.
 * @param lights Light volumes.
 * @param lightCount Number of volumes.
 * @param position World position.
 * @param normal World normal, any length.
 * @param sum Colour the volumes are added to.
 * @return Pulse byte of the last flickering volume that reaches the vertex, 0 when none does.
 */
static u8 volumes_add(SceneLightVolume **lights, s32 lightCount, CVector3 position, CVector3 normal, CVector3 *sum) {
    const SceneLightVolume *flicker = NULL;
    f32 strength = 0.0f;
    for (s32 j = 0; j < lightCount; ++j) {
        SceneLightVolume *light = lights[j];
        CVector3 contribution = {0};
        f32 amount = 0.0f;
        if (!volume_holds(light, &position) ||
            Lighting_EvaluateLightVolume(light, position, normal, light->inverse, &contribution, &amount) == 0)
            continue;
        sum->x += contribution.x;
        sum->y += contribution.y;
        sum->z += contribution.z;
        if (light->animatedLight != 0) {
            flicker = light;
            strength = amount;
        }
    }
    if (flicker == NULL || strength < 0.1f)
        return 0;
    const u32 seed = flicker->animatedLight == LIT_FLICKER_BY_PLACE
                         ? Game_F32ToU32(position.x) / 10 + Game_F32ToU32(position.y) / 10 + Game_F32ToU32(position.z) / 10
                         : flicker->animationSeed;
    u32 level = 2u;
    if (!(strength < 0.3f))
        level = strength < 0.6f ? 1u : 0u;
    return (u8)(((seed % 7u + 1u) << 4u) | (level << (u32)LIT_PULSE_LEVEL_SHIFT));
}

/**
 * Gives a block that got other colours a number that no block had before.
 * @param lit The block.
 */
static void colors_changed(LitModel *lit) {
    static u32 last;
    last = last == UINT32_MAX ? 1u : last + 1u;
    lit->revision = last;
}

void Lighting_LightModel(const struct Pack_Model *pack, PackedMatrixWords *matrices, s32 skinned,
                         SceneLightVolume **lights, s32 lightCount, s32 directional, LitModel *lit) {
    uint8_t(*colors)[3] = LitModel_Colors(lit);
    uint8_t(*resting)[3] = LitModel_Resting(lit);
    uint8_t *pulse = LitModel_Pulse(lit);
    const u32 brightness = g_gameSettings.lightingGamma;
    const f32 white = brightness >= 255u ? 1.0f : (f32)brightness / 255.0f;
    CVector3 toward = {(f32)(s8)g_sceneLightDirection[0], (f32)(s8)g_sceneLightDirection[1],
                       (f32)(s8)g_sceneLightDirection[2]};
    f32 matrix[16];
    u32 bone = 0;
    Graphu64_NormalizeVec3(&toward.x);
    Graphu64_ConvertMatrixToFloat(matrix, matrices);
    lit->animated = false;
    colors_changed(lit);
    for (u32 v = 0; v < pack->vertex_count; ++v) {
        const u32 slot = pack->lit_slots[v];
        if (slot == PACK_LIT_NONE)
            continue;
        if (skinned && pack->vertex_bones != NULL && pack->vertex_bones[v] != bone) {
            bone = pack->vertex_bones[v];
            Graphu64_ConvertMatrixToFloat(matrix, &matrices[bone]);
        }
        const float *p = pack->vertices[v].position;
        /* The record's normal bytes. The directional light reads their length, the volumes only their direction. */
        CVector3 local = {p[0], p[1], p[2]};
        CVector3 facing = {pack->normals[v][0] * 127.0f, pack->normals[v][1] * 127.0f, pack->normals[v][2] * 127.0f};
        CVector3 position, normal;
        Graphu64_TransformPoint(matrix, &local, &position);
        Graphu64_TransformDirection(matrix, &facing, &normal);
        CVector3 sum = {pack->baked[v][0], pack->baked[v][1], pack->baked[v][2]};
        if (directional != 0) {
            const f32 dot = normal.x * toward.x + normal.y * toward.y + normal.z * toward.z;
            const f32 grey = ((dot < 0.0f ? 0.0f : dot) + k_directionalAmbient) * 255.0f;
            sum.x += grey;
            sum.y += grey;
            sum.z += grey;
        }
        pulse[slot] = volumes_add(lights, lightCount, position, normal, &sum);
        lit->animated = lit->animated || pulse[slot] != 0;
        const f32 channels[3] = {sum.x, sum.y, sum.z};
        for (s32 k = 0; k < 3; ++k) {
            const f32 capped = channels[k] > 255.0f ? 255.0f : channels[k];
            const f32 clamped = capped < 5.0f ? 5.0f : capped;
            const f32 shown = g_gameSettings.flags & (u32)LIT_SETTING_BLACK ? 0.0f : clamped * (1.0f - white) + white * 255.0f;
            colors[slot][k] = channel(shown, 0.0f, 255.0f);
            resting[slot][k] = channel(shown, LIT_RESTING_LOW, LIT_RESTING_HIGH);
        }
    }
}

void Lighting_AnimateModel(LitModel *lit, s32 frame) {
    if (!lit->animated || ((u32)frame & 1u) != 0)
        return;
    uint8_t(*colors)[3] = LitModel_Colors(lit);
    uint8_t(*resting)[3] = LitModel_Resting(lit);
    const uint8_t *pulse = LitModel_Pulse(lit);
    bool changed = false;
    for (u32 i = 0; i < lit->count; ++i) {
        const u32 phase = pulse[i] & (u32)LIT_PULSE_PHASE;
        if (phase == 0)
            continue;
        const u32 damping = (pulse[i] & (u32)LIT_PULSE_LEVEL) >> (u32)LIT_PULSE_LEVEL_SHIFT;
        const s32 offset = shift_down(g_lightAnimationOffsetTable[((u32)frame + (phase >> 2u)) & 0x3Fu], damping);
        for (s32 k = 0; k < 3; ++k) {
            const u8 shown = channel((f32)(resting[i][k] + offset), 0.0f, 255.0f);
            changed = changed || colors[i][k] != shown;
            colors[i][k] = shown;
        }
    }
    if (changed)
        colors_changed(lit);
}

/**
 * Counts the light volumes of the visible world sectors.
 * @return Number of volumes.
 */
static s32 world_volumes(void) {
    s32 total = 0;
    for (s32 i = 0; i < g_world.sectorEntryCount; ++i) {
        const WorldSectorModel *model = g_world.sectors[i].resource;
        total += ((const LightVolumeList *)GetPackSection(model->pack, 2))->count;
    }
    return total;
}

void *Lighting_BuildLitModel(void *modelResource, void *lightResource, void *bounds, void *matrices, s32 skinned,
                             void *wanted) {
    void *lights[LIT_VOLUME_LIMIT];
    s32 lightCount = 0;
    const u32 key = Geometry_ModelBlockKey(modelResource);
    const struct Pack_Model *pack = Geometry_ModelPack(key);
    Lighting_QueryLightVolumes(bounds, lightResource, lights, &lightCount, wanted);
    /* The level's own light shades the model only when vertex lighting is off or no volume lights the world. */
    const s32 volumetric = g_vertexLightingMode != 0;
    s32 directional = 1;
    if (volumetric)
        directional = lightCount == 0 && world_volumes() == 0;
    void **resource =
        (void **)Cache_AllocateResource(0, (s32)LitModel_Bytes(pack->lit_count), 0, s_litVerticesAllocationTag);
    if (resource == NULL)
        G_Fatal("Lighting_BuildLitModel: no cache memory for %u lit vertices of model key %u", pack->lit_count, key);
    LitModel *lit = *resource;
    memset(lit, 0, LitModel_Bytes(pack->lit_count));
    lit->model = key;
    lit->count = pack->lit_count;
    Lighting_LightModel(pack, matrices, skinned, (SceneLightVolume **)lights, volumetric ? lightCount : 0, directional,
                        lit);
    return (void *)resource;
}

LitModel *Lighting_RequestLitModel(s32 *serial, u32 *shown, void **geometry, void *sector, s32 mode, void *owner,
                                   CacheDecodeCallback *decoder) {
    const u32 key = Geometry_ModelBlockKey(*geometry);
    if (Geometry_ModelPack(key)->lit_count == 0)
        return NULL;
    if (*shown != key) {
        if (*shown != 0)
            *serial = (s32)((u32)Statinst_AdvanceResourceKey() << 10u);
        *shown = key;
    }
    CachedResource *resource =
        Cache_RequestPairedResource(0, (s32)((u32)*serial | (u32)g_litGeometryResourceKeyFlags), (CachedResource *)geometry, sector, mode,
                                    owner, (void *)decoder, s_litVerticesAllocationTag, 1);
    if (resource == NULL)
        G_Fatal("Lighting_RequestLitModel: the cache has no room for the light of model key %u", key);
    LitModel *lit = resource->data;
    if (lit->model != key)
        G_Fatal("Lighting_RequestLitModel: serial %d holds the light of model key %u, not %u", *serial, lit->model, key);
    Cache_MarkResourceInUse(0, (struct CacheResourceNode *)resource);
    Lighting_AnimateModel(lit, g_gameLoopFrameCount);
    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
    return lit;
}

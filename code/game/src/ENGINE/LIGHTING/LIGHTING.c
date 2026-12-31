#include <string.h>
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MODEL_TREE_REGION_OPERATIONS.H"
#include "TYPES.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/APPROACHLOCATION.H"
#include "RENDER/GETPACKSECTION.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "stddef.h"
#include "LIGHTING/LIGHTING.H"
#include "ENGINE/LIGHTING/LIGHTING.H"

/* 80275E44_12.CPP */
#define SK_FIELD(base, type, offset) (*(type *)(void *)((u8 *)(base) + (offset)))

extern void Graphu64_IdentityMatrix(void *);
extern void RollMatrix(void *, f32);
extern void Graphu64_ProjectPoint(void *, void *, void *);
extern void Graphu64_ScaleMatrixWorld(void *, f32, f32, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void Graphu64_InvertAffineMatrix(void *, void *);
extern void Region_ComputePointBounds(void *, s32, void *);
static f32 magnitude(f32 value) {
    return (value < 0) ? -value : value;
}

static s32 near_zero(f32 value) {
    return !(magnitude(value) > 0.00999999978f);
}

/* A box of shape 1 takes its rotation as the tilt of an up axis and keeps no rotation of its own. */
static void decode_rotation(u8 *self, u8 *src, CVector3 *rotation) {
    CVector3 angles;
    angles.x = (f32)SK_FIELD(src, s32, 12) * 9.31322575e-09f;
    angles.y = (f32)SK_FIELD(src, s32, 16) * 9.31322575e-09f;
    angles.z = (f32)SK_FIELD(src, s32, 20) * 9.31322575e-09f;
    if (SK_FIELD(self, u8, 187) != 1) {
        *rotation = angles;
        return;
    }
    CVector3 up = {0, -1.0f, 0};
    u8 *matrix = (u8 *)&((SceneLightVolume *)(void *)self)->transform;
    Graphu64_IdentityMatrix(matrix);
    RollMatrix(matrix, angles.x);
    YawMatrix(matrix, angles.y);
    Graphu64_ProjectPoint(matrix, &up, &((SceneLightVolume *)(void *)self)->axis);
    rotation->x = 0;
    rotation->y = 0;
    rotation->z = 0;
}

static CVector3 unit_corner(s32 index) {
    CVector3 corner = {1.0f, 1.0f, 1.0f};
    if (((u32)index & 1U) != 0U) {
        corner.x = -1.0f;
    }
    if (((u32)index & 2U) != 0U) {
        corner.y = -1.0f;
    }
    if (((u32)index & 4U) != 0U) {
        corner.z = -1.0f;
    }
    return corner;
}

static void decode_colour(u8 *self, u8 *src) {
    if (((u32)g_gameSettings.flags & 0x4000U) != 0U) {
        SK_FIELD(self, s32, 8) = 0;
        SK_FIELD(self, s32, 12) = 0;
        SK_FIELD(self, s32, 16) = 0;
        return;
    }
    SK_FIELD(self, f32, 8) = (f32)SK_FIELD(src, u32, 60) * 2.37487257e-06f;
    SK_FIELD(self, f32, 12) = (f32)SK_FIELD(src, u32, 64) * 2.37487257e-06f;
    SK_FIELD(self, f32, 16) = (f32)SK_FIELD(src, u32, 68) * 2.37487257e-06f;
}

void Lighting_DecodeBoxTransform(u8 *self, u8 *src) {
    CVector3 translation;
    CVector3 rotation;
    CVector3 scale;
    CVector3 corners[8];
    u8 *matrix;
    SK_FIELD(self, u8, 187) = SK_FIELD(src, u8, 47);
    translation.x = (f32)SK_FIELD(src, s32, 0) * 2.38418579e-05f;
    translation.y = (f32)SK_FIELD(src, s32, 4) * 2.38418579e-05f;
    translation.z = (f32)SK_FIELD(src, s32, 8) * 2.38418579e-05f;
    decode_rotation(self, src, &rotation);
    SK_FIELD(self, u8, 185) = near_zero(rotation.x) && near_zero(rotation.y) && near_zero(rotation.z);
    scale.x = (f32)SK_FIELD(src, s32, 24) * 2.38418579e-05f;
    scale.y = (f32)SK_FIELD(src, s32, 28) * 2.38418579e-05f;
    scale.z = (f32)SK_FIELD(src, s32, 32) * 2.38418579e-05f;
    SK_FIELD(self, f32, 0) = (f32)SK_FIELD(src, s32, 36) * 2 * 4.65661287e-10f;
    SK_FIELD(self, f32, 4) = (f32)SK_FIELD(src, s32, 40) * 2 * 4.65661287e-10f;
    decode_colour(self, src);
    matrix = (u8 *)&((SceneLightVolume *)(void *)self)->transform;
    SK_FIELD(self, u8, 184) = SK_FIELD(src, u8, 55);
    SK_FIELD(self, u8, 186) = SK_FIELD(src, u8, 59);
    SK_FIELD(self, u8, 189) = SK_FIELD(src, u8, 75);
    Graphu64_IdentityMatrix(matrix);
    Graphu64_ScaleMatrixWorld(matrix, scale.x, scale.y, scale.z);
    RollMatrix(matrix, rotation.z);
    YawMatrix(matrix, rotation.y);
    PitchMatrix(matrix, rotation.x);
    TranslateMatrix(matrix, translation.x, translation.y, translation.z);
    Graphu64_InvertAffineMatrix(&((SceneLightVolume *)(void *)self)->inverse, matrix);
    for (s32 i = 0; i < 8; i++) {
        CVector3 probe = unit_corner(i);
        Graphu64_ProjectPoint(&((SceneLightVolume *)(void *)self)->transform, &probe, &corners[i]);
    }
    Region_ComputePointBounds(&((SceneLightVolume *)(void *)self)->bounds, 8, corners);
}

static s32 axis_in_bounds(f32 value) {
    return g_lightVolumePositiveBound > value && value > g_lightVolumeNegativeBound;
}

/* A volume of no size has no inverse, so its local position is not a number. It must fail every test here:
 * the distance indexes a lookup table. */
static s32 local_in_bounds(const CVector3 *position) {
    return axis_in_bounds(position->x) && axis_in_bounds(position->y) && axis_in_bounds(position->z);
}

static s32 sphere_distance(CVector3 position, f32 *distance) {
    const f32 squared = (position.x * position.x) + (position.y * position.y) + (position.z * position.z);
    if (g_lightVolumePositiveBound < squared) {
        return 0;
    }
    *distance = g_lightVolumeSphereDistanceLookup[(s32)(squared * g_lightVolumeSphereLookupScale)];
    return 1;
}

static s32 cone_distance(CVector3 position, f32 *distance) {
    if (position.x <= 0.0f) {
        return 0;
    }
    const f32 squared = (position.y * position.y) + (position.z * position.z);
    if ((position.x * position.x) < squared) {
        return 0;
    }
    *distance = g_lightVolumeConeDistanceLookup[(s32)(squared * g_lightVolumeConeLookupScale)] / position.x;
    return 1;
}

static f32 box_distance(CVector3 position) {
    const f32 x = position.x < 0.0f ? -position.x : position.x;
    const f32 y = position.y < 0.0f ? -position.y : position.y;
    const f32 z = position.z < 0.0f ? -position.z : position.z;
    f32 distance = z;
    if (!(y <= distance)) {
        distance = y;
    }
    if (!(x <= distance)) {
        distance = x;
    }
    return distance;
}

/* The distance of a local position inside the shape of a volume, or 0 when it lies outside the shape. */
static s32 shape_distance(u8 shape, CVector3 position, f32 *distance) {
    switch (shape) {
    case 0:
        return sphere_distance(position, distance);
    case 2:
        return cone_distance(position, distance);
    case 1:
        *distance = box_distance(position);
        return 1;
    default:
        return 1;
    }
}

s32 Lighting_EvaluateLocalVolume(SceneLightVolume *lightVolume, CVector3 localPosition,
                  CVector3 *vectorComponents, f32 *intensity) {
    f32 volumeDistance = 0.0f;

    if (!local_in_bounds(&localPosition) ||
        !shape_distance(lightVolume->shape, localPosition, &volumeDistance)) {
        vectorComponents->y = 0.0f;
        vectorComponents->z = 0.0f;
        vectorComponents->x = g_lightVolumeDefaultDirectionX;
        *intensity = 0.0f;
        return 0;
    }
    volumeDistance = g_lightVolumeUnitIntensity - volumeDistance;
    const f32 falloff = lightVolume->falloff;
    if (volumeDistance < falloff) {
        volumeDistance /= falloff;
    } else {
        volumeDistance = g_lightVolumeUnitIntensity;
    }
    if (lightVolume->shape == 1) {
        *vectorComponents = lightVolume->axis;
    } else {
        *vectorComponents = localPosition;
    }
    Graphu64_NormalizeVec3(&vectorComponents->x);
    *intensity = volumeDistance;
    return 1;
}

/* 800C9BB0.CPP */
const float g_lightVolumeEvaluationConstantsUsRev1[6] = {
    1.0f, -1.0f, 64.0f, 64.0f, 1.0f, 1.0f,
};

/* 80277444_2.CPP */
extern void Graphu64_TransformDirection(void *matrix, void *inputDirection, void *transformedDirection);

s32 Lighting_EvaluateLightVolume(SceneLightVolume *lightVolume, CVector3 worldPoint, CVector3 surfaceNormal, f32 *lightTransform,
                  CVector3 *lightContribution, f32 *contributionWeight) {
    CVector3 second;
    CVector3 first;
    CVector3 normal;
    f32 amount;
    f32 dot;
    f32 value;
    f32 objectValue;

    if (lightVolume->flagB9 != 0) {
        first.x = worldPoint.x * lightTransform[0];
        first.y = worldPoint.y * lightTransform[5];
        first.z = worldPoint.z * lightTransform[10];
        first.x += lightTransform[12];
        first.y += lightTransform[13];
        first.z += lightTransform[14];
        second.x = surfaceNormal.x * lightTransform[0];
        second.y = surfaceNormal.y * lightTransform[5];
        second.z = surfaceNormal.z * lightTransform[10];
    } else {
        Graphu64_TransformPoint(lightTransform, &worldPoint.x, &first);
        Graphu64_TransformDirection(lightTransform, &surfaceNormal.x, &second);
    }
    Graphu64_NormalizeVec3(&second.x);
    if (Lighting_EvaluateLocalVolume(lightVolume, first, &normal, &amount) == 0) {
        return 0;
    }
    {
        dot = -((normal.x * second.x) + (normal.y * second.y) +
                (normal.z * second.z));
        if (dot < 0.0f) {
            dot = 0.0f;
        }
        objectValue = lightVolume->value;
        value = amount * (objectValue +
                          (dot * (1.0f - objectValue)));
        amount = value;
        if (value <= 0.0f) {
            amount = 0.0f;
        }
        if (lightVolume->flagB8 != 0) {
            amount = -amount;
        }
        if (contributionWeight != 0) {
            *contributionWeight = amount;
        }
        Graphu64_ScaleVector(lightContribution, &lightVolume->direction, amount);
    }
    return 1;
}


typedef struct HitBox {
    u8 pad0[0x60];
    u32 signature[16];
    f32 minX;
    f32 minY;
    f32 minZ;
    f32 maxX;
    f32 maxY;
    f32 maxZ;
    u8 padB8[2];
    u8 flagBA;
    u8 padBB[2];
    u8 flagBD;
    u8 padBE[2];
} HitBox;

typedef struct HitBoxTable {
    s32 reservedWord;
    s32 count;
    HitBox boxes[];
} HitBoxTable;
/* HitBox: 0x60 pad + 16 signature words (0x40) + six f32 bounds (0x18) + 2 + flagBA + 2 + flagBD + 2 = 0xC0 bytes,
 * the 0xC0-byte hit record stride of the pack section. HitBoxTable: two s32 header words, then the records. */
_Static_assert(sizeof(HitBox) == 0xC0, "hit box record");
_Static_assert(sizeof(HitBoxTable) == 8, "hit box table record");

/** The most light volumes one query returns. */
enum { LIGHT_HIT_LIMIT = 64, HIT_SIGNATURE_WORDS = 16 };

/** The volumes a query has accepted, the sum of the signature words of each and whether any has flagBA set. */
typedef struct VolumeHits {
    void **out;
    u32 keys[LIGHT_HIT_LIMIT];
    s32 count;
    s32 flag;
} VolumeHits;

static s32 span_overlaps(f32 queryMin, f32 queryMax, f32 min, f32 max) {
    return queryMax > min && queryMin < max;
}

static s32 hit_box_overlaps(const Bounds *query, const HitBox *box) {
    return span_overlaps(query->minX, query->maxX, box->minX, box->maxX) &&
           span_overlaps(query->minZ, query->maxZ, box->minZ, box->maxZ) &&
           span_overlaps(query->minY, query->maxY, box->minY, box->maxY);
}

/* Accepts one box and returns 1 when no room is left for another. */
static s32 keep_hit(VolumeHits *hits, HitBox *box) {
    hits->out[hits->count++] = box;
    if (box->flagBA != 0) {
        hits->flag = 1;
    }
    return hits->count == LIGHT_HIT_LIMIT;
}

static u32 signature_sum(const HitBox *box) {
    u32 sum = 0;
    for (s32 i = 0; i < HIT_SIGNATURE_WORDS; i++) {
        sum += box->signature[i];
    }
    return sum;
}

static s32 holds_key(const VolumeHits *hits, u32 key) {
    for (s32 i = 0; i < hits->count; i++) {
        if (hits->keys[i] == key) {
            return 1;
        }
    }
    return 0;
}

/* Gathers the overlapping boxes of one sector, dropping those an earlier sector gave when dedupe is set.
 * Returns 1 when the hits are full. */
static s32 gather_sector_hits(VolumeHits *hits, const Bounds *query, const WorldSector *sector, s32 dedupe) {
    HitBoxTable *table = GetPackSection(((void *)(((WorldSectorModel *)(sector->resource))->pack)), 2);
    HitBox *box = table->boxes;
    for (s32 n = table->count - 1; n >= 0; n--, box++) {
        if (!hit_box_overlaps(query, box)) {
            continue;
        }
        const u32 key = signature_sum(box);
        if (dedupe && holds_key(hits, key)) {
            continue;
        }
        hits->keys[hits->count] = key;
        if (keep_hit(hits, box)) {
            return 1;
        }
    }
    return 0;
}

/* Collects the light volumes of the world sectors whose x/z extent overlaps box: the hit boxes in
   pack section 2 of each such sector whose bounds intersect box go to out (at most 64, with
   duplicates across sectors dropped by their summed signature words). Writes their number to
   outCount and returns 1 when any accepted box has flagBA set. */
s32 Lighting_QueryWorldLightVolumes(Bounds *box, void **out, s32 *outCount) {
    /* A query may intersect every world sector; accepted volumes are capped at 64. */
    WorldSector *sectors[WORLD_SECTORS_MAX];
    s32 matches = 0;
    VolumeHits hits = {.out = out};
    Shared_World *world = &g_world;
    for (s32 i = 0; i < world->sectorEntryCount; i++) {
        WorldSector *sector = &world->sectors[i];
        const WorldSectorExtent *extent = ((WorldSectorExtent *)(sector->bounds));
        if (span_overlaps(box->minX, box->maxX, extent->minX, extent->maxX) &&
            span_overlaps(box->minZ, box->maxZ, extent->minZ, extent->maxZ)) {
            sectors[matches++] = sector;
        }
    }
    for (s32 i = 0; i < matches; i++) {
        if (gather_sector_hits(&hits, box, sectors[i], i != 0)) {
            break;
        }
    }
    *outCount = hits.count;
    return hits.flag;
}

/* Filters the 0xC0-byte hit records held in table slot 2 of table: keeps those whose box
   (six floats at record offset 0xA0) intersects the given bounds, and which either have no
   byte set at record offset 0xBD, are paired with wanted, or list the key that
   Statinst_FindPlacedPropIndex(wanted, table) finds inside the id list at slot table-table index of the list
   table in slot 3. Writes the accepted record pointers into out (at most 0x40 of them),
   reports their number through countOut, and returns 1 when any accepted record has its byte at
   record offset 0xBA set. With no table (table null) it defers to Lighting_QueryWorldLightVolumes. */

extern s32 Statinst_FindPlacedPropIndex(void *wanted, void *table);

typedef struct IdList {
    u16 count;
    s16 ids[];
} IdList;
/* IdList: u16 count, ids start at offset 2. */
_Static_assert(sizeof(IdList) == 2, "id list record");
_Static_assert(offsetof(IdList, ids) == 2, "id list record");

/* A listed id carries its key above a multiple of 2000, up to 6000. */
static s32 listed_key(s32 id) {
    if (id >= 6000) {
        return id - 6000;
    }
    if (id >= 4000) {
        return id - 4000;
    }
    if (id >= 2000) {
        return id - 2000;
    }
    return id;
}

/* Whether the id list of one box names the placed prop wanted. */
static s32 id_list_names(void *table, s32 slot, u8 *wanted) {
    s32 *idTable = GetPackSection(table, 3);
    if (*idTable <= 0) {
        return 0;
    }
    const IdList *list = GetPackSection(idTable, slot);
    const s32 key = Statinst_FindPlacedPropIndex(wanted, table);
    for (s32 n = 0; n < list->count; n++) {
        if (listed_key(list->ids[n]) == key) {
            return 1;
        }
    }
    return 0;
}

s32 Lighting_QueryLightVolumes(Bounds *bounds, void *table, void **out, s32 *countOut, u8 *wanted) {
    if (table == NULL) {
        return Lighting_QueryWorldLightVolumes(bounds, out, countOut);
    }
    VolumeHits hits = {.out = out};
    HitBoxTable *boxTable = GetPackSection(table, 2);
    HitBox *box = boxTable->boxes;
    for (s32 idx = boxTable->count - 1; idx >= 0; idx--, box++) {
        if (!hit_box_overlaps(bounds, box)) {
            continue;
        }
        const s32 shown = box->flagBD == 0 || *wanted == 1 || id_list_names(table, idx, wanted);
        if (shown && keep_hit(&hits, box)) {
            break;
        }
    }
    *countOut = hits.count;
    return hits.flag;
}

/* 800C9C0C_2.CPP */
/* ROM-grounded data: src/g_litVerticesText_Lighting.c */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const unsigned char g_litVerticesText[] = {
    0x4C, 0x69, 0x74, 0x20, 0x56, 0x65, 0x72, 0x74, 0x69, 0x63, 0x65, 0x73, 0x00,
    0x83, 0x12, 0x6F,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */

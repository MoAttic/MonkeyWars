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
void Lighting_DecodeBoxTransform(u8 *self, u8 *src) {
    CVector3 translation;
    CVector3 rotation;
    CVector3 scale;
    CVector3 corners[8];
    CVector3 up;
    CVector3 tilt;
    CVector3 probe;
    u8 *matrix;
    s32 inside;
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    SK_FIELD(self, u8, 187) = SK_FIELD(src, u8, 47);
    translation.x = (f32)SK_FIELD(src, s32, 0) * 2.38418579e-05f;
    translation.y = (f32)SK_FIELD(src, s32, 4) * 2.38418579e-05f;
    translation.z = (f32)SK_FIELD(src, s32, 8) * 2.38418579e-05f;
    if (SK_FIELD(self, u8, 187) != 1) {
        rotation.x = (f32)SK_FIELD(src, s32, 12) * 9.31322575e-09f;
        rotation.y = (f32)SK_FIELD(src, s32, 16) * 9.31322575e-09f;
        rotation.z = (f32)SK_FIELD(src, s32, 20) * 9.31322575e-09f;
    } else {
        up.x = 0;
        up.y = (-1.0f);
        up.z = 0;
        tilt.x = (f32)SK_FIELD(src, s32, 12) * 9.31322575e-09f;
        tilt.y = (f32)SK_FIELD(src, s32, 16) * 9.31322575e-09f;
        tilt.z = (f32)SK_FIELD(src, s32, 20) * 9.31322575e-09f;
        matrix = (u8 *)&((SceneLightVolume *)(void *)self)->transform;
        Graphu64_IdentityMatrix(matrix);
        RollMatrix(matrix, tilt.x);
        YawMatrix(matrix, tilt.y);
        Graphu64_ProjectPoint(matrix, &up, &((SceneLightVolume *)(void *)self)->axis);
        rotation.x = 0;
        rotation.y = 0;
        rotation.z = 0;
    }
    inside = 1;
    if (((rotation.x < 0) ? -rotation.x : rotation.x) > 0.00999999978f) {
        inside = 0;
    }
    if (((rotation.y < 0) ? -rotation.y : rotation.y) > 0.00999999978f) {
        inside = 0;
    }
    if (((rotation.z < 0) ? -rotation.z : rotation.z) > 0.00999999978f) {
        inside = 0;
    }
    SK_FIELD(self, u8, 185) = 0;
    if (inside != 0) {
        SK_FIELD(self, u8, 185) = 1;
    }
    scale.x = (f32)SK_FIELD(src, s32, 24) * 2.38418579e-05f;
    scale.y = (f32)SK_FIELD(src, s32, 28) * 2.38418579e-05f;
    scale.z = (f32)SK_FIELD(src, s32, 32) * 2.38418579e-05f;
    SK_FIELD(self, f32, 0) = (f32)SK_FIELD(src, s32, 36) * 2 * 4.65661287e-10f;
    SK_FIELD(self, f32, 4) = (f32)SK_FIELD(src, s32, 40) * 2 * 4.65661287e-10f;
    if (((u32)g_gameSettings.flags & 0x4000U) != 0U) {
        SK_FIELD(self, s32, 8) = 0;
        SK_FIELD(self, s32, 12) = 0;
        SK_FIELD(self, s32, 16) = 0;
    } else {
        SK_FIELD(self, f32, 8) = (f32)SK_FIELD(src, u32, 60) * 2.37487257e-06f;
        SK_FIELD(self, f32, 12) = (f32)SK_FIELD(src, u32, 64) * 2.37487257e-06f;
        SK_FIELD(self, f32, 16) = (f32)SK_FIELD(src, u32, 68) * 2.37487257e-06f;
    }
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
    for (i = 0; i < 8; i++) {
        x = 1.0f;
        y = 1.0f;
        z = 1.0f;
        if (((u32)i & 1U) != 0U) {
            x = -1.0f;
        }
        if (((u32)i & 2U) != 0U) {
            y = -1.0f;
        }
        if (((u32)i & 4U) != 0U) {
            z = -1.0f;
        }
        probe.x = x;
        probe.y = y;
        probe.z = z;
        Graphu64_ProjectPoint(&((SceneLightVolume *)(void *)self)->transform, &probe, &corners[i]);
    }
    Region_ComputePointBounds(&((SceneLightVolume *)(void *)self)->bounds, 8, corners);
}

s32 Lighting_EvaluateLocalVolume(SceneLightVolume *lightVolume, CVector3 localPosition,
                  CVector3 *vectorComponents, f32 *intensity) {
    f32 falloff;
    f32 absoluteY;
    f32 absoluteZ;
    f32 volumeDistance;
    f32 localX;
    u8 shapeValue;

    localX = localPosition.x;
    volumeDistance = 0.0f;
    /* A volume of no size has no inverse, so its local position is not a number. It must fail every test here:
     * the distance indexes a lookup table. */
    if (g_lightVolumePositiveBound > localX && localX > g_lightVolumeNegativeBound &&
        g_lightVolumePositiveBound > localPosition.y && localPosition.y > g_lightVolumeNegativeBound &&
        g_lightVolumePositiveBound > localPosition.z && localPosition.z > g_lightVolumeNegativeBound) {
        shapeValue = lightVolume->shape;
        switch (shapeValue) {
        case 0:
            volumeDistance = (localX * localX) + (localPosition.y * localPosition.y) +
                      (localPosition.z * localPosition.z);
            if (!(g_lightVolumePositiveBound < volumeDistance)) {
                volumeDistance = g_lightVolumeSphereDistanceLookup[(s32)(volumeDistance * g_lightVolumeSphereLookupScale)];
                goto shared;
            }
            goto fail;
        case 2:
            if (!(localX <= 0.0f)) {
                volumeDistance = (localPosition.y * localPosition.y) +
                          (localPosition.z * localPosition.z);
                if (!((localX * localX) < volumeDistance)) {
                    volumeDistance = g_lightVolumeConeDistanceLookup[(s32)(volumeDistance * g_lightVolumeConeLookupScale)];
                    volumeDistance /= localX;
                    goto shared;
                }
            }
            goto fail;
        case 1:
            if (localX < 0.0f) {
                localX = -localX;
            }
            absoluteY = localPosition.y;
            localPosition.x = localX;
            if (absoluteY < 0.0f) {
                absoluteY = -absoluteY;
            }
            absoluteZ = localPosition.z;
            localPosition.y = absoluteY;
            if (absoluteZ < 0.0f) {
                absoluteZ = -absoluteZ;
            }
            localPosition.z = absoluteZ;
            volumeDistance = absoluteZ;
            if (!(absoluteY <= volumeDistance)) {
                volumeDistance = absoluteY;
            }
            if (!(localX <= volumeDistance)) {
                volumeDistance = localX;
            }
            goto shared;
        default:
            goto shared;
        }
shared:
        volumeDistance = g_lightVolumeUnitIntensity - volumeDistance;
        falloff = lightVolume->falloff;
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
    } else {
fail:
        vectorComponents->y = 0.0f;
        vectorComponents->z = 0.0f;
        vectorComponents->x = g_lightVolumeDefaultDirectionX;
        *intensity = 0.0f;
        return 0;
    }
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

/* Collects the light volumes of the world sectors whose x/z extent overlaps box: the hit boxes in
   pack section 2 of each such sector whose bounds intersect box go to out (at most 64, with
   duplicates across sectors dropped by their summed signature words). Writes their number to
   outCount and returns 1 when any accepted box has flagBA set. */
s32 Lighting_QueryWorldLightVolumes(Bounds *box, void **out, s32 *outCount) {
    u32 keys[64];
    /* A query may intersect every world sector; accepted volumes are capped at 64. */
    WorldSector *sectors[WORLD_SECTORS_MAX];
    s32 flag;
    s32 matches;
    s32 count;
    s32 i;
    s32 n;
    s32 j;
    u32 sum;
    s32 dup;
    WorldSector *sector;
    HitBoxTable *table;
    HitBox *entry;
    WorldSectorExtent *extent;
    Shared_World *world = &g_world;
    count = 0;
    matches = 0;
    flag = 0;
    for (i = 0; i < world->sectorEntryCount; i++) {
        sector = &world->sectors[i];
        extent = ((WorldSectorExtent *)(sector->bounds));
#line 468
        if (extent->maxX > box->minX && extent->minX < box->maxX && extent->maxZ > box->minZ && extent->minZ < box->maxZ) {
            sectors[matches++] = sector;
        }
    }
    if (matches == 1) {
        sector = sectors[0];
        table = GetPackSection(((void *)(((WorldSectorModel *)(sector->resource))->pack)), 2);
#line 475
        n = table->count;
        n--;
        entry = table->boxes;
        for (; n >= 0; n--) {
            if (box->maxX > entry->minX && box->minX < entry->maxX &&
                box->maxZ > entry->minZ && box->minZ < entry->maxZ &&
                box->maxY > entry->minY && box->minY < entry->maxY) {
                out[count++] = entry;
                if (entry->flagBA != 0) {
                    flag = 1;
                }
                if (count == 64) {
                    break;
                }
            }
            entry++;
        }
    } else if (matches < 2) {
        *outCount = count;
        return flag;
    } else {
        for (i = 0; i < matches; i++) {
            sector = sectors[i];
            table = GetPackSection(((void *)(((WorldSectorModel *)(sector->resource))->pack)), 2);
#line 499
            n = table->count;
            n--;
            entry = table->boxes;
            for (; n >= 0; n--) {
                if (box->maxX > entry->minX && box->minX < entry->maxX &&
                    box->maxZ > entry->minZ && box->minZ < entry->maxZ &&
                    box->maxY > entry->minY && box->minY < entry->maxY) {
                    u32 *signature = entry->signature;
                    sum = 0;
                    for (j = 0; j < 16; j++) {
                        sum += signature[j];
                    }
                    dup = 0;
                    if (i != 0) {
                        for (j = 0; j < count; j++) {
                            if (keys[j] == sum) {
                                dup = 1;
                                break;
                            }
                        }
                    }
                    if (dup == 0) {
                        out[count] = entry;
                        keys[count] = sum;
                        count++;
                        if (entry->flagBA != 0) {
                            flag = 1;
                        }
                        if (count == 64) {
                            *outCount = count;
                            return flag;
                        }
                    }
                }
                entry++;
            }
        }
    }
    *outCount = count;
    return flag;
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

s32 Lighting_QueryLightVolumes(Bounds *bounds, void *table, void **out, s32 *countOut, u8 *wanted) {
    s32 foundCount;
    s32 result;
    s32 idx;
    s32 found;
    s32 n;
    s32 *idTable;
    s32 key;
    s32 id;
    s16 *ids;
    s32 len;
    IdList *list;
    HitBoxTable *boxTable;
    HitBox *box;

    foundCount = 0;
    result = 0;
    if (table == NULL) {
        return Lighting_QueryWorldLightVolumes(bounds, out, countOut);
    }
    boxTable = GetPackSection(table, 2);
    idx = boxTable->count;
    idx--;
    box = boxTable->boxes;
    for (; idx >= 0; idx--) {
        if (bounds->maxX > box->minX && bounds->minX < box->maxX
            && bounds->maxZ > box->minZ && bounds->minZ < box->maxZ
            && bounds->maxY > box->minY && bounds->minY < box->maxY) {
            if (box->flagBD != 0) {
                found = 0;
                if (*wanted == 1) {
                    found = 1;
                } else {
                    idTable = GetPackSection(table, 3);
                    if (*idTable > 0) {
                        list = GetPackSection(idTable, idx);
                        ids = (s16 *)list;
                        len = list->count;
                        ids++;
                        key = Statinst_FindPlacedPropIndex(wanted, table);
                        for (n = 0; n < len; n++) {
                            id = *ids;
                            if (id >= 6000) {
                                id -= 6000;
                            } else if (id >= 4000) {
                                id -= 4000;
                            } else if (id >= 2000) {
                                id -= 2000;
                            }
                            if (id == key) {
                                found = 1;
                                break;
                            }
                            ids++;
                        }
                    }
                }
            } else {
                found = 1;
            }
            if (found != 0) {
                out[foundCount] = box;
                foundCount++;
                if (box->flagBA != 0) {
                    result = 1;
                }
                if (foundCount == 64) {
                    break;
                }
            }
        }
        box++;
    }
    *countOut = foundCount;
    return result;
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

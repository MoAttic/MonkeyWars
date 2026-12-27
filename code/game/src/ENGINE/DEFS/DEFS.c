#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "SYSTEM/DEFS.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/VECTOR4F.H"

#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "PORT/GAME_FAIL.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"

/* 80265370.CPP */
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
/* The R_WorldLightKind of a pool light descriptor (PLAYER_UPDATEPLAYEREFFECTLIGHTS.c). */
extern s32 Player_EffectLightKind(const void *pattern);
/* Adds the lava lights of a camera (SCENE_DRAWTRANSPARENTOBJECTS.c). */
extern void Scene_NativeLavaLights(f32 x, f32 y, f32 z);
/* Adds the lights of the props nearest a camera (SCENE_DRAWTRANSPARENTOBJECTS.c). */
extern void Scene_NativePropLights(f32 x, f32 y, f32 z);
#line 14



/* Update the active view lights and advance its eight slots. */

extern s32 g_pointLightBufferOffset;

extern UnitLight g_pointLightBuffer[];

#include "COMMON/WORLD.H"
extern void *Gdynlight_GetFirstLight(void *intrusiveList);

extern void *Gdynlight_GetNextLight(void *unused0, void *rangeNode);

/** Total memory the game sees, the expanded size every native run has. */
enum { DEFS_MEMORY_BYTES = 0x800000 };

/**
 * Reports the memory size of the run.
 * @return The memory size in bytes.
 */
u32 Defs_GetMemorySize(void) {
    return DEFS_MEMORY_BYTES;
}

void Defs_MoveMemory(u8 *split, u8 *source, s32 byteCount) {
    u8 *destinationCursor;
    u8 *sourceCursor;
    s32 lastByteOffset;

    if (byteCount != 0) {
        destinationCursor = split;
        if (((((uintptr_t)(source)) | ((uintptr_t)(split)) | (uintptr_t)byteCount) & 3U) != 0U) {
#line 77
            sourceCursor = source;
            if (split < source) {
                do {
                    *destinationCursor = *sourceCursor;
                    sourceCursor++;
                    byteCount--;
                    destinationCursor++;
                } while (byteCount != 0);
            } else {
                lastByteOffset = byteCount - 1;
                destinationCursor = split + lastByteOffset;
                sourceCursor = source + lastByteOffset;
                do {
                    *destinationCursor = *sourceCursor;
                    sourceCursor--;
                    byteCount--;
                    destinationCursor--;
                } while (byteCount != 0);
            }
        } else {
            if (split < source) {
                byteCount /= 4;
                do {
                    *(u32 *)split = *(u32 *)source;
                    source += 4;
                    byteCount--;
                    split += 4;
                } while (byteCount != 0);
            } else {
                byteCount /= 4;
                split += (byteCount * 4) - 4;
                source += (byteCount * 4) - 4;
                do {
                    *(u32 *)split = *(u32 *)source;
                    source -= 4;
                    byteCount--;
                    split -= 4;
                } while (byteCount != 0);
            }
        }
    }
}

s32 Defs_CompareMemory(u8 *leftBytes, u8 *rightBytes, s32 byteCount) {
    if (byteCount <= 0) {
        return 0;
    }
    const int order = memcmp(leftBytes, rightBytes, (size_t)byteCount);
    return (order > 0) - (order < 0);
}

s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value) {
    u32 middleIndex;
    u32 lowerIndex;

    if (entryCount > 0) {
        entryCount--;
        lowerIndex = 0;
        if (entryCount != 0) {
            do {
                middleIndex = (lowerIndex + (u32)entryCount) >> 1U;
                if ((u32)*((s32 *)entries + middleIndex) < (u32)value) {
                    lowerIndex = middleIndex + 1;
                } else {
                    entryCount = (s32)middleIndex;
                }
            } while (lowerIndex < (u32)entryCount);
        }
        if (*((s32 *)entries + lowerIndex) == value) {
            return (s32)lowerIndex;
        }
        return -1;
    }
    return -1;
}

s32 Defs_FindSortedGroupRange(u32 *keys, s32 entryCount, u32 group, s32 *firstOut, s32 *last) {
    u32 middleIndex;
    u32 lowerIndex;
    s32 upperIndex;
    s32 found;

    if (entryCount > 0) {
        upperIndex = entryCount - 1;
        lowerIndex = 0;
        if (upperIndex != 0) {
            do {
                middleIndex = (lowerIndex + (u32)upperIndex) >> 1U;
                if (keys[middleIndex] < group) {
                    lowerIndex = middleIndex + 1;
                } else {
                    upperIndex = (s32)middleIndex;
                }
            } while (lowerIndex < (u32)upperIndex);
        }
        if (keys[lowerIndex] == group) {
            found = (s32)lowerIndex;
        } else {
            found = -1;
        }
    } else {
        found = -1;
    }

    if (found == -1) {
        return 0;
    }

    upperIndex = found - 1;
    while ((upperIndex != -1) && (keys[upperIndex] == group)) {
        upperIndex--;
    }
    *firstOut = upperIndex + 1;

    found++;
    while ((found < entryCount) && (keys[found] == group)) {
        found++;
    }
    *last = found - 1;
    return 1;
}

int Defs_GetBitArrayByteCount(int bitCount) {
    return bitCount <= 0 ? 0 : (bitCount - 1) / 8 + 1;
}

/* The mask of a bit inside its byte. */
static u8 bit_mask(s32 index) {
    return (u8)(1U << ((u32)index & 7U));
}

/* The byte that holds a bit that is about to change. A negative index names a byte before the array. */
static u8 *writable_bit_byte(u8 *bitArray, s32 index) {
    if (index < 0) {
        G_Fatal("bit %d lies before its bit array", (int)index);
    }
    return bitArray + index / 8;
}

s32 Defs_TestBit(void *bitArray, s32 index) {
    /* A lookup that found no row asks for bit -1, which is never set. */
    if (index < 0) {
        return 0;
    }
    return ((u32)((const u8 *)bitArray)[index / 8] & bit_mask(index)) != 0U;
}

void Defs_SetBitValue(u8 *bitArray, s32 index, s32 found) {
    u8 *const byte = writable_bit_byte(bitArray, index);
    if (found != 0) {
        *byte |= bit_mask(index);
        return;
    }
    *byte &= (u8)~bit_mask(index);
}

void Defs_ToggleBit(u8 *bitArrayAddress, s32 index) {
    *writable_bit_byte(bitArrayAddress, index) ^= bit_mask(index);
}

f32 Defs_CosineEase(f32 fraction)
{
  /* A fraction that is no number starts the ease. */
  f32 clampedFraction = fraction > 0.0f ? fraction : 0.0f;
  if (g_cosineEaseUpperBound < clampedFraction)
  {
    clampedFraction = g_cosineEaseUpperBound;
  }
  return (g_cosineEaseOutputConstants[0] - cosf(clampedFraction * g_cosineEaseAngleScale)) * (g_cosineEaseOutputConstants[1]);
}

void Defs_NoOperation(void) {
}

/** Most bytes one formatted menu value takes, terminator included. */
enum { DEFS_FORMAT_BYTES = 32 };

/** Formats one value into buffer. */
void Defs_FormatIntegerValue(char *buffer, const char *format, s32 value) {
    (void)snprintf(buffer, DEFS_FORMAT_BYTES, format, value);
}
/** Formats one value into buffer. */
void Defs_FormatSingleInteger(char *buffer, const char *format, s32 value) {
    (void)snprintf(buffer, DEFS_FORMAT_BYTES, format, value);
}
/** Formats three values into buffer. */
void Defs_FormatThreeIntegers(char *buffer, const char *format, s32 a, s32 b, s32 c) {
    (void)snprintf(buffer, DEFS_FORMAT_BYTES, format, a, b, c);
}
/** Formats four values into buffer. */
void Defs_FormatFourIntegers(char *buffer, const char *format, s32 a, s32 b, s32 c, s32 d) {
    (void)snprintf(buffer, DEFS_FORMAT_BYTES, format, a, b, c, d);
}

/**
 * Gives the resource address of the root world data, the only word the game reads from the old header table.
 * The root world sections come from the pack, so the word at byte 24 is the address of the first root section.
 * @param byteOffset Byte offset into the table, which must be 24.
 * @return The resource address of the root world data. Any other offset stops the run.
 */
s32 Defs_ReadResourceWord(s32 byteOffset) {
    if (byteOffset != 24) {
        G_Fatal("the resource word at byte %d has no pack source, only byte 24 does", (int)byteOffset);
    }
    return Cache_SectionKey(Cache_RootSections(), 0);
}

/* The slots of g_pointLightBuffer. Each view fills eight of them. */
enum { DEFS_POINT_LIGHT_SLOTS = 64, DEFS_VIEW_LIGHTS = 8 };

/* A view space coordinate as the halfword of a light: held at the ends of its range, zero for no number. */
static s16 light_coordinate(f32 value) {
    if (!(value > (f32)INT16_MIN)) {
        return value != value ? 0 : INT16_MIN;
    }
    return value < (f32)INT16_MAX ? (s16)value : INT16_MAX;
}

/* A faded colour channel as its byte, held in 0 to 255. */
static u8 light_channel(f32 value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    return value < 255.0f ? (u8)value : 255;
}

void Defs_SetupPointLights(char *view) {
    struct CDLight_t *node;
    LightData *data;
    f32 position[4];
    f32 out[4];
    s32 i;

    {
        const GameplayCamera *cam = (const GameplayCamera *)view;
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){cam->position.x, cam->position.y, cam->position.z}, (const float[3]){-cam->worldToView[2], -cam->worldToView[6], -cam->worldToView[10]});
        /* The red glow of the lava nearest this camera (SCENE_DRAWTRANSPARENTOBJECTS.c, r_lava_lights.h). */
        Scene_NativeLavaLights(cam->position.x, cam->position.y, cam->position.z);
        /* The platforms of Monkey Tag and the teleporters (r_prop_lights.h). */
        Scene_NativePropLights(cam->position.x, cam->position.y, cam->position.z);
    }
    node = ((struct CDLight_t *)(Gdynlight_GetFirstLight(&g_world.resources.dynamicLightPool)));
#line 400
    if (node == 0) {
        g_pointLightBufferOffset += 8;
        return;
    }
    if (g_pointLightBufferOffset < 0 || g_pointLightBufferOffset > DEFS_POINT_LIGHT_SLOTS - DEFS_VIEW_LIGHTS) {
        G_Fatal("Defs_SetupPointLights: the view starts at light slot %d of %d", (int)g_pointLightBufferOffset,
                (int)DEFS_POINT_LIGHT_SLOTS);
    }
    for (i = 0; i < 8; i++) {
        if (node != 0 && node->m_bEnabled != 0) {
            data = ((LightData *)(node->m_pROMLight));
#line 410
            position[0] = node->x;
            position[1] = node->y;
            position[2] = node->z;
            Graphu64_TransformPoint((char *)&((GameplayCamera *)view)->worldToView, position, out);
            g_pointLightBuffer[i + g_pointLightBufferOffset].dir[0] = light_coordinate(-out[0]);
            g_pointLightBuffer[i + g_pointLightBufferOffset].dir[1] = light_coordinate(out[1]);
            g_pointLightBuffer[i + g_pointLightBufferOffset].dir[2] = light_coordinate(-out[2]);
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[3] = light_channel((f32)data->color[3] * node->m_ColorFade);
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[2] = light_channel((f32)data->color[0] * node->m_ColorFade);
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[1] = light_channel((f32)data->color[1] * node->m_ColorFade);
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[0] = light_channel((f32)data->color[2] * node->m_ColorFade);
            g_pointLightBuffer[i + g_pointLightBufferOffset].falloff = (s16)data->falloff;
            g_pointLightBuffer[i + g_pointLightBufferOffset].near = data->near;
            g_pointLightBuffer[i + g_pointLightBufferOffset].range = 32640;
            {
                /* The sphere that holds the light's own reach: Gdynlight_AccumulateLightDirections lights an actor
                 * whose summed axis distance is under the falloff, a diamond inside the sphere of that radius. The
                 * colour and intensity are the node's own. The descriptor the node was allocated with names its
                 * kind, which sets only the curve, wrap and gleam. The node's guest word is the handle a particle
                 * that owns this light holds, so that particle can replace it with its own profile. */
                const unsigned kind = (unsigned)Player_EffectLightKind(data);
                const f32 shown[3] = {(f32)data->color[0] * (1.0f / 255.0f), (f32)data->color[1] * (1.0f / 255.0f),
                                      (f32)data->color[2] * (1.0f / 255.0f)};
                if (kind == R_WORLD_LIGHT_PLAYER_RANGE) {
                    /* The flashlight that a player carries. */
                    f32 color[3];
                    R_ShotLinear(shown, color);
                    R_LightsAddShot((uintptr_t)node, 0u, position, R_ShotCarriedLamp(), color, 1.0f);
                } else if (kind != R_WORLD_LIGHT_PLAYER_MODE) {
                    /* The mark of a mode lights nothing. */
                    const R_WorldLightProfile *shape = R_WorldLightProfileFor(kind);
                    R_LightsAddWorld((uintptr_t)node, position[0], position[1], position[2], (f32)data->falloff, shown[0],
                                     shown[1], shown[2], node->m_ColorFade, shape->falloff, shape->wrap, shape->spec_scale,
                                     shape->flags);
                }
            }
        } else {
            g_pointLightBuffer[i + g_pointLightBufferOffset].falloff = -0x8000;
        }
        if (node != 0) {
            node = ((struct CDLight_t *)(Gdynlight_GetNextLight(&g_world.resources.dynamicLightPool, node)));
#line 430
        }
    }
    g_pointLightBufferOffset += 8;
}

/* g_DefsEncodedWords_Defs.CPP */
/* ROM-grounded data: rodata/unresolved/800C9498 */
float g_DefsEncodedWords[2] = {
    7.5f, 34.0f,
};

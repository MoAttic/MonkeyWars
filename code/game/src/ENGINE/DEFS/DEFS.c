#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <link.h>
#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "SYSTEM/DEFS.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/VECTOR4F.H"

#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"

/* 80265370.CPP */
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
/* The R_WorldLightKind of a pool light descriptor (PLAYER_UPDATEPLAYEREFFECTLIGHTS.c). */
extern s32 Player_EffectLightKind(const void *pattern);
/* Adds the lava lights of a camera (SCENE_DRAWTRANSPARENTOBJECTS.c). */
extern void Scene_NativeLavaLights(f32 x, f32 y, f32 z);
#line 14
extern u32 osMemSize;
extern u32 Pack_CartAudioTable(u32 compiled);

/* Returns whether an address lies in either of two resident memory ranges. */
extern char g_graphicsTaskYieldBuffer;
extern unsigned char g_runtimeHeapStart[];
extern char g_menuResidentRegionStart;
extern char g_menuResidentRegionEnd;

/* Returns the s32 at a byte offset into a resource loaded from the cartridge, then releases it.
   The resource's ROM address is each cartridge's own, because the data before it differs in size. */
extern char g_resourceWordRequestLabel;

extern void Cache_UnlockResource(void *, void *);

/* Update the active view lights and advance its eight slots. */

extern s32 g_pointLightBufferOffset;

extern UnitLight g_pointLightBuffer[];

extern char g_dynamicLightPool;

extern int Gdynlight_GetFirstLight(void *intrusiveList);

extern int Gdynlight_GetNextLight(void *unused0, void *rangeNode);

u32 Defs_GetMemorySize(void) {
    if (osMemSize > 8388607U) {
        return 0x700000;
    }
    return osMemSize;
}

void Defs_MoveMemory(u8 *split, u8 *source, s32 byteCount) {
    u8 *destinationCursor;
    u8 *sourceCursor;
    s32 lastByteOffset;

    if (byteCount != 0) {
        destinationCursor = split;
        if ((((u32)(source)) | ((u32)(split)) | byteCount) & 3) {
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
                byteCount >>= 2;
                do {
                    *(u32 *)split = *(u32 *)source;
                    source += 4;
                    byteCount--;
                    split += 4;
                } while (byteCount != 0);
            } else {
                byteCount >>= 2;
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
    u8 *end = leftBytes + byteCount;

    if (byteCount >= 4 && !(((u32)(leftBytes)) & 3) && !(((u32)(rightBytes)) & 3)) {
#line 124
        end -= 4;
        if (end < leftBytes) {
            end += 4;
            goto byte_loop;
        }
word_loop:
        if (*(u32 *)leftBytes != *(u32 *)rightBytes) {
            goto word_mismatch;
        }
        leftBytes += 4;
        goto word_continue;
word_mismatch:
        leftBytes -= 4;
        rightBytes -= 4;
        goto word_done;
word_continue:
        rightBytes += 4;
        if (leftBytes <= end) {
            goto word_loop;
        }
word_done:
        end += 4;
    }

byte_loop:
    while (leftBytes < end) {
        u8 left = *leftBytes;
        u8 right = *rightBytes;

        if (left != right) {
            if (left < right) {
                return -1;
            }
            return 1;
        }
        leftBytes++;
        rightBytes++;
    }
    return 0;
}

s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value) {
    u32 middleIndex;
    u32 lowerIndex;

    if (entryCount != 0) {
        entryCount--;
        lowerIndex = 0;
        if (entryCount != 0) {
            do {
                middleIndex = (u32)(lowerIndex + entryCount) >> 1;
                if ((u32)*((s32 *)entries + middleIndex) < (u32)value) {
                    lowerIndex = middleIndex + 1;
                } else {
                    entryCount = middleIndex;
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

    if (entryCount != 0) {
        upperIndex = entryCount - 1;
        lowerIndex = 0;
        if (upperIndex != 0) {
            do {
                middleIndex = (u32)(lowerIndex + upperIndex) >> 1;
                if (keys[middleIndex] < group) {
                    lowerIndex = middleIndex + 1;
                } else {
                    upperIndex = middleIndex;
                }
            } while (lowerIndex < (u32)upperIndex);
        }
        if (keys[lowerIndex] == group) {
            found = lowerIndex;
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
    int result = bitCount + 7;
    if (result < 0) {
        result = bitCount + 14;
    }
    return result >> 3;
}

s32 Defs_TestBit(void *bitArray, s32 index)
{
  s32 byteIndex;
  s32 bitIndex;
  s32 roundedBitIndex;
  u8 *byteAddress;
  int bitMask;
  roundedBitIndex = index;
  bitIndex = roundedBitIndex;
  if (bitIndex < 0)
  {
    roundedBitIndex = bitIndex + 7;
  }
  byteIndex = roundedBitIndex >> 3;
  bitMask = 1 << (bitIndex - (byteIndex * 8));
  byteAddress = (u8 *)bitArray + byteIndex;
  return (*byteAddress & bitMask) != 0;
}

void Defs_SetBitValue(u8 *bitArray, s32 index, s32 found) {
    s32 byteIdx;
    s32 mask;

    byteIdx = index / 8;
    mask = 1 << (index % 8);
    if (found != 0) {
        bitArray[byteIdx] |= mask;
        return;
    }
    bitArray[byteIdx] &= ~mask;
}

void Defs_ToggleBit(s32 bitArrayAddress, s32 index)
{
  s32 byteIndex;
  s32 bitIndex;
  s32 roundedBitIndex;
  u8 *byteAddress;
  int bitMask;
  roundedBitIndex = index;
  bitIndex = roundedBitIndex;
  if (bitIndex < 0)
  {
    roundedBitIndex = bitIndex + 7;
  }
  byteIndex = roundedBitIndex >> 3;
  bitMask = 1 << (bitIndex - (byteIndex * 8));
  byteAddress = ((u8 *)(bitArrayAddress + byteIndex));
#line 292
  *byteAddress ^= bitMask;
}

f32 Defs_CosineEase(f32 fraction)
{
  f32 clampBound;
  f32 clampedFraction;
  clampedFraction = fraction;
  if (clampedFraction < 0.0f)
  {
    clampBound = 0.0f;
    clampedFraction = clampBound;
  }
  else
  {
    clampBound = g_cosineEaseUpperBound;
    if (clampBound < clampedFraction)
    {
      clampedFraction = clampBound;
    }
  }
  return (g_cosineEaseOutputConstants[0] - R_Cosf(clampedFraction * g_cosineEaseAngleScale)) * (g_cosineEaseOutputConstants[1]);
}

/** Return whether an address lies within one of three recognized ranges. */
static int segment_flags(struct dl_phdr_info *image, size_t size, void *value) {
    uintptr_t address = *(uintptr_t *)value;
    int i;
    (void)size;
    for (i = 0; i < image->dlpi_phnum; ++i) {
        const ElfW(Phdr) *segment = &image->dlpi_phdr[i];
        uintptr_t start = image->dlpi_addr + segment->p_vaddr;
        if (segment->p_type == PT_LOAD && address >= start && address - start < segment->p_memsz)
            return segment->p_flags;
    }
    return 0;
}

int Defs_IsAddressInStaticRanges(uintptr_t address) {
    int flags = dl_iterate_phdr(segment_flags, &address);
    return (flags & (PF_R | PF_X)) == PF_R;
}

int Defs_IsAddressInBufferRanges(const void *pointer) {
    const uintptr_t address = (uintptr_t)pointer;
    if (address >= (uintptr_t)&g_graphicsTaskYieldBuffer && address < (uintptr_t)g_runtimeHeapStart) return 1;
    if (address >= (uintptr_t)&g_menuResidentRegionStart && address < (uintptr_t)&g_menuResidentRegionEnd) return 1;
    return 0;
}

int Defs_IsAddressInCodeRanges(uintptr_t address) {
    return (dl_iterate_phdr(segment_flags, &address) & PF_X) != 0;
}

void Defs_NoOperation(void) {
}

/** Formats one value into buffer. */
void Defs_FormatIntegerValue(char *buffer, const char *format, s32 value) {
    native_sprintf(buffer, format, value);
}
/** Formats one value into buffer. */
void Defs_FormatSingleInteger(char *buffer, const char *format, s32 value) {
    native_sprintf(buffer, format, value);
}
/** Formats three values into buffer. */
void Defs_FormatThreeIntegers(char *buffer, const char *format, s32 a, s32 b, s32 c) {
    native_sprintf(buffer, format, a, b, c);
}
/** Formats four values into buffer. */
void Defs_FormatFourIntegers(char *buffer, const char *format, s32 a, s32 b, s32 c, s32 d) {
    native_sprintf(buffer, format, a, b, c, d);
}

s32 Defs_ReadResourceWord(s32 byteOffset) {
    void **resource;
    s32 result;

#if defined(VERSION_DE)
    u32 table = 0x28BB00;
#elif defined(VERSION_EU_X)
    u32 table = 0x290384;
#else
    u32 table = 0x28B244;
#endif
    table = Pack_CartAudioTable(table);
    resource = Cache_RequestResource(0, table, table, 32, 16, 0, 0, &g_resourceWordRequestLabel, 1);
    result = *(s32 *)(((char *)(*(void **)resource)) + byteOffset);
#line 390
    Cache_UnlockResource(0, resource);
    return result;
}

void Defs_SetupPointLights(char *view) {
    LightNode *node;
    LightData *data;
    f32 position[4];
    f32 out[4];
    s32 i;
    s32 x;

    {
        const GameplayCamera *cam = (const GameplayCamera *)view;
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){cam->position.x, cam->position.y, cam->position.z}, (const float[3]){-cam->worldToView[2], -cam->worldToView[6], -cam->worldToView[10]});
        /* The red glow of the lava nearest this camera (SCENE_DRAWTRANSPARENTOBJECTS.c, r_lava_lights.h). */
        Scene_NativeLavaLights(cam->position.x, cam->position.y, cam->position.z);
    }
    node = ((LightNode *)(Gdynlight_GetFirstLight(&g_dynamicLightPool)));
#line 400
    if (node == 0) {
        g_pointLightBufferOffset += 8;
        return;
    }
    for (i = 0; i < 8; i++) {
        if (node != 0 && node->active != 0) {
            data = ((LightData *)(node->data));
#line 410
            position[0] = node->position[0];
            position[1] = node->position[1];
            position[2] = node->position[2];
            Graphu64_TransformPoint((char *)&((GameplayCamera *)view)->worldToView, position, out);
            x = out[0];
            g_pointLightBuffer[i + g_pointLightBufferOffset].dir[0] = -x;
            g_pointLightBuffer[i + g_pointLightBufferOffset].dir[1] = out[1];
            g_pointLightBuffer[i + g_pointLightBufferOffset].dir[2] = -(s32)out[2];
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[3] = data->color[3] * node->intensity;
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[2] = data->color[0] * node->intensity;
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[1] = data->color[1] * node->intensity;
            g_pointLightBuffer[i + g_pointLightBufferOffset].color[0] = data->color[2] * node->intensity;
            g_pointLightBuffer[i + g_pointLightBufferOffset].falloff = data->falloff;
            g_pointLightBuffer[i + g_pointLightBufferOffset].near = data->near;
            g_pointLightBuffer[i + g_pointLightBufferOffset].range = 32640;
            {
                /* The sphere that holds the light's own reach: Gdynlight_AccumulateLightDirections lights an actor
                 * whose summed axis distance is under the falloff, a diamond inside the sphere of that radius. The
                 * colour and intensity are the node's own. The descriptor the node was allocated with names its
                 * kind, which sets only the curve, wrap and gleam. The node's guest word is the handle a particle
                 * that owns this light holds, so that particle can replace it with its own profile. */
                const R_WorldLightProfile *shape = R_WorldLightProfileFor((unsigned)Player_EffectLightKind(data));
                R_LightsAddWorld(((u32)(node)), position[0], position[1], position[2],
                                      (f32)data->falloff, (f32)data->color[0] * (1.0f / 255.0f),
                                      (f32)data->color[1] * (1.0f / 255.0f), (f32)data->color[2] * (1.0f / 255.0f),
                                      node->intensity, shape->falloff, shape->wrap, shape->spec_scale, shape->flags);
            }
        } else {
            g_pointLightBuffer[i + g_pointLightBufferOffset].falloff = -0x8000;
        }
        if (node != 0) {
            node = ((LightNode *)(Gdynlight_GetNextLight(&g_dynamicLightPool, node)));
#line 430
        }
    }
    g_pointLightBufferOffset += 8;
}

#if defined(VERSION_US)
char s_DefsBFlagText[12] =
    "\000\000\000\000\010m_bFlag";
#endif

#if defined(VERSION_EU)
unsigned int k_DefsEncodedWordsBlock2[3] = {
    0x24020001, 0xA4620000, 0x0C0AFC14,
};
#endif

#if defined(VERSION_DE)
float k_DefsEncodedWordsBlock1[3] = {
    2.0e+01f, 1.0f, 1.0e+01f,
};
#endif

/* g_DefsEncodedWords_Defs.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800C9498 */
float g_DefsEncodedWords[2] = {
    7.5f, 34.0f,
};
#endif

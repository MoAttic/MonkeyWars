#include <math.h>

#include "COMMON/STREAM.H"
#include "GAME/SOUNDINFO.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "TYPES.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/GETPACKSECTION.H"

/* The definitions take the blend as f32. A float handed to an s32 parameter travels in an integer register on x86_64 and the callee reads its float register. */
extern void Graphu64_InterpolateVector(CVector3 *result, f32 weight, void *firstVector, void *secondVector);

extern void Graphu64_InterpolateQuaternionArc(void *out, f32 amount, void *firstQuaternion, void *secondQuaternion);

/** Return the first word of the object referenced at offset 0x10. */
void *Polytrak2_GetResidentResource(void *object) {
    struct Anim *animation = object;
    return ((void *)(*((void **)(animation->resource))));
#line 20
}

#include "PORT/ANIM_CLIP.H"

/* The two joint samplers read the native clip through the clip Gastate_PrepareAnimationFrames left in the track (see
 * code/assets/anim_clip.h); a joint the clip does not hold samples as the identity. They read the track as the AnimInfo
 * that function writes, whose blend is a float. */
void Polytrak2_InterpolateJointTranslation(void *animationLinks, s32 jointIndex, void *translationOut) {
    const AnimInfo *o = animationLinks;
    const Pack_AnimClip *clip = o->boneIndexPairs;
    short translation;
    short rotation;
    Triple *out = translationOut;
    const float *a;
    const float *b;
    f32 first[3];
    f32 second[3];

    __builtin_memset(out, 0, sizeof(*out));
    if (!Anim_ClipBone(clip, (unsigned int)jointIndex, &translation, &rotation)) {
        return;
    }
    if (translation == -1) {
        a = Anim_ClipInitialPosition(clip, (unsigned int)jointIndex);
        if (a != 0) {
            __builtin_memcpy(out, a, sizeof(*out));
        }
        return;
    }
    a = pack_anim_clip_translation(clip, translation, (unsigned int)o->translationFirst);
    b = pack_anim_clip_translation(clip, translation, (unsigned int)o->translationNext);
    if (a == 0 || b == 0) {
        return;
    }
    __builtin_memcpy(first, a, sizeof first);
    __builtin_memcpy(second, b, sizeof second);
    Graphu64_InterpolateVector(translationOut, o->frameBlend, first, second);
}

void Polytrak2_InterpolateJointQuaternion(void *animationLinks, s32 jointIndex, void *cQuatern) {
    const AnimInfo *o = animationLinks;
    CQuatern *out = cQuatern;
    const Pack_AnimClip *clip = o->boneIndexPairs;
    short translation;
    short rotation;
    const float *a;
    const float *b;
    f32 first[4];
    f32 second[4];
    f32 scale;

    out->x = 0.0f;
    out->y = 0.0f;
    out->z = 0.0f;
    out->w = 1.0f;
    if (!Anim_ClipBone(clip, (unsigned int)jointIndex, &translation, &rotation)) {
        return;
    }
    if (rotation == -1) {
        const short *initial = Anim_ClipInitialRotation(clip, (unsigned int)jointIndex);

        scale = g_jointInterpolationAngleScale;
        if (initial != 0) {
            out->x = (f32)initial[0] * scale;
            out->y = (f32)initial[1] * scale;
            out->z = (f32)initial[2] * scale;
            out->w = (f32)initial[3] * scale;
        }
        return;
    }
    a = pack_anim_clip_rotation(clip, rotation, (unsigned int)o->rotationFirst);
    b = pack_anim_clip_rotation(clip, rotation, (unsigned int)o->rotationNext);
    if (a == 0 || b == 0) {
        return;
    }
    __builtin_memcpy(first, a, sizeof first);
    __builtin_memcpy(second, b, sizeof second);
    Graphu64_InterpolateQuaternionArc(cQuatern, o->frameBlend, first, second);
}

/** Scale a value by the maximum integer represented by a bit count; a width of no bits or of too many gives 0. */
float Polytrak2_UnpackUnitValue(float value, int bits) {
    if (bits <= 0 || bits > 32) {
        return 0.0f;
    }
    return value / (float)((1ULL << (unsigned int)bits) - 1ULL);
}

f32 Polytrak2_ScaleToRange(f32 value, f32 lower, f32 upper) {
    return value * (upper - lower) + lower;
}

uint64_t Polytrak2_ByteAddressToBitAddress(const void *byteAddress) {
    return (uint64_t)(uintptr_t)byteAddress << 3U;
}

/** Convert a packed 64 bit address back to its byte pointer. */
void *Polytrak2_BitAddressToByteAddress(uint64_t value) {
    return (void *)(uintptr_t)(value >> 3U);
}

/** Convert a packed 64 bit address back to its 32 bit aligned word pointer. */
void *Polytrak2_BitAddressToWordAddress(uint64_t bitAddress) {
    return (void *)(uintptr_t)((bitAddress & ~(uint64_t)31U) >> 3U);
}

/* Reads a field of at most 32 bits starting at a packed bit address, returning it right-aligned. The second word is read only
 * when the field reaches into it, so a field that ends a stream reads nothing past it. */
int Polytrak2_ReadBitsAtAddress(uint64_t bitAddress, unsigned int width) {
    const unsigned int bits = width < 32U ? width : 32U;
    const unsigned int shift = (unsigned int)(bitAddress & 31U);
    const u32 *word;
    u32 value;

    if (bits == 0U) {
        return 0;
    }
    word = Polytrak2_BitAddressToWordAddress(bitAddress);
    value = word[0] >> shift;
    if (shift + bits > 32U) {
        value |= word[1] << (32U - shift);
    }
    if (bits < 32U) {
        value &= (1U << bits) - 1U;
    }
    return (int)value;
}

void Polytrak2_WriteBitsAtAddress(uint64_t bitAddress, u32 bitCount, u32 fieldValue) {
    u32 *word;
    u32 bitOffset;
    u32 overflowMask;
    u32 maskedValue;
    u32 overflowValue;
    u32 firstWordValue;
    u32 firstWordMask;

    if (bitCount == 0U) {
        return;
    }
    overflowMask = (bitCount < 32U) ? ((1U << bitCount) - 1U) : 0xFFFFFFFFU;
    firstWordMask = overflowMask;
    bitOffset = (u32)(bitAddress & 31U);
    maskedValue = fieldValue & overflowMask;
    if (bitOffset == 0U) {
        firstWordValue = maskedValue;
        overflowMask = 0U;
        overflowValue = 0U;
    } else {
        firstWordMask = overflowMask << bitOffset;
        overflowMask >>= 32U - bitOffset;
        firstWordValue = maskedValue << bitOffset;
        overflowValue = maskedValue >> (32U - bitOffset);
    }
    word = Polytrak2_BitAddressToWordAddress(bitAddress);
    word[0] = (word[0] & ~firstWordMask) | firstWordValue;
    if (overflowMask != 0U) {
        word[1] = (word[1] & ~overflowMask) | overflowValue;
    }
}

u32 Polytrak2_ReadBitsAndAdvance(uint64_t *stream, u32 width) {
    const u32 value = (u32)Polytrak2_ReadBitsAtAddress(*stream, width);

    *stream += width;
    return value;
}

void Polytrak2_WriteBitsAndAdvance(uint64_t *bitCursor, u32 bitCount, u32 fieldValue) {
    Polytrak2_WriteBitsAtAddress(*bitCursor, bitCount, fieldValue);
    *bitCursor += bitCount;
}

/* The width is the smallest that holds every level of the range at the wanted error, at most 31 bits. */
Polytrak2QuantizationRange Polytrak2_ComputeQuantizationRange(f32 minimumValue, f32 maximumValue, f32 maximumError) {
    Polytrak2QuantizationRange result;
    f32 ratio;
    u32 levels;
    u32 width = 0U;

    result.start = isfinite(minimumValue) ? minimumValue : 0.0f;
    result.delta = maximumValue - minimumValue;
    if (!isfinite(result.delta)) {
        result.delta = 0.0f;
    }
    if (result.delta > 0.0f) {
        ratio = result.delta / (maximumError + maximumError);
        if (maximumError > 0.0f && ratio < 1073741824.0f) {
            levels = (u32)(ceilf(ratio)) + 1U;
            while ((1U << width) < levels) {
                width++;
            }
        } else {
            width = 31U;
        }
    }
    result.value = width;
    return result;
}

#include "COMMON/STREAM.H"
#include "GAME/SOUNDINFO.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

/* The definitions take the blend as f32. A float handed to an s32 parameter travels in an integer register on x86_64 and the callee reads its float register. */
extern void Graphu64_InterpolateVector(CVector3 *result, f32 weight, void *firstVector, void *secondVector);

extern void Graphu64_InterpolateQuaternionArc(void *out, f32 amount, void *firstQuaternion, void *secondQuaternion);

/** Return the first word of the object referenced at offset 0x10. */
void *Polytrak2_GetResidentResource(void *object) {
    AnimRef *animation = object;
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(*GUEST_GET(animation->data, N64cGuestPtr *), void *);
#else
#line 19
    return *animation->data;
#endif
#line 20
}

#if __SIZEOF_POINTER__ > 4
#include "PORT/ANIM_CLIP.H"

/* The two joint samplers read the native clip through the token Gastate_PrepareAnimationFrames left in the track (see
 * code/assets/anim_clip.h); a joint the clip does not hold samples as the identity. */
void Polytrak2_InterpolateJointTranslation(void *animationLinks, s32 jointIndex, void *translationOut) {
    BoneRotationTrackView *o = animationLinks;
    unsigned int token = GUEST_GET_WORD(o->boneIndexPairs);
    short translation;
    short rotation;
    Triple *out = translationOut;
    const float *a;
    const float *b;
    f32 first[3];
    f32 second[3];

    __builtin_memset(out, 0, sizeof(*out));
    if (!native_anim_token_bone(token, (unsigned int)jointIndex, &translation, &rotation)) {
        return;
    }
    if (translation == -1) {
        a = native_anim_token_initial_position(token, (unsigned int)jointIndex);
        if (a != 0) {
            __builtin_memcpy(out, a, sizeof(*out));
        }
        return;
    }
    a = native_anim_token_translation(token, translation, (unsigned int)o->translationFirst);
    b = native_anim_token_translation(token, translation, (unsigned int)o->translationNext);
    if (a == 0 || b == 0) {
        return;
    }
    __builtin_memcpy(first, a, sizeof first);
    __builtin_memcpy(second, b, sizeof second);
    Graphu64_InterpolateVector(translationOut, o->frameBlend, first, second);
}

void Polytrak2_InterpolateJointQuaternion(void *animationLinks, s32 jointIndex, void *cQuatern) {
    BoneRotationTrackView *o = animationLinks;
    CQuatern *out = cQuatern;
    unsigned int token = GUEST_GET_WORD(o->boneIndexPairs);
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
    if (!native_anim_token_bone(token, (unsigned int)jointIndex, &translation, &rotation)) {
        return;
    }
    if (rotation == -1) {
        const short *initial = native_anim_token_initial_rotation(token, (unsigned int)jointIndex);

        scale = g_jointInterpolationAngleScale;
        if (initial != 0) {
            out->x = (f32)initial[0] * scale;
            out->y = (f32)initial[1] * scale;
            out->z = (f32)initial[2] * scale;
            out->w = (f32)initial[3] * scale;
        }
        return;
    }
    a = native_anim_token_rotation(token, rotation, (unsigned int)o->rotationFirst);
    b = native_anim_token_rotation(token, rotation, (unsigned int)o->rotationNext);
    if (a == 0 || b == 0) {
        return;
    }
    __builtin_memcpy(first, a, sizeof first);
    __builtin_memcpy(second, b, sizeof second);
    Graphu64_InterpolateQuaternionArc(cQuatern, o->frameBlend, first, second);
}
#else
#line 28
void Polytrak2_InterpolateJointTranslation(void *animationLinks, s32 jointIndex, void *translationOut) {
    BoneRotationTrackView *o = animationLinks;
#line 24
    BoneRotationIndexPair *indices = (void *)o->boneIndexPairs;
#line 25
    s16 idx;
    RecGobjinstSampleBoneTranslation *recs;
    void *base;
    Triple *out = translationOut;

    idx = indices[jointIndex].translation;
    if (idx == -1) {
#line 32
        recs = (void *)o->initialOrientations;
#line 33
        __builtin_memcpy(out, &recs[jointIndex], sizeof(*out));
        return;
    }
#line 36
    base = SetN64_GetPackSection(o->translationFrames, (s32) idx);
#line 37
    Graphu64_InterpolateVector(translationOut, o->frameBlend,
                  (char *)base + (o->translationFirst) * 4,
                  (char *)base + (o->translationNext) * 4);
}

void Polytrak2_InterpolateJointQuaternion(void *animationLinks, s32 jointIndex, void *cQuatern) {
    BoneRotationTrackView *o = animationLinks;
    CQuatern *out = cQuatern;
#line 45
    BoneRotationIndexPair *indices = (void *)o->boneIndexPairs;
#line 46
    s16 idx;
    CROMInitialOrientation_t *rec;
    void *base;
    f32 scale;

    idx = indices[jointIndex].rotationIndex;
    if (idx == -1) {
#line 53
        rec = (void *)(o->initialOrientations + jointIndex * sizeof(CROMInitialOrientation_t));
#line 54
        scale = g_jointInterpolationAngleScale;
        out->x = (f32)(rec->m_RotX) * scale;
        out->y = (f32)(rec->m_RotY) * scale;
        out->z = (f32)(rec->m_RotZ) * scale;
        out->w = (f32)(rec->m_RotW) * scale;
        return;
    }
#line 61
    base = SetN64_GetPackSection(o->rotationFrames, (s32) idx);
#line 62
    Graphu64_InterpolateQuaternionArc(cQuatern, o->frameBlend,
                  (char *)base + (o->rotationFirst) * 4,
                  (char *)base + (o->rotationNext) * 4);
}
#endif

/** Scale a value by the maximum integer represented by a bit count. */
float Polytrak2_UnpackUnitValue(float value, int bits) {
    return value / (float)((1 << bits) - 1);
}

f32 Polytrak2_ScaleToRange(f32 value, f32 lower, f32 upper) {
    return value * (upper - lower) + lower;
}

s32 Polytrak2_ByteAddressToBitAddress(s32 byteAddress) {
    return (byteAddress & 0xF0000000) | ((byteAddress & 0x0FFFFFFF) * 8);
}

/** Preserve the top nibble and shift the lower 28 bits right by three. */
unsigned int Polytrak2_BitAddressToByteAddress(unsigned int value) {
    return (value & 0xF0000000) | ((value & 0x0FFFFFFF) >> 3);
}

/** Repack the low address bits while retaining the high nibble. */
unsigned int Polytrak2_BitAddressToWordAddress(unsigned int bitAddress) {
    return (bitAddress & 0xF0000000) | ((bitAddress & 0x0FFFFFE0) >> 3);
}

/* Reads a width-bit field starting at a packed bit address, returning it right-aligned. Adapted from Polytrak2_GetUnsignedArrayElement, with the bit address and width passed directly instead of computed from a base/width record. */

int Polytrak2_ReadBitsAtAddress(int bitAddress, unsigned int width) {
    int shift;
    int *word;
    unsigned int value;
    unsigned int next;

#if __SIZEOF_POINTER__ > 4
    word = GUEST_PTR(((bitAddress & 0xF0000000) |
                    ((unsigned int) (bitAddress & 0x0FFFFFE0) >> 3)), int *);
#else
#line 98
    word = (int *) ((bitAddress & 0xF0000000) |
                    ((unsigned int) (bitAddress & 0x0FFFFFE0) >> 3));
#endif
#line 100
    shift = bitAddress & 0x1F;
    value = word[0];
    next = word[1];
    if (shift != 0) {
        value >>= shift;
        next <<= 32 - shift;
        value |= next;
    }
    if (width < 32U) {
        value &= (1 << width) - 1;
    }
    return value;
}

void Polytrak2_WriteBitsAtAddress(u32 bitAddress, u32 bitCount, u32 fieldValue) {
    u32 wordAddress;
    s32 bitOffset;
    s32 remainingWordBits;
    u32 overflowMask;
    u32 maskedValue;
    u32 writeShift;
    u32 overflowValue;
    u32 firstWordValue;
    u32 firstWordMask;

    overflowMask = (1 << bitCount) - 1;
    firstWordMask = overflowMask;
    bitOffset = bitAddress & 0x1F;
    writeShift = bitOffset;
    maskedValue = fieldValue & overflowMask;
    if (bitOffset == 0) {
        firstWordValue = maskedValue;
        overflowMask = 0;
        overflowValue = 0;
    } else {
        firstWordMask = overflowMask << writeShift;
        remainingWordBits = 32 - writeShift;
        overflowMask >>= remainingWordBits;
        firstWordValue = maskedValue << writeShift;
        overflowValue = maskedValue >> remainingWordBits;
    }
    wordAddress = (bitAddress & 0xF0000000) | ((u32)(bitAddress & 0x0FFFFFE0) >> 3);
#if __SIZEOF_POINTER__ > 4
    *GUEST_PTR(wordAddress, s32 *) = (*GUEST_PTR(wordAddress, s32 *) & ~firstWordMask) | firstWordValue;
    (GUEST_PTR(wordAddress, struct ResourceKeyView *))->key = ((GUEST_PTR(wordAddress, struct ResourceKeyView *))->key & ~overflowMask) | overflowValue;
#else
#line 142
    *(s32 *)wordAddress = (*(s32 *)wordAddress & ~firstWordMask) | firstWordValue;
    ((struct ResourceKeyView *) wordAddress)->key = (((struct ResourceKeyView *) wordAddress)->key & ~overflowMask) | overflowValue;
#endif
#line 144
}

u32 Polytrak2_ReadBitsAndAdvance(u32 *stream, u32 width) {
    u32 bitAddress;
    u32 shift;
    u32 *word;
    u32 value;
    u32 next;

    bitAddress = *stream;
#if __SIZEOF_POINTER__ > 4
    word = GUEST_PTR(((bitAddress & 0xF0000000) |
                    ((bitAddress & 0x0FFFFFE0) >> 3)), u32 *);
#else
#line 154
    word = (u32 *) ((bitAddress & 0xF0000000) |
                    ((bitAddress & 0x0FFFFFE0) >> 3));
#endif
#line 156
    shift = bitAddress & 0x1F;
    value = word[0];
    next = word[1];
    if (shift != 0) {
        value >>= shift;
        next <<= 32 - shift;
        value |= next;
    }
    if (width < 32U) {
        value &= (1 << width) - 1;
    }
    *stream = bitAddress + width;
    return value;
}

void Polytrak2_WriteBitsAndAdvance(u32 *bitCursor, u32 bitCount, u32 fieldValue) {
    u32 wordAddress;
    s32 bitOffset;
    s32 remainingWordBits;
    u32 overflowMask;
    u32 maskedValue;
    u32 writeShift;
    u32 overflowValue;
    u32 firstWordValue;
    u32 firstWordMask;
    u32 value;

    value = *bitCursor;
    overflowMask = (1 << bitCount) - 1;
    firstWordMask = overflowMask;
    bitOffset = value & 0x1F;
    writeShift = bitOffset;
    maskedValue = fieldValue & overflowMask;
    if (bitOffset == 0) {
        firstWordValue = maskedValue;
        overflowMask = 0;
        overflowValue = 0;
    } else {
        firstWordMask = overflowMask << writeShift;
        remainingWordBits = 32 - writeShift;
        overflowMask >>= remainingWordBits;
        firstWordValue = maskedValue << writeShift;
        overflowValue = maskedValue >> remainingWordBits;
    }
    wordAddress = (value & 0xF0000000) | ((u32)(value & 0x0FFFFFE0) >> 3);
#if __SIZEOF_POINTER__ > 4
    *GUEST_PTR(wordAddress, s32 *) = (*GUEST_PTR(wordAddress, s32 *) & ~firstWordMask) | firstWordValue;
    (GUEST_PTR(wordAddress, struct ResourceKeyView *))->key = ((GUEST_PTR(wordAddress, struct ResourceKeyView *))->key & ~overflowMask) | overflowValue;
#else
#line 201
    *(s32 *)wordAddress = (*(s32 *)wordAddress & ~firstWordMask) | firstWordValue;
    ((struct ResourceKeyView *) wordAddress)->key = (((struct ResourceKeyView *) wordAddress)->key & ~overflowMask) | overflowValue;
#endif
#line 203
    *bitCursor += bitCount;
}

Polytrak2QuantizationRange Polytrak2_ComputeQuantizationRange(f32 minimumValue, f32 maximumValue, f32 maximumError) {
    Polytrak2QuantizationRange result;
    f32 ratio;
    s32 truncated;
    s32 bits;
    u32 count;
    u32 highest;
    u32 bit;
    u32 value;

    result.start = minimumValue;
    result.delta = maximumValue - minimumValue;
    ratio = result.delta / (maximumError + maximumError);
    if (ratio <= 0.0f) {
        bits = (s32)ratio + 1;
    } else {
        truncated = (s32)ratio;
        bits = truncated + 1;
        if ((f32)truncated != ratio) {
            bits = truncated + 2;
        }
    }
    count = 0;
    highest = 0;
    bit = 0;
    do {
        if (bits & (u32)(1 << bit)) {
            count += 1;
            highest = bit;
        }
        bit += 1;
    } while (bit < 32U);
    value = highest;
    if (count >= 2U) {
        value += 1;
    }
    result.value = value;
    return result;
}

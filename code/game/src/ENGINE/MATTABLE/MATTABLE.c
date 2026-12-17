#include "COMMON/PACKEDMESHMATERIAL.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "include_asm.h"
#include "RENDER/RUMBLE_EXPANDMESHMATERIAL.H"

extern void Textload_LocateTextureResource(s32 *resourceId, s32 sectionIndex);






void Rumble_ExpandMeshMaterial(MeshMaterial *dstData, CROMSection *section) {
    s16 value;
    s32 reference;

    dstData->flags = section->flags;
    dstData->primaryColor[0] = section->primaryColor[0];
    dstData->primaryColor[1] = section->primaryColor[1];
    dstData->primaryColor[2] = section->primaryColor[2];
    dstData->primaryColor[3] = section->primaryColor[3];
    dstData->secondaryColor[0] = section->secondaryColor[0];
    dstData->secondaryColor[1] = section->secondaryColor[1];
    dstData->secondaryColor[2] = section->secondaryColor[2];
    dstData->secondaryColor[3] = section->secondaryColor[3];
    dstData->width = section->width;
    dstData->height = section->height;
    dstData->mode = section->mode;
    if (section->flags & 0x40) {
        value = (section->renderMode * 2) | 1;
    } else {
        value = section->renderMode * 2;
    }
    dstData->renderMode = value;
    reference = section->textureId;
    if (reference == -1) {
        dstData->texture = 0;
        return;
    }
    Textload_LocateTextureResource(&dstData->texture, reference);
}

f32 Rumble_SamplePackedFloatRange(s32 packedRange) {
    s32 baseFloatBits;
    s32 rangeFloatBits;
    u32 seed;
    s32 idx;
    f64 randomFraction;

    /* The packed word's high half is the base float's high word, its low half the spread's high word. */
    baseFloatBits = (s32) ((u32) packedRange & 0xFFFF0000);
    if ((u16) packedRange == 0) {
        return *(f32 *) &baseFloatBits;
    }
    rangeFloatBits = (s32) ((u32) (u16) packedRange << 16);
    seed = (g_primaryRandomSeed * (s32) 0xA84A5B53) + (s32) 0x58348C2D;
    idx = (s32) ((seed >> 16) & 0x7FFF);
    randomFraction = (f64) idx;
    g_primaryRandomSeed = seed;
    if (idx < 0) {
        randomFraction += g_packedFloatRandomBias;
    }
    return *(f32 *) &baseFloatBits + (((f32) randomFraction * *(f32 *) &rangeFloatBits) * g_packedFloatRandomScale);
}

#if defined(VERSION_US)
unsigned char g_MattableTrailingBytes[4] = { 0x08, 0x00, 0x08, 0x00 };
#endif


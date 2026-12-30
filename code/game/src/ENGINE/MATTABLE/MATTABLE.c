#include "COMMON/PACKEDMESHMATERIAL.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "include_asm.h"
#include "RENDER/RUMBLE_EXPANDMESHMATERIAL.H"
#include "qcommon/com_rng.h"
#include <string.h>
#include "ENGINE/MATTABLE/MATTABLE.H"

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
    if (((u32)section->flags & 0x40U) != 0U) {
        value = (s16)(((u32)section->renderMode << 1U) | 1U);
    } else {
        value = (s16)((u32)section->renderMode << 1U);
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
    f32 base;
    f32 spread;

    /* The packed word's high half is the base float's high word, its low half the spread's high word. */
    baseFloatBits = (s32) ((u32) packedRange & 0xFFFF0000);
    memcpy(&base, &baseFloatBits, sizeof(base));
    if ((u16) packedRange == 0) {
        return base;
    }
    rangeFloatBits = (s32) ((u32) (u16) packedRange << 16U);
    memcpy(&spread, &rangeFloatBits, sizeof(spread));
    return base + motech_rng_unit_f32(Com_RngSharedAuthority()) * spread;
}


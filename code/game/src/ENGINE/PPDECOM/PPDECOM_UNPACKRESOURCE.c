#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "RENDER/PARTICLE_SPAWNINTERPOLATEDTRAIL.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/RESOURCE_UNPACK.H"
#include "COMMON/RESOURCE_UNPACK.H"

void Cache_ReplaceResourceBlock(s32, void **, void *);
void * Cache_AllocResourceBlock(s32, void *, s32);
void * Cache_AllocatePinnedResourceBlock(s32, s32);

 /* extern */
/* extern */
/* Unpack or copy a resource into an allocated buffer and install it. */
s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed) {
    s32 succeeded;
    u8 compressionMethod;
    void **block;
    ResourcePayloadSizeView *sourceBlock;
    RncCompressedResourceHeaderView *packedHeader;
    ResourcePayloadSizeView *copySourceBlock;
    sourceBlock = ((ResourcePayloadSizeView *)(*(void **)handle));
    packedHeader = ((RncCompressedResourceHeaderView *)(sourceBlock->payload));
#line 28
    if ((packedHeader->magicAndMethod & ~0xFF) == 0x524E4300) {
        if (retainUncompressed != 0) {
            block = Cache_AllocatePinnedResourceBlock(0, packedHeader->decodedByteCount);
#line 31
        } else {
            block = Cache_AllocResourceBlock(0, handle, packedHeader->decodedByteCount);
        }
        if (block != NULL) {
            compressionMethod = packedHeader->magicAndMethod; /* the method: low byte of the RNC magic word */
            switch (compressionMethod) {
            case 1:
                Pack_GuestRnc1Unpack(&packedHeader->payloadStart, ((void *)(*(void **)block)), packedHeader->packedByteCount, packedHeader->decodedByteCount);
                break;
            case 2:
                Pack_GuestRnc2Unpack(packedHeader, ((void *)(*(void **)block)), packedHeader->packedByteCount, packedHeader->decodedByteCount);
                break;
            default:
                break;
            }
            succeeded = 1;
        } else {
            succeeded = 0;
        }
    } else if (retainUncompressed == 0) {
        block = Cache_AllocResourceBlock(0, handle, sourceBlock->byteCount);
        if (block != NULL) {
            copySourceBlock = ((ResourcePayloadSizeView *)(*(void **)handle));
            succeeded = 1;
            native_copy_bytes(((void *)(*(void **)block)), ((const void *)(copySourceBlock->payload)), copySourceBlock->byteCount);
#line 56
        } else {
            succeeded = 0;
        }
    } else {
        succeeded = 1;
        goto done;
    }
    Cache_ReplaceResourceBlock(0, handle, block);
done:
    return succeeded;
}

#if defined(VERSION_US)
char s_PpdecomUnpackresourceChannelsText[8] =
    "Channels";
#endif

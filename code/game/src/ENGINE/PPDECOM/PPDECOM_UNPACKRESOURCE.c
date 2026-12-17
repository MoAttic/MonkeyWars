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
void * Cache_AllocatePinnedResourceBlock(s32, s32, s32);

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
#if __SIZEOF_POINTER__ > 4
    sourceBlock = GUEST_GET(*(N64cGuestPtr *)handle, ResourcePayloadSizeView *);
#else
#line 26
    sourceBlock = *handle;
#endif
#if __SIZEOF_POINTER__ > 4
    packedHeader = GUEST_GET(sourceBlock->payload, RncCompressedResourceHeaderView *);
#else
#line 27
    packedHeader = sourceBlock->payload;
#endif
#line 28
    if ((packedHeader->magicAndMethod & ~0xFF) == 0x524E4300) {
        if (retainUncompressed != 0) {
#if __SIZEOF_POINTER__ > 4
            block = Cache_AllocatePinnedResourceBlock(0, GUEST_WORD(s32, handle), packedHeader->decodedByteCount);
#else
#line 30
            block = Cache_AllocatePinnedResourceBlock(0, (s32) handle, packedHeader->decodedByteCount);
#endif
#line 31
        } else {
            block = Cache_AllocResourceBlock(0, handle, packedHeader->decodedByteCount);
        }
        if (block != NULL) {
            compressionMethod = packedHeader->magicAndMethod; /* the method: low byte of the RNC magic word */
            switch (compressionMethod) {
            case 1:
#if __SIZEOF_POINTER__ > 4
                Rnc_UnpackMethod1(&packedHeader->payloadStart, GUEST_GET(*(N64cGuestPtr *)block, void *), packedHeader->packedByteCount, packedHeader->decodedByteCount);
#else
#line 43
                Rnc_UnpackMethod1(&packedHeader->payloadStart, *block, packedHeader->packedByteCount, packedHeader->decodedByteCount);
#endif
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                Rnc_UnpackMethod2(packedHeader, GUEST_GET(*(N64cGuestPtr *)block, void *), packedHeader->packedByteCount, packedHeader->decodedByteCount);
#else
#line 46
                Rnc_UnpackMethod2(packedHeader, *block, packedHeader->packedByteCount, packedHeader->decodedByteCount);
#endif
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
#if __SIZEOF_POINTER__ > 4
            copySourceBlock = GUEST_GET(*(N64cGuestPtr *)handle, ResourcePayloadSizeView *);
            succeeded = 1;
            Libc_CopyBytes(GUEST_GET(*(N64cGuestPtr *)block, void *), GUEST_GET(copySourceBlock->payload, const void *), copySourceBlock->byteCount);
#else
#line 53
            copySourceBlock = *handle;
            succeeded = 1;
            Libc_CopyBytes(*block, copySourceBlock->payload, copySourceBlock->byteCount);
#endif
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

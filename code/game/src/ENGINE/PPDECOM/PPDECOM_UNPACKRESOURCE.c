#include <string.h>
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "RENDER/PARTICLE_SPAWNINTERPOLATEDTRAIL.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "PORT/GAME_FAIL.H"

void Cache_ReplaceResourceBlock(s32, void **, void *);
void * Cache_AllocResourceBlock(s32, void *, s32);
void * Cache_AllocatePinnedResourceBlock(s32, s32);

 /* extern */
/* extern */
/* Unpack or copy a resource into an allocated buffer and install it. */
s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed) {
    s32 succeeded;
    void **block;
    ResourcePayloadSizeView *sourceBlock;
    RncCompressedResourceHeaderView *packedHeader;
    ResourcePayloadSizeView *copySourceBlock;
    sourceBlock = ((ResourcePayloadSizeView *)(*(void **)handle));
    packedHeader = ((RncCompressedResourceHeaderView *)(sourceBlock->payload));
#line 28
    if ((packedHeader->magicAndMethod & ~0xFF) == 0x524E4300) {
        G_Fatal("Ppdecom_UnpackResource: a compressed resource reached the game, the importer stores every resource unpacked");
    } else if (retainUncompressed == 0) {
        block = Cache_AllocResourceBlock(0, handle, sourceBlock->byteCount);
        if (block != NULL) {
            copySourceBlock = ((ResourcePayloadSizeView *)(*(void **)handle));
            succeeded = 1;
            memcpy(((void *)(*(void **)block)), ((const void *)(copySourceBlock->payload)), copySourceBlock->byteCount);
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

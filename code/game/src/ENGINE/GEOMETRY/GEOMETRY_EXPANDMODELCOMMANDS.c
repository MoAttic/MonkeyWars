#include <string.h>

#include "COMMON/MANAGER.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MODEL_RENDER.H"
#include "TYPES.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"

extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32, void *, s32);
void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement);
extern void Cache_MarkResourceInUse(s32 heap, void **resource);

/**
 * Replaces a model resource with its model block: loads the imported model of the resource key through Pack_ModelLoad
 * on Sys_Jobs and keeps the key in the resource. The cartridge bytes of the model are never read.
 * @param unused Decoder argument the cache passes, not used.
 * @param res The load request of the model resource, whose key field names the model.
 * @param extra Non zero for the extended model layout. Ignored, the GLB holds the parts.
 * @param sentinel Non zero for a model with a sentinel section. Ignored, the GLB holds the parts.
 */
void Geometry_ExpandModelCommands(uintptr_t unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel) {
    (void)unused;
    (void)extra;
    (void)sentinel;
    const uint32_t key = (uint32_t)((const struct ResourceLoadRequest *)res)->key;
    Geometry_ModelLoad(key);
    struct CacheResourceBlockView *block = Cache_AllocResourceBlock(0, res, (s32)GEOMETRY_MODEL_BLOCK_BYTES);
    if (block == 0)
        G_Fatal("Geometry_ExpandModelCommands: no cache block for model key %u", key);
    Geometry_ModelBlockWrite(block->pack, key);
    Cache_ReplaceResourceBlock(0, res, block);
}

/**
 * Draws an actor model's parts, choosing each part by the 0x38 bits of its flag word: on the special character 18 the
 * part must equal the bits for its variant or be a fade or bonus part whose flag is set, otherwise the 0x38, 0x30 and
 * 0x10 groups are drawn only when the matching flag is set.
 */
void Geometry_DrawActorModelParts(void **resource, void *owner, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    Geometry_DrawCharacterParts(resource, owner, matrix, segment, lights, 0, 0, false);
}

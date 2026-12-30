#include "COMMON/RESIDENTSTATE.H"
#include "TYPES.H"
#include "COMMON/TEXTURE_REQUEST.H"
#include "COMMON/WORLD.H"
#include "TEXTURE/TEXTLOAD_REQUESTTEXTUREVARIATION.H"
#include "ENGINE/TEXTLOAD/TEXTLOAD_REQUESTTEXTUREVARIATIONSYNC.H"

/* Request a texture resource with synchronous loading. */
void **Textload_RequestTextureVariationSync(s32 *resource, s32 variation, s32 palette)
{
    return (void **)rw_request_texture(resource, variation, palette, 1);
}

/* Request a texture resource with asynchronous loading. */
s32 **Textload_RequestTextureVariation(s32 *resource, s32 variation, s32 palette)
{
    return (s32 **)rw_request_texture(resource, variation, palette, 0);
}

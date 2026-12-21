#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "abi.h"
#include "TYPES.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "COMMON/DISPLAY.H"
extern void Cache_MarkResourceInUse(s32 heap, void **resource);

/**
 * Part filter of Geometry_DrawVisibleOwnerParts: a part shows when the owner's flags allow its kind.
 * @param flags Flag word of the part.
 * @param part Part index.
 * @param context The owner, a struct Owner104.
 * @return True to draw the part.
 */
static bool owner_visible(uint32_t flags, uint32_t part, void *context) {
    const struct Owner104 *owner = context;
    (void)part;
    switch (flags & 3) {
    case 2:
        return (flags & 4) ? (owner->flags & 2) != 0 : (owner->flags & 8) != 0;
    case 3:
        return (flags & 4) ? (owner->flags & 0x20) != 0 : (owner->flags & 0x80) != 0;
    case 1:
        return (owner->flags & 0x100) != 0;
    default:
        return true;
    }
}

/**
 * Draws the parts of a model resource that the owner's flags show.
 */
void Geometry_DrawVisibleOwnerParts(void **resource, struct Owner104 *owner, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, 0, 0, owner_visible, owner);
}

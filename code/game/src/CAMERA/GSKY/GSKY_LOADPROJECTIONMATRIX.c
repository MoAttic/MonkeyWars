#include "COMMON/GFX.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/CHANNEL.H"
#include "gbi.h"
#include "TYPES.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 7
extern Gfx *g_displayListCursor;
#endif

void Gsky_LoadProjectionMatrix(u32 cameraAddress) {
    Gfx *cmd;
    u32 offset;

    offset = (g_lightingBufferIndex << 6) + 1096;
#if __SIZEOF_POINTER__ > 4
    gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), cameraAddress + offset, G_MTX_LOAD | G_MTX_PROJECTION);
#else
#line 14
    gSPMatrix(g_displayListCursor++, cameraAddress + offset, G_MTX_LOAD | G_MTX_PROJECTION);
#endif
}

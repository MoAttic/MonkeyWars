#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/CHANNEL.H"
#include "TYPES.H"

#include "CAMERA/CAMERA_VIEW.H"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "CAMERA/GSKY/GSKY_LOADPROJECTIONMATRIX.H"

/* The modelview that goes with the HUD projection: the matrix already holds the whole view. */
static const float k_identityModelview[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

/**
 * Loads the alternate HUD projection of a camera as the view of its player.
 * @param cameraAddress The gameplay camera whose HUD projection was built this frame.
 */
void Gsky_LoadProjectionMatrix(void *cameraAddress) {
    const int player = Camera_PlayerOf(cameraAddress);
    const float *projection = Camera_HudProjection(cameraAddress, g_lightingBufferIndex);
    if (projection == NULL) {
        G_Fatal("camera %p has no HUD projection for buffer %d", cameraAddress, (int)g_lightingBufferIndex);
    }
    if (R_ViewSet(player, projection, k_identityModelview) != MOTECH_OK) {
        G_Fatal("R_ViewSet for the HUD projection of player %d failed", player);
    }
}

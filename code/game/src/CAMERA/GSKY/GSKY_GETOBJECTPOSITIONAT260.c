#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "CAMERA/GSKY/GSKY_GETOBJECTPOSITIONAT260.H"

void *Gsky_GetObjectPositionAt260(void *destination, void *source) {
    GameplayCamera *camera = source;
    __builtin_memcpy(destination, &camera->corners[0], sizeof(CVector3));
    return destination;
}

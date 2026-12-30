#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "CAMERA/GSKY/GSKY_PROJECTTOSCREEN.H"

extern void Graphu64_ProjectPoint(void *, void *, CVector3 *);




void Gsky_ProjectToScreen(void *view, void *point, f32 *screenX, f32 *screenY) {
    CVector3 value;

    Graphu64_ProjectPoint(((GameplayCamera *)view)->viewProjection, point, &value);
    const f32 halfWidth = (f32)g_hudReferenceViewportWidth * 0.5f;
    const f32 halfHeight = (f32)g_hudReferenceViewportHeight * 0.5f;
    *screenX = value.x * halfWidth + halfWidth;
    *screenY = value.y * -halfHeight + halfHeight;
}

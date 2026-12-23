#include "COMMON/OBJRECAT20V1.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "include_asm.h"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "RENDER/SETFRAMEDIRECTION.H"

void ClearFrameDirection(void *frame) {
    Frame *view = frame;
    view->direction.x = 0.0f;
    view->direction.y = 0.0f;
}

void OnFrameComplete(void *schedule) {}


void SetFrameDirection(void *frame, void *directionStorage) {
    Frame *view = frame;
    CVector3 *direction = directionStorage;
    view->direction = *direction;
    Graphu64_NormalizeVec3(&view->direction.x);
}



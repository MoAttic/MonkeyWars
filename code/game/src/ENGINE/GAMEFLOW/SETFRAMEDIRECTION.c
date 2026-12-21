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

/** Copy four scalar fields from the source into output pointers. */
void GetRecordOutputs(void *source, int *word, float *third, float *fourth, float *second) {
    RecordOutputFieldsView *source_record = source;
    *word = source_record->outputWord;
    *second = source_record->secondScalar;
    *third = source_record->thirdScalar;
    *fourth = source_record->fourthScalar;
}

#if defined(VERSION_US)
/** Perform no operation. */
void EmptyFrameDirectionHookUs(void) {
}
#endif

#if defined(VERSION_EU)
/** Perform no operation. */
void EmptyFrameDirectionHookEu(void) {
}
#endif

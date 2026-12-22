#include "COMMON/FIELD_VEC_B0.H"
#include "WEAPONS/CBARREL_LOCKTRACKERTARGET.H"
#include "COMMON/LEVEL_ACTOR.H"

void Cbarrel_LockTrackerTarget(void *unused0, void *trackerState, LevelActor *target, float lockDuration) {
    Tracker *tracker = trackerState;
    ((tracker->lockedTarget) = (target));
#line 7
    tracker->targetTimer = lockDuration;
}

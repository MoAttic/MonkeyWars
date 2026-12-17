#include "COMMON/FIELD_VEC_B0.H"
#include "WEAPONS/CBARREL_LOCKTRACKERTARGET.H"

void Cbarrel_LockTrackerTarget(void *unused0, void *trackerState, struct BarrelAnchorActorView *target, float lockDuration) {
    Tracker *tracker = trackerState;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(tracker->lockedTarget, target);
#else
#line 6
    tracker->lockedTarget = target;
#endif
#line 7
    tracker->targetTimer = lockDuration;
}

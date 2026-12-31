#include "MENU/TRACK/TRACK_GETTRACKTARGETPOSITION.H"
#include "MENU/TRACK_SEQUENCE.H"

CVector3 Track_GetTrackTargetPosition(f32 t) {
    return Track_SampleSequence(t, 1);
}

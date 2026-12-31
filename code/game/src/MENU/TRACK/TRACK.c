#include "MENU/TRACK/TRACK.H"
#include "MENU/TRACK_SEQUENCE.H"

CVector3 Track_GetTrackEyePosition(f32 t) {
    return Track_SampleSequence(t, 0);
}

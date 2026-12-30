#ifndef MENU_TRACK_UPDATETRACKCAMERA_H
#define MENU_TRACK_UPDATETRACKCAMERA_H
#include "COMMON/ENTRYRECAT8V4.H"
struct GameplayCamera;
extern void Track_UpdateTrackCamera(struct GameplayCamera *);

#include "TYPES.H"
f32 Track_EvaluateTrackScalar(f32 t);
#endif

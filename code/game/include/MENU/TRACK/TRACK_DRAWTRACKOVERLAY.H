#ifndef MENU_TRACK_TRACK_DRAWTRACKOVERLAY_H
#define MENU_TRACK_TRACK_DRAWTRACKOVERLAY_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"

s32 Track_HasNoTrackRequestItems(void);
void Track_RequestTrackByIds(LevelActor *owner, TrackRequestIds *obj);
void Track_RequestTrackByName(char *name);
#endif

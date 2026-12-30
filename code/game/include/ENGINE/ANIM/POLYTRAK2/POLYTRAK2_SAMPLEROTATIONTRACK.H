#ifndef ENGINE_ANIM_POLYTRAK2_POLYTRAK2_SAMPLEROTATIONTRACK_H
#define ENGINE_ANIM_POLYTRAK2_POLYTRAK2_SAMPLEROTATIONTRACK_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR3.H"

struct Anim;

typedef struct {
    s32 count;
    s32 offsets[];
} AnimationSampleTable;

s32 Polytrak2_ExpandAnimationTracks(const void *source, AnimationSampleTable *buffer, s32 tracks, s32 channels, s32 radius, s32 encoding);
void Polytrak2_SampleRotationTrack(struct Anim *anim, s32 index, f32 time, CQuatern *out);
void Polytrak2_SampleVectorTrack(struct Anim *anim, s32 index, f32 time, CVector3 *out);
#endif

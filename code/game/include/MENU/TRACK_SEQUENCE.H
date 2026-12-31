#ifndef MENU_TRACK_SEQUENCE_H
#define MENU_TRACK_SEQUENCE_H
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"
#include "MENU/TRACK_LOADTRACKSEQUENCE.H"

/* Samples the current record's clip sequence at time t: walks clip list 0 accumulating each clip's end time (the time of
   its last 0x24-byte key) until the clip spanning t is found or the ends are passed, then evaluates that clip's keys of
   the track section at the time into the clip, frozen at the clip start when the clip's flag word of that section is set. */
static inline CVector3 Track_SampleSequence(f32 t, s32 section) {
    void *clips = GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0);
    const s32 total = *((const s32 *)clips);
    TrackTransformKey *keys = 0;
    s32 count = 0;
    s32 idx = 0;
    f32 start = 0.0f;
    f32 end = 0.0f;

    for (s32 i = 0; i < total; i++) {
        idx = i;
        s32 *clip = GetPackSection(GetPackSection(clips, idx), section);
        count = clip[1];
        keys = (TrackTransformKey *)(clip + 2);
        start = end;
        end = start + (count > 0 ? keys[count - 1].time : 0.0f);
        const bool before = idx == 0 && t <= start;
        const bool past = idx == total - 1 && end < t;
        const bool within = start <= t && t <= end;
        if (before || past || within) {
            break;
        }
    }
    const s32 *frozen = GetPackSection(GetPackSection(clips, idx), 2);
    if (frozen[section] != 0) {
        t = start;
    }
    return Track_EvaluateCameraSpline((SplineNode *)keys, count, t - start);
}

/* Places the camera of a sequence on the actors its record follows: its target, turned by the offset, or the captured
   player, which takes the place of the target when both are asked for. */
static inline void Track_FollowActors(Shared_MenuContext *context, const LevelActor *captured, f32 yawOffset) {
    const u32 flags = (u32)context->spec.flags;

    if ((flags & 1u) && ((uintptr_t)(context->target)) != 0) {
        const LevelActor *target = (const LevelActor *)(context->target);
        context->position = target->position0;
        context->yaw = target->yaw + yawOffset;
    }
    if (!(flags & 2u)) {
        return;
    }
    if (captured != 0) {
        context->position = captured->position0;
        context->yaw = captured->yaw;
        return;
    }
    context->position.x = 0.0f;
    context->position.y = 0.0f;
    context->position.z = 0.0f;
    context->yaw = 0.0f;
}
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The clock of the animated textures the game steps itself, over the frame clock of the pictures.
 */
#include <math.h>

#include "PORT/IMAGE_PLAY.H"
#include "g_public.h"

/* A sum of steps can round to just short of an image. Counted from the image before it, a fast animation would run past the
 * two images a play holds after its first. */
static const f32 k_imageSlack = 1e-3f;

/**
 * Finds the way an animation made in the tick that runs.
 * @param place Where it stands at the end of the tick, counted in images from 0.
 * @param moved Images it moved in the tick.
 * @param first Receives the image it stood on when the tick began.
 * @return The clock of the play with no images named, with a rate of 0 for an animation that does not fade.
 */
R_ImagePlay Image_PlayMoved(f32 place, f32 moved, s32 *first) {
    const f32 begun = (f32)G_FrameClockPassed(0.0);
    const f32 span = (f32)G_FrameClockPassed(1.0) - begun;
    const f32 rate = span > 0.0f ? moved / span : 0.0f;
    if (!(rate > 0.0f) || rate > R_PLAY_RATE_MAX) {
        *first = (s32)place;
        return (R_ImagePlay){0};
    }
    const f32 start = fmaxf(place - moved, 0.0f);
    *first = (s32)(start + k_imageSlack);
    /* The renderer counts from the frame clock, and this tick began a part of a frame after it. */
    return (R_ImagePlay){.place = start - (f32)*first - rate * begun, .rate = rate};
}

/**
 * Finds the way of a counter that turns by whole images thirty times a second.
 * @param count The counter after the step of this tick, 0 or more.
 * @param step Images it turns by.
 * @param stepped Whether the counter moved in this tick.
 * @param first Receives the image it stood on when the tick began.
 * @return The clock of the play as Image_PlayMoved gives it.
 */
R_ImagePlay Image_PlayCounted(s32 count, s32 step, bool stepped, s32 *first) {
    const f32 begun = (f32)G_FrameClockPassed(0.0);
    const f32 ended = (f32)G_FrameClockPassed(1.0);
    /* The share of a thirtieth since the count last moved. */
    const f32 since = fminf(fmaxf(ended - (stepped ? 1.0f : 0.0f), 0.0f), 1.0f);
    return Image_PlayMoved((f32)count + (f32)step * since, (f32)step * (ended - begun), first);
}

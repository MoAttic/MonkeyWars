/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The clock of the animated textures the game steps itself, over the authored clock.
 */
#include <math.h>

#include "COMMON/FIXED_STEP.H"
#include "PORT/IMAGE_PLAY.H"

R_ImagePlay Image_PlayMoved(f32 place, f32 moved, s32 *first) {
    const f32 begun = (f32)Game_AuthoredPassed(0.0);
    const f32 span = (f32)Game_AuthoredPassed(1.0) - begun;
    const f32 rate = span > 0.0f ? moved / span : 0.0f;
    if (!(rate > 0.0f) || rate > R_PLAY_RATE_MAX) {
        *first = (s32)place;
        return (R_ImagePlay){0};
    }
    const f32 start = fmaxf(place - moved, 0.0f);
    *first = (s32)start;
    /* The renderer counts from the authored clock, and this tick began a part of a frame after it. */
    return (R_ImagePlay){.place = start - (f32)*first - rate * begun, .rate = rate};
}

R_ImagePlay Image_PlayCounted(s32 count, s32 step, s32 *first) {
    const f32 begun = (f32)Game_AuthoredPassed(0.0);
    const f32 ended = (f32)Game_AuthoredPassed(1.0);
    const f32 ahead = Game_AuthoredFrameDue() ? 1.0f : 0.0f; /* the count is at the end of the frame that is due */
    return Image_PlayMoved((f32)count + (f32)step * (ended - ahead), (f32)step * (ended - begun), first);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_LOOK_MATH_H
#define NATIVE_LOOK_MATH_H

/* Generic look math with no game, SDL or renderer facts in it, so it moves into the shared C runtime unchanged:
 *   NativeLateLatch  a raw mouse delta, latched once for each render picture and committed once for each game tick
 *   NativeTurnTrack  a capped, smoothed turn rate with hysteresis for the turn animation switch
 *   pitch clamp and a spring scale for sharp flicks
 * Angles are radians. Nothing here locks: the caller owns the threading. */
#include <math.h>

typedef struct {
    double x, y;
} NativeLateOffset;

/* The mouse since the last game tick read it. pending has not been shown by any picture yet, shown has. carry is the offset
 * the last picture before the tick showed above the game's pose: the new window starts from it and gives it back as alpha
 * rises, so the tick never steps the camera back. last_alpha is the alpha of the latest picture. */
typedef struct {
    NativeLateOffset pending;
    NativeLateOffset shown;
    NativeLateOffset carry;
    double last_alpha;
} NativeLateLatch;

static inline double native_late_alpha(double alpha)
{
    return !isfinite(alpha) || alpha > 1.0 ? 1.0 : alpha < 0.0 ? 0.0 : alpha;
}

static inline void native_late_latch_add(NativeLateLatch *latch, double yaw, double pitch)
{
    if (!isfinite(yaw) || !isfinite(pitch)) return;
    latch->pending.x += yaw;
    latch->pending.y += pitch;
}

/* One render picture at alpha (0 at a tick, 1 at the next): everything the mouse moved since the last game tick, plus what the
 * window before showed above the tick's pose, which falls away as alpha rises. The newest delta is in it however far the
 * picture is from the 30 Hz tick, and the offset has no jump at a tick. */
static inline NativeLateOffset native_late_latch_picture(NativeLateLatch *latch, double alpha)
{
    alpha = native_late_alpha(alpha);
    latch->shown.x += latch->pending.x;
    latch->shown.y += latch->pending.y;
    latch->pending = (NativeLateOffset){0};
    latch->last_alpha = alpha;
    return (NativeLateOffset){latch->shown.x + latch->carry.x * (1.0 - alpha),
                            latch->shown.y + latch->carry.y * (1.0 - alpha)};
}

/* The game tick read the mouse (its step holds every count so far): the pictures after it start from its pose, carrying the
 * offset the last picture showed so the camera does not move at the tick. */
static inline void native_late_latch_tick(NativeLateLatch *latch)
{
    const double keep = 1.0 - latch->last_alpha;
    const NativeLateOffset last = {latch->shown.x + latch->carry.x * keep, latch->shown.y + latch->carry.y * keep};
    *latch = (NativeLateLatch){0};
    latch->carry = last;
}

/* ---- turn tracking for the body turn animation ---- */

/* Most a single game tick of heading change can count toward the turn rate: a flick of any size reads as this. */
#define NATIVE_TURN_STEP_CAP 0.12f
/* Share of the gap to the capped step the smoothed rate closes each tick. */
#define NATIVE_TURN_SMOOTH 0.35f
/* The smoothed rate that starts a turn animation (one degree a tick) and the lower one that ends it. */
#define NATIVE_TURN_ENTER 0.017453294f
#define NATIVE_TURN_EXIT 0.007f

typedef struct {
    float rate;  /* smoothed heading change a tick, radians */
    int turning; /* -1 left, 0 none, 1 right */
} NativeTurnTrack;

/* Feeds the heading change of one game tick and returns the turn the animation should show. A turn starts above
 * NATIVE_TURN_ENTER and ends only below NATIVE_TURN_EXIT, so jitter around the threshold never flips the animation, and a flick
 * counts as one capped step that decays, so it starts one turn animation and ends it once. */
static inline int native_turn_track_update(NativeTurnTrack *track, float heading_delta)
{
    float step = isfinite(heading_delta) ? heading_delta : 0.0f;
    step = step > NATIVE_TURN_STEP_CAP ? NATIVE_TURN_STEP_CAP : step < -NATIVE_TURN_STEP_CAP ? -NATIVE_TURN_STEP_CAP : step;
    track->rate += (step - track->rate) * NATIVE_TURN_SMOOTH;
    if (track->rate > NATIVE_TURN_ENTER) track->turning = 1;
    else if (track->rate < -NATIVE_TURN_ENTER) track->turning = -1;
    else if (track->turning > 0 && track->rate < NATIVE_TURN_EXIT) track->turning = 0;
    else if (track->turning < 0 && track->rate > -NATIVE_TURN_EXIT) track->turning = 0;
    return track->turning;
}

/* How much of the aim marker spring's pull a tick keeps while the view turns fast: 1 at rest, falling to a third at the cap, so
 * a sharp flick does not wind the marker up past its target. */
static inline float native_turn_spring_scale(const NativeTurnTrack *track)
{
    float excess = fabsf(track->rate) / NATIVE_TURN_STEP_CAP;
    excess = excess > 1.0f ? 1.0f : excess;
    return 1.0f - excess * (2.0f / 3.0f);
}

/* The pitch offset after a step, held inside low (negative) and high. A step of any size, or a non finite one, never leaves
 * the range. */
static inline float native_pitch_clamp(float offset, double step, float low, float high)
{
    const float base = isfinite(offset) ? offset : 0.0f;
    const double want = isfinite(step) ? (double)base + step : (double)base;
    const double lo = (double)low, hi = (double)high;
    return (float)(want < lo ? lo : want > hi ? hi : want);
}

#endif

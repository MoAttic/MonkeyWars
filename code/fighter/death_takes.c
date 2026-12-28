/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The takes of the death stage.
 */
#include "fighter/death_takes.h"

#include "motech/status.h"

/* The states a death leads to, with the clip each plays (game DATA/NATIVE/dispatch.c). */
static const DeathClip CLIPS[DEATH_CLIPS] = {
    {22, 7000, "ANY OTHER DEATH"},    {28, 7005, "CROUCHED"},
    {25, 7200, "THROWN UP"},          {29, 7500, "BLOW FROM THE FRONT"},
    {30, 7505, "BLOW FROM THE REAR"}, {33, 7004, "SWIMMING"},
    {31, 7020, "WADING OR FLOATING"}, {32, 7010, "DEADLY FLOOR"},
    {41, 7043, "DELAYED BURST"},      {42, 7044, "DELAYED BURST IN WATER"},
};
/* The release of each clip, rising by clip. A release stands where the clip has shown what it is
 * about: the knees buckle, the burst is out, the arch is done. 7500 strikes the floor at 0.5 seconds,
 * and a body let go before that rolls over its head once more. The base characters have no clip
 * 7004, 7005 and 7010 and keep their stance there. */
static const MoTechDeathMark MARKS[DEATH_CLIPS] = {
    {7000, 0.6}, {7004, 0.0}, {7005, 0.2}, {7010, 0.0}, {7020, 0.8},
    {7043, 1.2}, {7044, 0.8}, {7200, 0.8}, {7500, 0.6}, {7505, 0.8},
};
static const MoTechDeathProfile PROFILE = {.marks = MARKS, .mark_count = DEATH_CLIPS};
enum { TAKES = 2 };
constexpr float STANDS_SECONDS = 1.0f; /* before the kill */
constexpr float TAKE_SECONDS = 6.0f;

/**
 * Turns a time into built frames, rounded to the nearest.
 * @param seconds The time, 0 or more.
 * @param frames_per_second Built frames in one second.
 * @return The frames.
 */
static uint32_t frames_in(float seconds, uint32_t frames_per_second) {
    return (uint32_t)(seconds * (float)frames_per_second + 0.5f);
}

const MoTechDeathProfile *DeathTakes_Marks(void) {
    return &PROFILE;
}

uint32_t DeathTakes_Clip(int state) {
    for (int i = 0; i < DEATH_CLIPS; ++i) {
        if (CLIPS[i].state == state) {
            return (uint32_t)CLIPS[i].clip;
        }
    }
    return DEATH_CLIP_UNMARKED;
}

/**
 * Gives the take that runs in the showing of one clip: first the clip alone, then with its release.
 * @param number The clip, 1 to DEATH_CLIPS.
 * @param frame Built frames since the first take began.
 * @param frames_per_second Built frames in one second, above 0.
 * @param out Receives the take.
 * @return False once both takes are over or for a clip there is not, and out is untouched.
 */
bool DeathTakes_At(int number, uint32_t frame, uint32_t frames_per_second, DeathTake *out) {
    const uint32_t length = frames_in(TAKE_SECONDS, frames_per_second);
    if (number < 1 || number > DEATH_CLIPS || frame >= TAKES * length) {
        return false;
    }
    const DeathClip *clip = &CLIPS[number - 1];
    const uint32_t at = frame % length;
    const uint32_t kill = frames_in(STANDS_SECONDS, frames_per_second);
    const bool alone = frame < length;
    const MoTechTickRate rate = {.ticks = frames_per_second, .period_ns = MOTECH_NS_PER_SECOND};
    double release = 0.0;
    MoTechDeathStage stage = MOTECH_DEATH_CLIP;
    if (motech_death_release_seconds(&PROFILE, (uint32_t)clip->clip, &release) != MOTECH_OK) {
        return false;
    }
    if (at >= kill &&
        motech_death_stage(&PROFILE, (uint32_t)clip->clip, rate, at - kill, &stage) != MOTECH_OK) {
        return false;
    }
    *out = (DeathTake){.clip = clip,
                       .alone = alone,
                       .begins = at == 0,
                       .kills = at == kill,
                       .releases = !alone && stage == MOTECH_DEATH_RELEASE,
                       .release_seconds = release};
    return true;
}

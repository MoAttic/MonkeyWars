/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The takes of the death stage.
 */
#include "fighter/death_takes.h"

/* The states a death leads to, with the clip each plays (game DATA/NATIVE/dispatch.c). A release
 * stands where the clip has shown what it is about: the knees buckle, the burst is out, the arch is
 * done. The base characters have no clip 7004, 7005 and 7010 and keep their stance there. */
static const DeathClip CLIPS[DEATH_CLIPS] = {
    {22, 7000, "ANY OTHER DEATH", 0.6f},    {28, 7005, "CROUCHED", 0.2f},
    {25, 7200, "THROWN UP", 0.8f},          {29, 7500, "BLOW FROM THE FRONT", 0.4f},
    {30, 7505, "BLOW FROM THE REAR", 0.8f}, {33, 7004, "SWIMMING", 0.0f},
    {31, 7020, "WADING OR FLOATING", 0.8f}, {32, 7010, "DEADLY FLOOR", 0.0f},
    {41, 7043, "DELAYED BURST", 1.2f},      {42, 7044, "DELAYED BURST IN WATER", 0.8f},
};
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

/**
 * Gives how long a body plays the death animation of a player state.
 * @param state The player state.
 * @param usual What a state without an animation here gets.
 * @return The seconds, FighterFall.release.
 */
float DeathTakes_Release(int state, float usual) {
    for (int i = 0; i < DEATH_CLIPS; ++i) {
        if (CLIPS[i].state == state) {
            return CLIPS[i].release;
        }
    }
    return usual;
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
    *out =
        (DeathTake){.clip = clip,
                    .alone = alone,
                    .begins = at == 0,
                    .kills = at == kill,
                    .releases = !alone && at == kill + frames_in(clip->release, frames_per_second)};
    return true;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the audio event layer: pan and falloff maths, argument refusal and the closed plugin.
 */
#include <math.h>

#include "audio/s_events.h"
#include "check.h"
#include "motech/status.h"

/**
 * Tells whether two floats are close.
 *
 * @param a The first value.
 * @param b The second value.
 * @return True when they differ by under 1e-4.
 */
static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

/**
 * Runs the event checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    const float origin[3] = {0, 0, 0};
    const float forward[3] = {0, 0, 1};

    /* right is forward turned a quarter turn about +Y, so +Z forward has -X on the right */
    const float right[3] = {-10, 0, 0};
    const float left[3] = {10, 0, 0};
    const float ahead[3] = {0, 0, 10};
    CHECK(near(S_EventPan(origin, forward, right), 1.0f));
    CHECK(near(S_EventPan(origin, forward, left), -1.0f));
    CHECK(near(S_EventPan(origin, forward, ahead), 0.0f));
    CHECK(near(S_EventPan(origin, forward, origin), 0.0f));
    const float zero_forward[3] = {0, 1, 0};
    CHECK(near(S_EventPan(origin, zero_forward, right), 0.0f));

    CHECK(near(S_EventFalloff(0.0f), 1.0f));
    CHECK(near(S_EventFalloff(-5.0f), 1.0f));
    CHECK(near(S_EventFalloff(S_EVENT_RANGE * 0.5f), 0.5f));
    CHECK(near(S_EventFalloff(S_EVENT_RANGE), 0.0f));
    CHECK(near(S_EventFalloff(S_EVENT_RANGE * 4.0f), 0.0f));

    /* the plugin is closed: every call is refused and nothing is silent */
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    uint32_t voice = 77;
    CHECK(S_EventPlay(1, nullptr, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource bad_gain = {.gain = -1.0f, .pitch = 1.0f};
    CHECK(S_EventPlay(1, &bad_gain, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource bad_pitch = {.gain = 1.0f, .pitch = 0.0f};
    CHECK(S_EventPlay(1, &bad_pitch, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource bad_player = {.gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_PLAYERS, .spatial = true};
    CHECK(S_EventPlay(1, &bad_player, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource unheard = {.gain = 1.0f, .pitch = 1.0f, .player = 0, .spatial = true};
    CHECK(S_EventPlay(1, &unheard, &voice) == MOTECH_ERR_CONTRACT);
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_CONTRACT);
    CHECK(voice == 77);
    CHECK(S_EventAnim(1, -1.0f, &flat, &voice) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(1, 1.0f, nullptr, &voice) == MOTECH_ERR_INVALID);
    CHECK(S_EventStop(0) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventStop(5) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventState(0) == 0);
    CHECK(S_EventState(5) == 0);
    CHECK(S_EventSet(5, &flat) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventSet(5, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 2.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicFade(0.5f, 100) == MOTECH_ERR_CONTRACT);

    /* a listener of a bad index is refused and the call returns */
    S_ListenerSet(-1, origin, forward);
    S_ListenerSet(S_EVENT_PLAYERS, origin, forward);
    S_ListenerSet(0, origin, forward);
    /* every local seat owns a listener, so the camera of each seat can place its own */
    for (int seat = 0; seat < S_EVENT_PLAYERS; ++seat) {
        const float seat_position[3] = {(float)seat, 0, 0};
        S_ListenerSet(seat, seat_position, forward);
    }
    S_EventsDetach();
    return 0;
}

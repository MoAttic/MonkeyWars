/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_showcase.h"

enum { TITLE_HOLD_SECONDS = 3, TITLE_OPAQUE = 255, SEAT_BITS = 32 };

int Com_ShowcaseTitleAlpha(const Com_Showcase *clock, uint32_t frames_per_second) {
    const uint32_t hold = TITLE_HOLD_SECONDS * frames_per_second;
    const uint32_t fade = frames_per_second / 2U;
    if (clock->scene != COM_SHOWCASE_INTRO || clock->frame <= hold)
        return TITLE_OPAQUE;
    const uint32_t past = clock->frame - hold;
    return past >= fade ? 0 : (int)(TITLE_OPAQUE * (fade - past) / fade);
}

Com_ShowcaseStep Com_ShowcaseAdvance(Com_Showcase *clock, Com_ShowcaseScene scene, int lighting_seconds,
                                     int view_seconds, uint32_t frames_per_second) {
    Com_ShowcaseStep step = {.started = false, .lighting = -1, .pass_view = false};
    if (scene != clock->scene) {
        *clock = (Com_Showcase){.scene = scene, .frame = 0};
        step.started = scene != COM_SHOWCASE_NONE;
    } else if (scene != COM_SHOWCASE_NONE) {
        ++clock->frame;
    }
    if (scene == COM_SHOWCASE_NONE)
        return step;
    if (lighting_seconds > 0)
        step.lighting = (int)((clock->frame / ((uint32_t)lighting_seconds * frames_per_second)) & 1U);
    if (scene == COM_SHOWCASE_PLAY && view_seconds > 0 && clock->frame > 0)
        step.pass_view = clock->frame % ((uint32_t)view_seconds * frames_per_second) == 0;
    return step;
}

bool Com_ShowcaseDemoEnds(float time, float usual_end, int demo_seconds, int view_seconds, float time_per_second) {
    if (demo_seconds > 0)
        return time > (float)demo_seconds * time_per_second;
    return view_seconds <= 0 && time > usual_end;
}

void Com_ViewAskStep(Com_ViewAsk *ask, int steps) {
    ask->steps += steps;
}

void Com_ViewAskSeat(Com_ViewAsk *ask, int seat) {
    *ask = (Com_ViewAsk){.seated = true, .seat = seat};
}

bool Com_ViewAsked(const Com_ViewAsk *ask) {
    return ask->seated || ask->steps != 0;
}

/**
 * Tells whether a seat is one of the seats.
 * @param seats One bit for every seat.
 * @param seat Any number.
 * @return True for a seat with its bit set.
 */
static bool has_seat(uint32_t seats, int seat) {
    return seat >= 0 && seat < SEAT_BITS && (seats & (1U << (unsigned)seat)) != 0;
}

int Com_ViewAskPick(uint32_t seats, int current, const Com_ViewAsk *ask) {
    int seat = ask->seated ? ask->seat : current;
    if (!has_seat(seats, current) || !has_seat(seats, seat))
        return -1;
    int count = 0;
    for (uint32_t left = seats; left; left &= left - 1U)
        ++count;
    const int direction = ask->steps < 0 ? SEAT_BITS - 1 : 1;
    const int rest = ask->steps % count; /* a full round ends where it began */
    for (int step = rest < 0 ? -rest : rest; step > 0; --step) {
        do {
            seat = (seat + direction) % SEAT_BITS;
        } while (!has_seat(seats, seat));
    }
    return seat;
}

float Com_ShowcaseBounce(float time, float step, float low, float high, int *direction) {
    if (time < low) {
        *direction = 1;
        return time + step;
    }
    float next = time + (*direction < 0 ? -step : step);
    if (next >= high) {
        *direction = -1;
        next = high;
    } else if (next <= low) {
        *direction = 1;
        next = low;
    }
    return next;
}

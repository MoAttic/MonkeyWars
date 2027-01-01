/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The hidden console bridge from SDL fingers to seat 1 input events.
 */
#include "in_touch.h"

#include <SDL3/SDL_video.h>
#include <string.h>

#include "in_actions.h"
#include "in_log.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_tune.h"
#include "motech/touch.h"
#include "qcommon/com_screen.h"

enum { SEAT_ONE = 0, LEFT_X_AXIS = 0, LEFT_Y_AXIS = 1 };

static MoTechTouchState state;
static MoTechTouchLayout layout;
static bool state_ready;
static bool layout_ready;
static float surface_width;
static float surface_height;
static MoTechTouchPoint fingers[MOTECH_TOUCH_MAX_FINGERS];
static size_t finger_count;
static float sent_x;
static float sent_y;
static uint32_t owed_releases; /* bit n: the ring refused the release of touch button n */

/**
 * Queues one button event of seat 1 and of the menu actions of seat 1. A release the ring refuses is remembered.
 * @param index Pad key number, 0 to 3 for the four touch buttons.
 * @param down True for a press.
 * @return MOTECH_OK, or MOTECH_ERR_FULL.
 */
static int push_button(uint32_t index, bool down)
{
    int status = MOTECH_OK;
    const uint32_t owners[] = {SEAT_ONE, IN_PAD_MENU_SEAT + SEAT_ONE};
    for (size_t i = 0; i < sizeof owners / sizeof *owners; ++i) {
        const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON,
                                        .device = MOTECH_DEVICE_GAMEPAD,
                                        .code = IN_CODE_PAD(owners[i], index),
                                        .value = down ? 1.0f : 0.0f};
        const int result = IN_SdlPush(&event);
        if (result < 0)
            status = result;
    }
    if (status >= 0)
        owed_releases &= ~(1u << index);
    else if (!down)
        owed_releases |= 1u << index;
    return status;
}

/**
 * Queues again every refused release of a button that no finger holds.
 * @return MOTECH_OK, or MOTECH_ERR_FULL.
 */
static int settle_buttons(void)
{
    uint32_t due = owed_releases;
    for (size_t i = 0; i < state.count; ++i)
        if (state.fingers[i].kind == MOTECH_TOUCH_ZONE_BUTTON)
            due &= ~(1u << (state.fingers[i].code - MOTECH_TOUCH_BUTTON_0));
    int status = MOTECH_OK;
    for (uint32_t index = 0; index < MOTECH_TOUCH_BUTTONS; ++index) {
        if (!(due & (1u << index)))
            continue;
        const int result = push_button(index, false);
        if (result < 0)
            status = result;
    }
    return status;
}

/**
 * Queues the left stick axis of seat 1, when its value changed. A value the ring refuses is not recorded as sent, so
 * the next step queues it again.
 * @param axis SDL axis number of the stick axis.
 * @param value Value in the SDL direction, down is positive.
 * @param sent The last value queued for the axis.
 * @return MOTECH_OK, or MOTECH_ERR_FULL.
 */
static int push_axis(int axis, float value, float *sent)
{
    if (value == *sent)
        return MOTECH_OK;
    const MoTechInputEvent event = {.type = MOTECH_INPUT_AXIS,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(SEAT_ONE, IN_PAD_ANALOG_BASE + axis),
                                    .value = value};
    const int status = IN_SdlPush(&event);
    if (status >= 0)
        *sent = value;
    return status;
}

/**
 * Turns the events of one step into queued seat 1 events.
 * @param events The events the step wrote.
 * @return MOTECH_OK, or the last negative status of the ring.
 */
static int deliver(const MoTechTouchEvents *events)
{
    int status = MOTECH_OK;
    for (size_t i = 0; i < events->count; ++i) {
        const MoTechInputEvent *event = &events->items[i];
        int result = MOTECH_OK;
        switch (event->code) {
        case MOTECH_TOUCH_MOVE_X: result = push_axis(LEFT_X_AXIS, event->value, &sent_x); break;
        case MOTECH_TOUCH_MOVE_Y: result = push_axis(LEFT_Y_AXIS, event->value == 0.0f ? 0.0f : -event->value, &sent_y); break;
        case MOTECH_TOUCH_LOOK:
            if (event->dx != 0.0f || event->dy != 0.0f) {
                const MoTechInputEvent motion = {
                    .type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = event->dx, .dy = event->dy};
                result = IN_SdlPush(&motion);
            }
            break;
        default:
            result = push_button(event->code - MOTECH_TOUCH_BUTTON_0, event->value != 0.0f);
            break;
        }
        if (result < 0)
            status = result;
    }
    return status;
}

/**
 * Queues the zero of the left stick while no finger holds it. The step writes that zero once, on the lift, so a zero the
 * ring refused is queued again here.
 * @return MOTECH_OK, or MOTECH_ERR_FULL.
 */
static int settle_stick(void)
{
    for (size_t i = 0; i < state.count; ++i)
        if (state.fingers[i].kind == MOTECH_TOUCH_ZONE_STICK)
            return MOTECH_OK;
    const int x = push_axis(LEFT_X_AXIS, 0.0f, &sent_x);
    const int y = push_axis(LEFT_Y_AXIS, 0.0f, &sent_y);
    return x < 0 ? x : y;
}

/**
 * Steps the touch controls over a finger set and queues the events.
 * @param points The fingers that are down.
 * @param count Number of fingers.
 * @param retry True to queue the refused button releases again. A first touch leaves them for a later sample.
 * @param applied Receives true when the step took the set, even when the ring then refused an event.
 * @return MOTECH_OK, or a negative status. The state is unchanged when the step refused the set.
 */
static int step(const MoTechTouchPoint *points, size_t count, bool retry, bool *applied)
{
    *applied = false;
    if (!state_ready) {
        const int status = motech_touch_state_init(&state);
        if (status < 0)
            return status;
        state_ready = true;
    }
    const MoTechTouchFrame frame = {.points = points, .count = count};
    MoTechTouchEvents events = {0};
    const int status = motech_touch_step(&state, &layout, &frame, &events);
    if (status < 0)
        return status;
    *applied = true;
    const int released = retry ? settle_buttons() : MOTECH_OK;
    const int delivered = deliver(&events);
    const int settled = settle_stick();
    if (released < 0)
        return released;
    return delivered < 0 ? delivered : settled;
}

/**
 * Sets the surface the layout derives from.
 * @param width Surface width, finite and positive.
 * @param height Surface height, finite and positive.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID.
 */
int IN_TouchSurface(float width, float height)
{
    MoTechViewportOrientation orientation;
    MoTechTouchLayout next;
    int status = motech_viewport_orientation(width, height, &orientation);
    if (status >= 0)
        status = motech_touch_layout(width, height, orientation, &next);
    if (status < 0)
        return status;
    layout = next;
    layout_ready = true;
    surface_width = width;
    surface_height = height;
    return MOTECH_OK;
}

/**
 * Lifts every finger and queues the releases.
 */
void IN_TouchReset(void)
{
    const bool centred = sent_x == 0.0f && sent_y == 0.0f;
    const bool idle = state.count == 0 && centred && !owed_releases;
    if (!layout_ready || !state_ready || idle) {
        finger_count = 0;
        return;
    }
    bool applied;
    const int status = step(nullptr, 0, true, &applied);
    if (status < 0)
        IN_Log(MOTECH_LOG_ERROR, "the touch release failed: %s", motech_status_name(status));
    finger_count = 0;
}

/**
 * Applies one finger sample and queues the seat 1 events the step writes.
 * @param id Finger id.
 * @param x Horizontal fraction of the surface.
 * @param y Vertical fraction of the surface, down.
 * @param down True while the finger touches.
 * @return MOTECH_OK, or a negative status.
 */
int IN_TouchFinger(uint32_t id, float x, float y, bool down)
{
    if (IN_TuneGet(0, IN_TUNE_TOUCH) == 0) {
        IN_TouchReset();
        return MOTECH_OK;
    }
    if (!layout_ready)
        return MOTECH_ERR_INVALID;
    MoTechTouchPoint next[MOTECH_TOUCH_MAX_FINGERS];
    size_t count = 0;
    bool known = false;
    for (size_t i = 0; i < finger_count; ++i) {
        if (fingers[i].id != id) {
            next[count++] = fingers[i];
            continue;
        }
        known = true;
        if (down)
            next[count++] = (MoTechTouchPoint){id, x, y, true};
    }
    if (!known && down) {
        if (count >= MOTECH_TOUCH_MAX_FINGERS)
            return MOTECH_ERR_FULL;
        next[count++] = (MoTechTouchPoint){id, x, y, true};
    }
    bool applied;
    const int status = step(next, count, known, &applied);
    if (applied) {
        memcpy(fingers, next, count * sizeof *next);
        finger_count = count;
    }
    return status;
}

/**
 * Takes one SDL event when it is a finger event.
 * @param event The event as SDL delivered it.
 * @return True when the event is a finger event.
 */
bool IN_TouchEvent(const SDL_Event *event)
{
    bool down;
    if (!event)
        return false;
    switch (event->type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION: down = true; break;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: down = false; break;
    default: return false;
    }
    if (IN_TuneGet(0, IN_TUNE_TOUCH) == 0) {
        IN_TouchReset();
        return true;
    }
    SDL_Window *window = SDL_GetWindowFromID(event->tfinger.windowID);
    int width = 0;
    int height = 0;
    if (!window || !SDL_GetWindowSize(window, &width, &height)) {
        IN_Log(MOTECH_LOG_ERROR, "a finger arrived without a window size: %s", SDL_GetError());
        return true;
    }
    Com_ScreenUpright(&width, &height); /* the finger is already on the upright picture */
    if ((float)width != surface_width || (float)height != surface_height) {
        IN_TouchReset();
        const int status = IN_TouchSurface((float)width, (float)height);
        if (status < 0) {
            IN_Log(MOTECH_LOG_ERROR, "the touch surface %dx%d is refused: %s", width, height, motech_status_name(status));
            return true;
        }
    }
    const uint64_t raw = event->tfinger.fingerID;
    const int status = IN_TouchFinger((uint32_t)(raw ^ (raw >> 32u)), event->tfinger.x, event->tfinger.y, down);
    if (status < 0)
        IN_Log(MOTECH_LOG_ERROR, "a finger sample is refused: %s", motech_status_name(status));
    return true;
}

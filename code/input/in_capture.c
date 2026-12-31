/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Capture of the next key, mouse button or gamepad button for the binding menu.
 */
#include "in_capture.h"

#include <math.h>
#include <string.h>

#include "in_actions.h"
#include "motech/config.h"

enum { KEY_ESCAPE = 27 };

typedef enum CaptureState { CAPTURE_IDLE, CAPTURE_WAITING, CAPTURE_DONE, CAPTURE_CANCELLED } CaptureState;

static CaptureState state;
static char captured[IN_CAPTURE_NAME];

/**
 * Starts waiting for the next bindable press.
 * @return True when the capture started, false while another capture runs.
 */
bool IN_CaptureBegin(void)
{
    if (state == CAPTURE_WAITING)
        return false;
    state = CAPTURE_WAITING;
    captured[0] = '\0';
    return true;
}

/**
 * Tests for a running capture.
 * @return True from IN_CaptureBegin until the capture ended or was cancelled.
 */
bool IN_CaptureActive(void)
{
    return state == CAPTURE_WAITING;
}

/**
 * Polls the capture.
 * @param name Receives the key name once a press was captured.
 * @return 0 while waiting, 1 when a key was captured, -1 when the capture was cancelled, none runs or name is null.
 */
int IN_CapturePoll(char name[IN_CAPTURE_NAME])
{
    if (!name)
        return -1;
    switch (state) {
    case CAPTURE_WAITING:
        return 0;
    case CAPTURE_DONE:
        memcpy(name, captured, IN_CAPTURE_NAME);
        state = CAPTURE_IDLE;
        return 1;
    case CAPTURE_CANCELLED:
        state = CAPTURE_IDLE;
        return -1;
    case CAPTURE_IDLE:
        break;
    }
    return -1;
}

/**
 * Cancels a running capture.
 */
void IN_CaptureCancel(void)
{
    if (state == CAPTURE_WAITING)
        state = CAPTURE_CANCELLED;
}

/**
 * Offers one event to a running capture.
 * @param event An event as the plugin poll hands it out.
 * @return True when the capture took the event, so the game and the map must not see it.
 */
bool IN_CaptureFeed(const MoTechInputEvent *event)
{
    if (state != CAPTURE_WAITING || !event)
        return false;
    const bool pressed = event->type == MOTECH_INPUT_BUTTON && isfinite(event->value) && event->value != 0.0f;
    if (!pressed)
        return false;
    MoTechInputSource source = {event->device, MOTECH_INPUT_BUTTON, event->code};
    if (source.device == MOTECH_DEVICE_KEYBOARD && source.code == KEY_ESCAPE) {
        state = CAPTURE_CANCELLED;
        return true;
    }
    if (source.device == MOTECH_DEVICE_GAMEPAD) {
        if (((event->code >> 8u) & 0xFFu) >= IN_PAD_MENU_SEAT)
            return true;
        source.code = event->code & 0xFFu;
    }
    char name[IN_CAPTURE_NAME];
    if (!motech_config_key_format(source, name))
        return false;
    memcpy(captured, name, sizeof captured);
    state = CAPTURE_DONE;
    return true;
}

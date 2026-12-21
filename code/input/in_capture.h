/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Capture of the next key, mouse button or gamepad button for the binding menu.
 *
 * While a capture runs the plugin hands every press to IN_CaptureFeed. The first press of a button the config can name
 * ends the capture. Escape cancels it.
 */
#ifndef IN_CAPTURE_H
#define IN_CAPTURE_H

#include "motech/input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The size of a captured key name, the size motech_config_key_format needs. */
enum { IN_CAPTURE_NAME = 16 };

/**
 * Starts waiting for the next bindable press.
 * @return True when the capture started, false while another capture runs.
 */
bool IN_CaptureBegin(void);

/**
 * Tests for a running capture.
 * @return True from IN_CaptureBegin until the capture ended or was cancelled.
 */
bool IN_CaptureActive(void);

/**
 * Polls the capture.
 * @param name Receives the key name once a press was captured.
 * @return 0 while waiting, 1 when a key was captured, -1 when the capture was cancelled or none runs.
 */
int IN_CapturePoll(char name[IN_CAPTURE_NAME]);

/**
 * Cancels a running capture.
 */
void IN_CaptureCancel(void);

/**
 * Offers one event to a running capture.
 * @param event An event as the plugin poll hands it out.
 * @return True when the capture took the event, so the game and the map must not see it.
 */
bool IN_CaptureFeed(const MoTechInputEvent *event);

#ifdef __cplusplus
}
#endif

#endif

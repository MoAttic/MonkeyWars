/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_CONTROLLERS_H
#define IN_CONTROLLERS_H
#include "qcommon/com_list.h"
#include "sys/sys_public.h"

enum { IN_HISTORY_COUNT = 32, IN_FEEDBACK_COUNT = 8, IN_PROFILE_FEEDBACK_COUNT = 3 };
typedef struct {
    uint16_t reserved;
    uint8_t status, flags;
} In_Connection;
typedef struct {
    Com_List available, active;
    int base_level;
} In_FeedbackPool;
typedef struct {
    bool connected;
    uint8_t port;
    uint32_t input_state[3], input_buttons;
    In_Connection input_connection;
    uint32_t input_history[3];
    In_Connection samples[IN_HISTORY_COUNT];
    uint32_t previous_buttons, buttons;
    In_Connection connection;
    uint32_t history[2], button_state;
    int8_t stick_x, stick_y, previous_stick_x, previous_stick_y;
    int processing_state, mode;
    uint32_t repeat_state[2];
    In_FeedbackPool feedback;
    Com_Link feedback_records[IN_PROFILE_FEEDBACK_COUNT];
    int accessory_result;
} In_ControllerProfile;
typedef struct {
    bool enabled; /* Original g_controllerPakEnabledBytes byte per slot. */
    bool ready, reconnect, pending;
} In_AccessorySlot;
typedef struct {
    In_ControllerProfile profiles[SYS_PLAYERS], fallback;
    In_FeedbackPool feedback;
    Com_Link feedback_records[IN_FEEDBACK_COUNT];
    In_AccessorySlot accessories[SYS_PLAYERS];
    int first_connected;
    unsigned connected_count;
    bool enabled;
    unsigned poll_phase;
    /* Synchronous native device operations leave no completion pending and
     * release the exclusive accessory lease before returning. */
    bool completion_pending;
    int lease_owner;
} In_Controllers;
/* Original controller/profile owner 0x8044AE70. Device discovery belongs to
 * Sys_; this applies the game-visible reset to an existing native owner. */
int In_ResetControllers(In_Controllers *state, const Sys_ControllerDevices *devices);
/* Original8026479C enables all four slots, including disconnected devices. */
void In_EnableAccessories(In_Controllers *state);
/* Original80263C24 consumes accessory status, independently of connected.
 * Ready and reconnect latch until the slot is disabled; absence after ready
 * sets pending, and presence consumes pending into a reconnect event. */
void In_MaintainAccessories(In_Controllers *state, const Sys_ControllerDevices *devices);
typedef bool (*In_ResetAccessory)(In_ControllerProfile *profile, void *user);
typedef enum { IN_MODE_OK, IN_MODE_MISSING_ACCESSORY } In_ModeResult;
/* Original80264854 writes each mode before its optional80264248 child,
 * then drains the shared feedback pool only for mode0. */
In_ModeResult In_SetControllerMode(In_Controllers *state, int mode,
                                   In_ResetAccessory reset_accessory, void *user);
typedef struct {
    void *user;
    /* Reevaluate the frontend gate after each real profile rollover. */
    bool (*dispatch_enabled)(void *user);
    bool (*dispatch)(const In_ControllerProfile *profile, void *user);
} In_ControllerFrameHooks;
typedef enum { IN_FRAME_OK, IN_FRAME_INVALID, IN_FRAME_MISSING_DISPATCH } In_FrameResult;
/* Original80264404/644A8: consume staged state for four profiles then fallback.
 * Disconnected profiles participate. The fallback never dispatches events.
 * The frontend owns its gate and dispatch; snapshot/replay state is unrelated. */
In_FrameResult In_RolloverControllers(In_Controllers *state, const In_ControllerFrameHooks *hooks);
#endif

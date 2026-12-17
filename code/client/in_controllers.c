/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_controllers.h"

static void reset_feedback(In_FeedbackPool *pool, Com_Link *records, size_t count) {
    Com_ListReset(&pool->available);
    Com_ListReset(&pool->active);
    for (size_t i = 0; i < count; ++i)
        Com_ListAppend(&pool->available, &records[i]);
    pool->base_level = 0;
}

/* 0x8044B008 resets only these fields. Current buttons/connection/history and
 * button_state are deliberately retained, as in the original stores. */
static void reset_profile(In_ControllerProfile *profile, uint8_t port, bool connected) {
    profile->connected = connected;
    profile->port = port;
    for (size_t i = 0; i < 3; ++i) {
        profile->input_state[i] = 0;
        profile->input_history[i] = 0;
    }
    profile->input_buttons = 0;
    profile->input_connection = (In_Connection){0};
    for (size_t i = 0; i < IN_HISTORY_COUNT; ++i)
        profile->samples[i] = (In_Connection){.status = 0x30};
    profile->stick_x = profile->stick_y = 0;
    profile->previous_stick_x = profile->previous_stick_y = 0;
    profile->processing_state = profile->mode = 0;
    profile->repeat_state[0] = profile->repeat_state[1] = 0;
    profile->accessory_result = 0;
    reset_feedback(&profile->feedback, profile->feedback_records, IN_PROFILE_FEEDBACK_COUNT);
}

int In_ResetControllers(In_Controllers *state, const Sys_ControllerDevices *devices) {
    reset_feedback(&state->feedback, state->feedback_records, IN_FEEDBACK_COUNT);
    state->poll_phase = 2;
    state->completion_pending = false;
    state->lease_owner = -1;
    state->first_connected = -1;
    state->connected_count = 0;
    for (int i = SYS_PLAYERS - 1; i >= 0; --i) {
        state->accessories[i] = (In_AccessorySlot){0};
        reset_profile(&state->profiles[i], (uint8_t)i, devices->connected[i]);
        if (state->profiles[i].connected) {
            state->first_connected = i;
            ++state->connected_count;
        }
    }
    /* The original extra profile precedes slot zero. Its status lookup aliases
     * the just-cleared slot-zero word, so its connected result is always one. */
    reset_profile(&state->fallback, SYS_PLAYERS, true);
    state->enabled = true;
    return state->first_connected;
}

/* RENDER/80263760_7.CPP:350-368; original func_8026479C_de.s:14-23. */
void In_EnableAccessories(In_Controllers *state) {
    for (int i = SYS_PLAYERS - 1; i >= 0; --i)
        state->accessories[i].enabled = true;
}

/* RENDER/80263760_5.CPP:76-99. Status is the accessory-present bit
 * (RENDER/80263760_7.CPP:271-273), not the controller connection error. */
void In_MaintainAccessories(In_Controllers *state, const Sys_ControllerDevices *devices) {
    for (size_t i = 0; i < SYS_PLAYERS; ++i) {
        In_AccessorySlot *slot = &state->accessories[i];
        if (!slot->enabled) {
            slot->ready = false;
            slot->reconnect = false;
            slot->pending = false;
        } else if (devices->accessory_present[i]) {
            slot->ready = true;
            if (slot->pending) {
                slot->reconnect = true;
                slot->pending = false;
            }
        } else if (slot->ready) {
            slot->pending = true;
        }
    }
}

/* Original80285D30 removes active nodes and appends them to available.
 * Unlike construction, it preserves existing available order and payloads. */
static void clear_feedback(In_FeedbackPool *pool) {
    while (pool->active.head) {
        Com_Link *link = pool->active.head;
        pool->active.head = link->next;
        if (link->next)
            link->next->previous = NULL;
        else
            pool->active.tail = NULL;
        --pool->active.count;
        Com_ListAppend(&pool->available, link);
    }
    pool->base_level = 0;
}
/* RENDER/80263760_8.CPP:90-108 checked originalfunc_80264854_de.s.
 * Original80264248 guards its device work with enabled and profile+0. */
In_ModeResult In_SetControllerMode(In_Controllers *state, int mode,
                                   In_ResetAccessory reset_accessory, void *user) {
    for (int i = 0; i < SYS_PLAYERS; ++i) {
        In_ControllerProfile *profile = &state->profiles[i];
        profile->mode = mode;
        if (mode == 0 && state->enabled && profile->connected &&
            (!reset_accessory || !reset_accessory(profile, user)))
            return IN_MODE_MISSING_ACCESSORY;
    }
    if (mode == 0)
        clear_feedback(&state->feedback);
    return IN_MODE_OK;
}

/* RENDER/80263760_7.CPP:196-231; original ROM0x650C8..0x65118.
 * Staged buttons persist; connection/history are consumed. Stick coordinates
 * already belong to the current sample and only gain a previous copy. */
static void rollover_profile(In_ControllerProfile *profile) {
    profile->previous_stick_x = profile->stick_x;
    profile->previous_stick_y = profile->stick_y;
    profile->previous_buttons = profile->buttons;
    profile->buttons = profile->input_buttons;
    profile->connection = profile->input_connection;
    profile->history[0] = profile->input_history[0];
    profile->history[1] = profile->input_history[1];
    profile->button_state = profile->input_history[2];
    profile->input_connection = (In_Connection){0};
    for (size_t i = 0; i < 3; ++i)
        profile->input_history[i] = 0;
}

/* Original64404: the global enable is sampled once; frontend predicates run
 * anew for each slot because event dispatch can change frontend state. */
In_FrameResult In_RolloverControllers(In_Controllers *state, const In_ControllerFrameHooks *hooks) {
    if (!state)
        return IN_FRAME_INVALID;
    if (!state->enabled)
        return IN_FRAME_OK;
    if (!hooks || !hooks->dispatch_enabled)
        return IN_FRAME_INVALID;
    for (size_t i = 0; i < SYS_PLAYERS; ++i) {
        In_ControllerProfile *profile = &state->profiles[i];
        rollover_profile(profile);
        if (hooks->dispatch_enabled(hooks->user) &&
            (!hooks->dispatch || !hooks->dispatch(profile, hooks->user)))
            return IN_FRAME_MISSING_DISPATCH;
    }
    rollover_profile(&state->fallback);
    return IN_FRAME_OK;
}

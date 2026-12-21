/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_controllers.h"
#include "../test_check.h"
#include <string.h>

static void feedback(const In_FeedbackPool *pool, const Com_Link *records, size_t count) {
    Test_Check(pool->available.count == count && pool->available.head == &records[0] &&
                   pool->available.tail == &records[count - 1],
               "feedback free-list endpoints/count");
    const Com_Link *link = pool->available.head;
    for (size_t i = 0; i < count; ++i) {
        Test_Check(link == &records[i] && link->previous == (i ? &records[i - 1] : NULL),
                   "feedback forward/back links preserve original append order");
        link = link->next;
    }
    Test_Check(!link && !pool->active.head && !pool->active.tail && !pool->active.count &&
                   !pool->base_level,
               "feedback active list and level empty");
}
static void profile(const In_ControllerProfile *p, unsigned port, bool connected) {
    Test_Check(p->connected == connected && p->port == port, "profile slot/connection golden");
    for (size_t i = 0; i < 3; ++i)
        Test_Check(!p->input_state[i] && !p->input_history[i], "profile input state resets");
    Test_Check(!p->input_buttons && !p->input_connection.reserved && !p->input_connection.status &&
                   !p->input_connection.flags,
               "profile input connection resets");
    for (size_t i = 0; i < IN_HISTORY_COUNT; ++i)
        Test_Check(!p->samples[i].reserved && p->samples[i].status == 0x30 && !p->samples[i].flags,
                   "32 original connection sample defaults");
    Test_Check(!p->stick_x && !p->stick_y && !p->previous_stick_x && !p->previous_stick_y &&
                   !p->processing_state && !p->mode && !p->repeat_state[0] && !p->repeat_state[1] &&
                   !p->accessory_result,
               "profile reset fields");
    Test_Check(p->buttons == 0xa5a5a5a5u && p->previous_buttons == 0xa5a5a5a5u &&
                   p->button_state == 0xa5a5a5a5u && p->history[0] == 0xa5a5a5a5u &&
                   p->history[1] == 0xa5a5a5a5u && p->connection.status == 0xa5,
               "original does not clear current button/connection/history fields");
    feedback(&p->feedback, p->feedback_records, IN_PROFILE_FEEDBACK_COUNT);
}
int main(void) {
    /* Original ROM closure goldens: absent 20261018T151858093419Z,
     * mixed errors {8,0,4,12} 20261018T151858641297Z. SDK device discovery is
     * an explicit probe boundary. Error bit 3 maps to native connected=false. */
    In_Controllers state;
    memset(&state, 0xa5, sizeof(state));
    Sys_ControllerDevices devices = {0};
    Test_Check(In_ResetControllers(&state, &devices) == -1 && !state.connected_count,
               "absent golden has no selected controller");
    for (size_t i = 0; i < SYS_PLAYERS; ++i) {
        profile(&state.profiles[i], (unsigned)i, false);
        Test_Check(!state.accessories[i].enabled && !state.accessories[i].ready &&
                       !state.accessories[i].reconnect && !state.accessories[i].pending,
                   "four per-slot accessory states reset");
    }
    profile(&state.fallback, 4, true);
    feedback(&state.feedback, state.feedback_records, IN_FEEDBACK_COUNT);
    Test_Check(state.enabled && state.poll_phase == 2 && !state.completion_pending &&
                   state.lease_owner == -1,
               "synchronous completion empty, exclusive lease released");
    devices.connected[1] = devices.connected[2] = true;
    state.completion_pending = true;
    state.lease_owner = 2;
    Test_Check(In_ResetControllers(&state, &devices) == 1 && state.connected_count == 2,
               "mixed golden picks lowest connected slot despite descending scan");
    for (size_t i = 0; i < SYS_PLAYERS; ++i)
        profile(&state.profiles[i], (unsigned)i, devices.connected[i]);
    feedback(&state.feedback, state.feedback_records, IN_FEEDBACK_COUNT);
    In_Controllers other = {0};
    devices.connected[0] = true;
    Test_Check(In_ResetControllers(&other, &devices) == 0 && other.connected_count == 3 &&
                   state.first_connected == 1 &&
                   state.feedback.available.head == &state.feedback_records[0],
               "independent owners have no shared lists or status");
    return 0;
}

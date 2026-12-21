/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_controllers.h"
#include "../test_check.h"
#include <string.h>
static bool accessory(In_ControllerProfile *p, void *user) {
    unsigned *n = user;
    Test_Check(p->mode == 0, "mode stored before helper");
    ++*n;
    return true;
}
int main(void) {
    In_Controllers c = {0};
    Sys_ControllerDevices devices = {0};
    In_ResetControllers(&c, &devices);
    c.fallback.mode = 9;
    c.feedback.base_level = 10;
    // Original probe20261018T174132629418Z: existing free node then two active.
    Com_ListReset(&c.feedback.available);
    Com_ListReset(&c.feedback.active);
    Com_ListAppend(&c.feedback.available, &c.feedback_records[0]);
    Com_ListAppend(&c.feedback.active, &c.feedback_records[1]);
    Com_ListAppend(&c.feedback.active, &c.feedback_records[2]);
    for (int i = 0; i < 4; ++i) {
        c.profiles[i].mode = 9 + i;
        c.profiles[i].buttons = 123;
        c.profiles[i].repeat_state[0] = 7;
    }
    Test_Check(In_SetControllerMode(&c, 0, 0, 0) == IN_MODE_OK && c.feedback.available.count == 3 &&
                   c.feedback.active.count == 0 && c.feedback.base_level == 0,
               "original reset drains shared feedback");
    Test_Check(c.feedback.available.head == &c.feedback_records[0] &&
                   c.feedback.available.tail == &c.feedback_records[2] &&
                   c.feedback_records[0].next == &c.feedback_records[1] &&
                   c.feedback_records[1].next == &c.feedback_records[2],
               "probe free-list order retained");
    for (int i = 0; i < 4; ++i)
        Test_Check(c.profiles[i].mode == 0 && c.profiles[i].buttons == 123 &&
                       c.profiles[i].repeat_state[0] == 7,
                   "mode stores preserve unrelated profile fields");
    Test_Check(c.fallback.mode == 9, "extra profile not included in original four-slot loop");
    c.feedback.base_level = 5;
    Test_Check(In_SetControllerMode(&c, 3, 0, 0) == IN_MODE_OK && c.feedback.base_level == 5,
               "nonzero mode keeps feedback");
    c.profiles[1].connected = true;
    Test_Check(In_SetControllerMode(&c, 0, 0, 0) == IN_MODE_MISSING_ACCESSORY &&
                   c.profiles[0].mode == 0 && c.profiles[1].mode == 0 && c.profiles[2].mode == 3 &&
                   c.feedback.base_level == 5,
               "missing connected helper stops in original loop order");
    unsigned n = 0;
    Test_Check(In_SetControllerMode(&c, 0, accessory, &n) == IN_MODE_OK && n == 1 &&
                   c.feedback.base_level == 0,
               "connected helper runs exactly once before shared drain");
    c.enabled = false;
    c.feedback.base_level = 4;
    Test_Check(In_SetControllerMode(&c, 0, 0, 0) == IN_MODE_OK && c.feedback.base_level == 0,
               "disabled original subsystem skips connected device helper");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_controllers.h"
#include "../test_check.h"
#include <string.h>
int main(void) {
    In_Controllers controls = {0};
    controls.profiles[1].connected = true;
    controls.first_connected = 1;
    controls.connected_count = 1;
    controls.accessories[0].ready = true;
    controls.accessories[1].pending = true;
    controls.accessories[2].reconnect = true;
    controls.accessories[3].enabled = true;
    controls.poll_phase = 2;
    controls.completion_pending = true;
    controls.lease_owner = 2;
    In_Controllers expected = controls;
    for (int i = 0; i < SYS_PLAYERS; ++i)
        expected.accessories[i].enabled = true;
    In_EnableAccessories(&controls);
    Test_Check(
        !memcmp(&controls, &expected, sizeof controls),
        "original sets all four accessory bytes; connection,work,lease and other flags retained");
    In_EnableAccessories(&controls);
    Test_Check(!memcmp(&controls, &expected, sizeof controls), "repeat enable retains state");
    return 0;
}

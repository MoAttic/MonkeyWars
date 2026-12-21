/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_controllers.h"
#include "../test_check.h"
#include <string.h>

int main(void) {
    /* Original us-rev1 closure: 20261018T202744637201Z through
     * 20261018T202750164943Z, eight runs / 32 combinations / 160 checks.
     * Index bits: enabled, ready, reconnect, pending, accessory-present.
     * Columns: ready, reconnect, pending. Status high bits and error byte
     * were nonzero in the original probes and do not affect bit-zero gating. */
    static const bool golden[32][3] = {
        {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
        {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
        {0, 0, 0}, {1, 0, 0}, {0, 0, 1}, {1, 1, 0}, {0, 1, 0}, {1, 1, 0}, {0, 1, 1}, {1, 1, 0},
        {1, 0, 1}, {1, 0, 0}, {1, 0, 1}, {1, 1, 0}, {1, 1, 1}, {1, 1, 0}, {1, 1, 1}, {1, 1, 0},
    };
    for (unsigned base = 0; base < 32; ++base) {
        In_Controllers controls = {0};
        Sys_ControllerDevices devices = {0};
        /* The global enable and profile connection are not maintenance gates. */
        controls.enabled = (base & 1U) != 0;
        controls.poll_phase = 2;
        controls.lease_owner = -1;
        controls.fallback.mode = 7;
        for (unsigned i = 0; i < SYS_PLAYERS; ++i) {
            unsigned n = (base + i) % 32;
            controls.accessories[i] = (In_AccessorySlot){.enabled = (n & 16U) != 0,
                                                         .ready = (n & 8U) != 0,
                                                         .reconnect = (n & 4U) != 0,
                                                         .pending = (n & 2U) != 0};
            devices.accessory_present[i] = (n & 1U) != 0;
            devices.connected[i] = (i & 1U) != 0;
            controls.profiles[i].connected = (i & 2U) != 0;
            controls.profiles[i].buttons = 0x12345678U + i;
        }
        In_Controllers expected = controls;
        Sys_ControllerDevices before = devices;
        for (unsigned i = 0; i < SYS_PLAYERS; ++i) {
            unsigned n = (base + i) % 32;
            expected.accessories[i].ready = golden[n][0];
            expected.accessories[i].reconnect = golden[n][1];
            expected.accessories[i].pending = golden[n][2];
        }
        In_MaintainAccessories(&controls, &devices);
        Test_Check(memcmp(&controls, &expected, sizeof controls) == 0,
                   "all original state combinations; other owner fields preserved");
        Test_Check(memcmp(&devices, &before, sizeof devices) == 0,
                   "device discovery is a read-only input");
    }
    In_Controllers controls = {0}, other = {0};
    Sys_ControllerDevices devices = {0};
    In_EnableAccessories(&controls);
    In_MaintainAccessories(&controls, &devices);
    Test_Check(!controls.accessories[0].ready && !controls.accessories[0].pending,
               "cold absent device has no pending removal");
    devices.accessory_present[0] = true;
    In_MaintainAccessories(&controls, &devices);
    Test_Check(controls.accessories[0].ready && !controls.accessories[0].reconnect,
               "first insertion sets ready without reconnect");
    devices.accessory_present[0] = false;
    In_MaintainAccessories(&controls, &devices);
    Test_Check(controls.accessories[0].ready && controls.accessories[0].pending,
               "removal retains ready and latches pending");
    devices.accessory_present[0] = true;
    In_MaintainAccessories(&controls, &devices);
    Test_Check(controls.accessories[0].ready && controls.accessories[0].reconnect &&
                   !controls.accessories[0].pending,
               "reinsertion consumes pending");
    In_MaintainAccessories(&controls, &devices);
    Test_Check(controls.accessories[0].reconnect, "maintenance never consumes reconnect");
    controls.accessories[0].enabled = false;
    In_MaintainAccessories(&controls, &devices);
    Test_Check(!controls.accessories[0].ready && !controls.accessories[0].reconnect &&
                   !controls.accessories[0].pending,
               "disabled clears all three flags");
    Test_Check(!other.accessories[0].enabled && !other.accessories[0].ready,
               "independent controller owners share no accessory state");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_MOUSE_LOOK_H
#define PORT_MOUSE_LOOK_H

#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/RUNTIME_GLOBALS.H"

static inline int Port_LocalControllerPort(const struct ControllerProfile *controller)
{
    /* Synthetic records can have the same port byte as a physical controller. */
    unsigned port;
    for (port = 0; port < sizeof g_controllerProfiles / sizeof g_controllerProfiles[0]; ++port) {
        if (controller == &g_controllerProfiles[port]) return (int)port;
    }
    return -1;
}

#endif

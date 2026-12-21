/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_LOOK_HOST_H
#define IN_LOOK_HOST_H

#include "in_look.h"

/* The SDL window owner publishes levels and adds relative mouse displacement. */
int IN_LookCurrentScheme(int player);
void IN_ModernInputSample(int player, IN_Stick move, IN_Stick aim, NativeMouseLook mouse);
void IN_LookClear(int player);

#endif

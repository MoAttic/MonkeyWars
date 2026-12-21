/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_LOOK_HOST_H
#define NATIVE_LOOK_HOST_H

#include "in_look.h"

/* The SDL window owner publishes levels and adds relative mouse displacement. */
int IN_LookCurrentScheme(int player);
void IN_ModernInputSample(int player, NativeStick move, NativeStick aim, NativeMouseLook mouse);
void IN_LookClear(int player);

#endif

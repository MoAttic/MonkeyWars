/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_LOOK_HOST_H
#define NATIVE_LOOK_HOST_H

#include "native_look.h"

/* The SDL window owner publishes levels and adds relative mouse displacement. */
int native_look_current_scheme(int player);
void native_modern_input_sample(int player, NativeStick move, NativeStick aim, NativeMouseLook mouse);
void native_look_clear(int player);

#endif
